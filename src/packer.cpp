#include "packer.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <iostream>
#include <numeric>
#include <random>
#include <set>
#include <thread>

#include "validator.hpp"

using geo::Pt;

Packer::Packer(const Problem& pb, const SolverConfig& cfg) : pb_(pb), cfg_(cfg) {}

double Packer::elapsed() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
}

void Packer::buildOrientations() {
    const double h = cfg_.resolution;
    const double r = pb_.gap / 2.0 + cfg_.safety;
    pad_ = static_cast<int>(std::ceil(r / h)) + 3;
    gridCols_ = static_cast<int>(std::ceil(pb_.L / h)) + 2 * pad_ + 2;
    gridRows_ = static_cast<int>(std::ceil(pb_.W / h)) + 2 * pad_ + 2;
    orientsOfType_.assign(pb_.types.size(), {});
    const double TWO_PI = 2 * geo::PI;
    for (size_t ti = 0; ti < pb_.types.size(); ++ti) {
        const PieceType& t = pb_.types[ti];
        if (t.isCircle) {
            Orientation o;
            o.type = static_cast<int>(ti);
            o.theta = 0;
            o.shift = {t.radius, t.radius};  // local centre
            o.w = o.h = 2 * t.radius;
            if (o.w <= pb_.L && o.h <= pb_.W) {
                o.mask = rasterizeCircle(o.shift, t.radius, h, r);
                orientsOfType_[ti].push_back(static_cast<int>(orients_.size()));
                orients_.push_back(std::move(o));
            }
            continue;
        }
        std::vector<double> angles;
        int K = std::max(1, cfg_.rotations);
        for (int k = 0; k < K; ++k) angles.push_back(TWO_PI * k / K);
        if (cfg_.minRectAngles) {
            double a = geo::minAreaRectAngle(t.verts);
            for (int k = 0; k < 4; ++k) angles.push_back(a + k * geo::PI / 2);
        }
        for (auto& a : angles) {
            a = std::fmod(a, TWO_PI);
            if (a < 0) a += TWO_PI;
            if (a >= TWO_PI - 1e-12) a = 0;
        }
        std::sort(angles.begin(), angles.end());
        std::vector<double> uniq;
        for (double a : angles)
            if (uniq.empty() || a - uniq.back() > 1e-6) uniq.push_back(a);
        if (uniq.size() > 1 && uniq.front() + TWO_PI - uniq.back() < 1e-6) uniq.pop_back();
        for (double a : uniq) {
            geo::Poly rot = geo::rotatePoly(t.verts, a);
            geo::BBox bb = geo::bboxOf(rot);
            Orientation o;
            o.type = static_cast<int>(ti);
            o.theta = a;
            o.shift = {-bb.x0, -bb.y0};
            o.w = bb.w();
            o.h = bb.h();
            if (o.w > pb_.L || o.h > pb_.W) continue;  // this angle can never fit
            for (auto& p : rot) p = p + o.shift;
            o.mask = rasterizePolygon(rot, h, r);
            orientsOfType_[ti].push_back(static_cast<int>(orients_.size()));
            orients_.push_back(std::move(o));
        }
    }
}

double Packer::runAttempt(Grid& g, const std::vector<int>& orderTypes, double alpha, double abortAbove,
                          std::vector<PlacedItem>& placed, std::vector<int>& failed, bool clearFirst) const {
    const double h = cfg_.resolution;
    if (clearFirst) g.clear();
    placed.clear();
    failed.clear();
    double unplaced = 0;
    for (size_t k = 0; k < orderTypes.size(); ++k) {
        const int t = orderTypes[k];
        bool found = false;
        double bestScore = 0;
        int bestCx = 0, bestCy = 0, bestO = -1;
        for (int oi : orientsOfType_[t]) {
            const Orientation& o = orients_[oi];
            int cxMax = static_cast<int>(std::floor((pb_.L - o.w - 1e-7) / h));
            int cyMax = static_cast<int>(std::floor((pb_.W - o.h - 1e-7) / h));
            if (cxMax < 0 || cyMax < 0) continue;
            int cxLimit = INT_MAX;
            if (found) {
                double lim = (bestScore - alpha * o.w) / h;
                if (lim < 0) continue;
                cxLimit = static_cast<int>(std::floor(lim)) + 1;
            }
            int cx, cy;
            int ystep = cfg_.ystepDiv > 0 ? std::max(1, o.mask.nrows / cfg_.ystepDiv) : 1;
            if (!g.findLeftmost(o.mask, cxMax, cyMax, cxLimit, cx, cy, ystep)) continue;
            double score = cx * h + alpha * o.w;
            if (!found || score < bestScore - 1e-9 || (std::abs(score - bestScore) <= 1e-9 && cy < bestCy)) {
                found = true;
                bestScore = score;
                bestCx = cx;
                bestCy = cy;
                bestO = oi;
            }
        }
        if ((k & 15) == 15 && timeUp()) {  // never overrun the budget inside an attempt
            for (size_t q = k; q < orderTypes.size(); ++q) unplaced += pb_.types[orderTypes[q]].area;
            failed.push_back(static_cast<int>(k));
            return unplaced;
        }
        if (!found) {
            unplaced += pb_.types[t].area;
            failed.push_back(static_cast<int>(k));
            if (unplaced > abortAbove) {
                // account the rest as unplaced (not evaluated) so the value stays an upper bound
                for (size_t q = k + 1; q < orderTypes.size(); ++q) unplaced += pb_.types[orderTypes[q]].area;
                return unplaced;
            }
            continue;
        }
        g.place(orients_[bestO].mask, bestCx, bestCy);
        placed.push_back({t, bestO, bestCx, bestCy});
    }
    return unplaced;
}

static std::vector<int> instancesSortedByArea(const Problem& pb, int n) {
    std::vector<int> order;
    for (size_t t = 0; t < pb.types.size(); ++t)
        for (int k = 0; k < pb.types[t].quantity * n; ++k) order.push_back(static_cast<int>(t));
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return pb.types[a].area > pb.types[b].area; });
    return order;
}

bool Packer::greedyFeasible(Grid& g, int n, std::vector<PlacedItem>& placed) {
    std::vector<int> order = instancesSortedByArea(pb_, n);
    std::vector<int> failed;
    double best = 1e300;
    // two deterministic rotation policies; stop at the first that fits everything
    for (double alpha : {cfg_.alpha >= 0 ? cfg_.alpha : 0.0, 1.0}) {
        if (timeUp()) break;
        double u = runAttempt(g, order, alpha, 0.0, placed, failed);
        stats_.attempts++;
        best = std::min(best, u);
        if (u <= 0) return true;
    }
    return false;
}

void Packer::publish(int n, const std::vector<PlacedItem>& items) {
    std::lock_guard<std::mutex> lk(mu_);
    if (n <= bestN_.load()) return;
    bestN_ = n;
    bestItems_ = items;
    stats_.history.push_back({elapsed(), n});
    if (cfg_.verbose)
        std::cerr << "[" << std::fixed << elapsed() << "s] n = " << n << " / upper bound " << stats_.upperBound
                  << "\n";
}

void Packer::improveWorker(int tid) {
    std::mt19937_64 rng(cfg_.seed + 7919ULL * static_cast<uint64_t>(tid + 1));
    std::uniform_real_distribution<double> U(0.0, 1.0);
    Grid g(gridCols_, gridRows_, pad_);
    std::vector<PlacedItem> placed;
    std::vector<int> failed;
    const double alphas[] = {0.0, 0.25, 0.5, 1.0};

    while (!timeUp()) {
        const int target = bestN_.load() + 1;
        if (target > stats_.upperBound) return;
        // one entry per piece instance; priority decides the placement order
        std::vector<int> inst;
        std::vector<double> prio;
        for (size_t t = 0; t < pb_.types.size(); ++t)
            for (int k = 0; k < pb_.types[t].quantity * target; ++k) {
                inst.push_back(static_cast<int>(t));
                double key = pb_.types[t].area;
                if (tid % 3 == 1 && !pb_.types[t].isCircle) {  // longest side first
                    geo::BBox b = geo::bboxOf(pb_.types[t].verts);
                    key = std::max(b.w(), b.h()) * 1000.0;
                }
                prio.push_back(key * (1.0 + 0.10 * (U(rng) - 0.5)));
            }
        std::vector<int> idx(inst.size());
        std::vector<int> orderTypes(inst.size());
        double bestUnplaced = 1e300;
        int sinceBest = 0;
        while (!timeUp() && bestN_.load() + 1 == target) {
            std::iota(idx.begin(), idx.end(), 0);
            std::sort(idx.begin(), idx.end(), [&](int a, int b) { return prio[a] > prio[b]; });
            for (size_t i = 0; i < idx.size(); ++i) orderTypes[i] = inst[idx[i]];
            double alpha = cfg_.alpha >= 0 ? cfg_.alpha : alphas[rng() % 4];
            double u = runAttempt(g, orderTypes, alpha, 1e300, placed, failed);
            stats_attempts_.fetch_add(1, std::memory_order_relaxed);
            if (failed.empty()) {
                publish(target, placed);
                break;
            }
            if (u < bestUnplaced - 1e-9) { bestUnplaced = u; sinceBest = 0; }
            else if (++sinceBest > 40) {  // stagnation: shake priorities
                for (auto& p : prio) p *= 1.0 + 0.3 * (U(rng) - 0.5);
                sinceBest = 0;
                bestUnplaced = 1e300;
            }
            // squeaky wheel: pieces that did not fit move up in the order
            for (int f : failed) prio[idx[f]] *= 1.0 + 0.15 + 0.35 * U(rng);
            for (auto& p : prio) p *= 1.0 + 0.02 * (U(rng) - 0.5);
        }
    }
}


// ============================================================ periodic tile strategy

int Packer::minPeriod(const Grid& g, int maxShift) const {
    // Forbidden shifts d>0: the copy shifted by d cells would share a cell with the original.
    std::vector<std::pair<int, int>> runs, forb;
    for (int j = 0; j < g.rows(); ++j) {
        g.rowRuns(j, runs);
        for (size_t i = 0; i < runs.size(); ++i)
            for (size_t k = i; k < runs.size(); ++k) {
                int lo = std::max(1, runs[k].first - runs[i].second);
                int hi = runs[k].second - runs[i].first;
                if (hi >= lo) forb.push_back({lo, hi});
            }
    }
    std::sort(forb.begin(), forb.end());
    std::vector<std::pair<int, int>> mg;
    for (auto& f : forb) {
        if (!mg.empty() && f.first <= mg.back().second + 1) mg.back().second = std::max(mg.back().second, f.second);
        else mg.push_back(f);
    }
    // returns end of the forbidden interval containing d, or -1
    auto blockedUntil = [&](long long d) -> long long {
        auto it = std::upper_bound(mg.begin(), mg.end(), std::make_pair(static_cast<int>(d), INT_MAX));
        if (it == mg.begin()) return -1;
        --it;
        return d <= it->second ? it->second : -1;
    };
    long long d = 1;
    while (d < maxShift) {
        long long e = blockedUntil(d);
        if (e >= 0) { d = e + 1; continue; }
        bool ok = true;  // copies k*d (k>=2) must not collide either
        for (long long k = 2; k * d <= maxShift; ++k)
            if (blockedUntil(k * d) >= 0) { ok = false; break; }
        if (ok) return static_cast<int>(d);
        ++d;
    }
    return maxShift;
}

bool Packer::evalTile(Grid& g, int m, const std::vector<int>& orderTypes, double alpha, Tile& out,
                      std::vector<PlacedItem>& placed, std::vector<int>& failed) const {
    const double h = cfg_.resolution;
    runAttempt(g, orderTypes, alpha, 0.0, placed, failed);
    if (!failed.empty()) return false;
    double len = 0;
    for (auto& it : placed) len = std::max(len, it.cx * h + orients_[it.orient].w);
    int maxShift = static_cast<int>(std::ceil(len / h)) + 2 * pad_ + 4;
    int per = minPeriod(g, maxShift);
    out.m = m;
    out.items = placed;
    out.len = len;
    out.period = per;
    out.score = len > pb_.L ? -1.0 : m * ((pb_.L - len) / (per * h) + 1.0);
    return true;
}

Packer::Tile Packer::searchTile(int m, double seconds, uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> U(0.0, 1.0);
    const double alphas[] = {0.0, 0.25, 0.5, 1.0};
    Grid g(gridCols_, gridRows_, pad_);
    std::vector<PlacedItem> placed;
    std::vector<int> failed;

    std::vector<int> order;
    std::vector<double> prio;
    for (size_t t = 0; t < pb_.types.size(); ++t)
        for (int k = 0; k < pb_.types[t].quantity * m; ++k) {
            order.push_back(static_cast<int>(t));
            prio.push_back(pb_.types[t].area * (1.0 + 0.2 * (U(rng) - 0.5)));
        }
    {
        std::vector<int> idx(order.size());
        std::iota(idx.begin(), idx.end(), 0);
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return prio[a] > prio[b]; });
        std::vector<int> o2;
        for (int i : idx) o2.push_back(order[i]);
        order.swap(o2);
    }
    double alpha = cfg_.alpha >= 0 ? cfg_.alpha : alphas[rng() % 4];
    Tile cur, best;
    if (!evalTile(g, m, order, alpha, cur, placed, failed)) return best;
    best = cur;
    std::vector<int> curOrder = order, bestOrder = order;
    double curAlpha = alpha, bestAlpha = alpha;
    const double tEnd = elapsed() + seconds;
    const int n = static_cast<int>(order.size());
    int stagn = 0;
    while (elapsed() < tEnd && !timeUp() && n > 1) {
        std::vector<int> cand = curOrder;
        double a = curAlpha;
        int mv = static_cast<int>(rng() % 10);
        int i = static_cast<int>(rng() % n);
        int j = (U(rng) < 0.6) ? std::clamp(i + static_cast<int>(rng() % 11) - 5, 0, n - 1)
                               : static_cast<int>(rng() % n);
        if (mv < 4) {
            if (cand[i] == cand[j]) continue;
            std::swap(cand[i], cand[j]);
        } else if (mv < 8) {
            if (i == j) continue;
            int v = cand[i];
            cand.erase(cand.begin() + i);
            cand.insert(cand.begin() + j, v);
        } else if (mv < 9 && cfg_.alpha < 0) {
            a = alphas[rng() % 4];
            if (a == curAlpha) continue;
        } else {
            int lo = std::min(i, j), hi = std::max(i, j);
            if (hi - lo < 2) continue;
            std::reverse(cand.begin() + lo, cand.begin() + hi + 1);
        }
        Tile t;
        stats_attempts_.fetch_add(1, std::memory_order_relaxed);
        if (!evalTile(g, m, cand, a, t, placed, failed)) continue;
        if (t.score >= cur.score - 1e-9) {
            cur = std::move(t);
            curOrder.swap(cand);
            curAlpha = a;
            if (cur.score > best.score + 1e-9) {
                best = cur;
                bestOrder = curOrder;
                bestAlpha = curAlpha;
                stagn = 0;
                continue;
            }
        }
        if (++stagn > 400) {  // restart around the best tile with a kick
            curOrder = bestOrder;
            curAlpha = bestAlpha;
            for (int q = 0; q < 3; ++q) std::swap(curOrder[rng() % n], curOrder[rng() % n]);
            Tile t2;
            if (evalTile(g, m, curOrder, curAlpha, t2, placed, failed)) cur = std::move(t2);
            else { curOrder = bestOrder; cur = best; }
            stagn = 0;
        }
    }
    return best;
}

int Packer::assembleTile(const Tile& t, std::vector<PlacedItem>& items, uint64_t seed) {
    items.clear();
    if (t.score < 0 || t.period <= 0) return 0;
    const double h = cfg_.resolution;
    Grid g(gridCols_, gridRows_, pad_);
    int copies = 0;
    for (int k = 0;; ++k) {
        bool ok = true;
        for (auto& it : t.items) {
            const Orientation& o = orients_[it.orient];
            int cx = it.cx + k * t.period;
            if (cx * h > pb_.L - o.w - 1e-7 || !g.fits(o.mask, cx, it.cy)) { ok = false; break; }
        }
        if (!ok) break;
        for (auto& it : t.items) {
            PlacedItem q = it;
            q.cx += k * t.period;
            g.place(orients_[q.orient].mask, q.cx, q.cy);
            items.push_back(q);
        }
        ++copies;
    }
    int n = copies * t.m;
    // Fill the remaining space with extra complete sets (all-or-nothing per set).
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> U(0.0, 1.0);
    std::vector<int> base = instancesSortedByArea(pb_, 1);
    std::vector<PlacedItem> tmp;
    std::vector<int> failed;
    while (!timeUp() && n < stats_.upperBound) {
        std::vector<uint64_t> snap = g.data();
        bool okSet = false;
        for (int tr = 0; tr < 8 && !okSet && !timeUp(); ++tr) {
            std::vector<int> ord = base;
            if (tr >= 2) {  // randomized priorities around "big first"
                std::vector<std::pair<double, int>> key;
                for (int v : ord) key.push_back({pb_.types[v].area * (0.6 + 0.8 * U(rng)), v});
                std::sort(key.begin(), key.end(), [](auto& a, auto& b) { return a.first > b.first; });
                for (size_t q = 0; q < ord.size(); ++q) ord[q] = key[q].second;
            }
            runAttempt(g, ord, (tr % 2) ? 1.0 : 0.0, 0.0, tmp, failed, /*clearFirst=*/false);
            if (failed.empty()) okSet = true;
            else g.restore(snap);
        }
        if (!okSet) break;
        items.insert(items.end(), tmp.begin(), tmp.end());
        ++n;
    }
    return n;
}

void Packer::tileWorker(int tid) {
    std::mt19937_64 rng(cfg_.seed + 1000003ULL * static_cast<uint64_t>(tid + 1));
    const int ub = stats_.upperBound;
    std::vector<int> ms;
    for (int m = 1; m <= std::min(ub, 6); ++m) ms.push_back(m);
    if (ms.empty()) return;
    int round = 0;
    while (!timeUp() && elapsed() < tileEnd_ && bestN_.load() < ub) {
        int m = ms[(tid + round++) % ms.size()];
        double slice = std::min(2.0 + m, tileEnd_ - elapsed() - 1.5);  // keep time to assemble
        if (slice <= 0.2) break;
        Tile t = searchTile(m, slice, rng());
        std::vector<PlacedItem> items;
        int n = assembleTile(t, items, rng());
        if (cfg_.verbose) {
            std::lock_guard<std::mutex> lk(mu_);
            std::cerr << "  [tile m=" << m << "] len=" << t.len << "mm period=" << t.period * cfg_.resolution
                      << "mm score=" << t.score << " -> n=" << n << "\n";
        }
        if (n > 0) publish(n, items);
    }
}

std::vector<Placement> Packer::toPlacements(const std::vector<PlacedItem>& items, int nSets) const {
    std::vector<Placement> out;
    std::vector<int> cnt(pb_.types.size(), 0);
    const double h = cfg_.resolution;
    for (const PlacedItem& it : items) {
        const PieceType& t = pb_.types[it.type];
        int k = cnt[it.type]++;
        int set = k / t.quantity + 1;
        if (set > nSets) continue;
        const Orientation& o = orients_[it.orient];
        Placement p;
        p.setId = set;
        p.type = it.type;
        p.theta = o.theta;
        p.t = o.shift + Pt{it.cx * h, it.cy * h};
        if (t.isCircle) {
            p.center = p.t;
        } else {
            const double c = std::cos(o.theta), s = std::sin(o.theta);
            p.world.reserve(t.verts.size());
            for (const Pt& v : t.verts) p.world.push_back(geo::rotate(v, c, s) + p.t);
        }
        out.push_back(std::move(p));
    }
    return out;
}

std::vector<Placement> Packer::solve() {
    start_ = std::chrono::steady_clock::now();
    if (pb_.types.empty()) return {};
    buildOrientations();
    for (size_t t = 0; t < pb_.types.size(); ++t)
        if (orientsOfType_[t].empty()) {
            if (cfg_.verbose) std::cerr << "piece " << pb_.types[t].id << " cannot fit the sheet -> n = 0\n";
            return {};
        }
    const double A = pb_.setArea();
    stats_.upperBound = static_cast<int>(std::floor(pb_.L * pb_.W / A + 1e-9));
    if (cfg_.verbose)
        std::cerr << "types=" << pb_.types.size() << " pieces/set=" << pb_.piecesPerSet() << " A_set=" << A
                  << " upper bound n<=" << stats_.upperBound << " orientations=" << orients_.size()
                  << " grid=" << gridCols_ << "x" << gridRows_ << "\n";

    // Phase 1: binary search on n with the deterministic greedy.
    Grid g(gridCols_, gridRows_, pad_);
    int lo = 0, hi = stats_.upperBound;
    std::vector<PlacedItem> items;
    while (lo < hi && !timeUp()) {
        int mid = (lo + hi + 1) / 2;
        if (greedyFeasible(g, mid, items)) {
            lo = mid;
            publish(mid, items);
        } else {
            hi = mid - 1;
        }
    }
    // Phase 2: randomized squeaky-wheel search for n+1, n+2, ...
    if (bestN_.load() < stats_.upperBound && !timeUp()) {
        int T = cfg_.threads > 0 ? cfg_.threads
                                 : static_cast<int>(std::max(1u, std::min(4u, std::thread::hardware_concurrency())));
        // First 25% of the remaining time: even threads try periodic tiles, odd threads run the
        // squeaky-wheel search on the whole sheet. Afterwards every thread runs the squeaky-wheel search.
        tileEnd_ = elapsed() + 0.25 * (cfg_.timeLimit - elapsed());
        std::vector<std::thread> pool;
        for (int i = 0; i < T; ++i)
            pool.emplace_back([this, i]() {
                if (i % 2 == 0) tileWorker(i / 2);
                improveWorker(i);
            });
        for (auto& th : pool) th.join();
    }

    // Final exact verification (safety net): drop any set that is not perfectly valid.
    int n = bestN_.load();
    std::vector<Placement> pl = toPlacements(bestItems_, n);
    CheckOptions strict;
    strict.eps = 1e-9;
    strict.gapRequired = pb_.gap + 1e-3;
    for (int iter = 0; iter < 100; ++iter) {
        ValidationReport rep = validate(pb_, pl, strict);
        if (rep.badSets.empty()) break;
        if (cfg_.verbose)
            std::cerr << "safety net removed " << rep.badSets.size() << " set(s): "
                      << (rep.errors.empty() ? "" : rep.errors[0]) << "\n";
        std::set<int> bad(rep.badSets.begin(), rep.badSets.end());
        std::vector<Placement> keep;
        for (auto& p : pl)
            if (!bad.count(p.setId)) keep.push_back(p);
        // renumber sets 1..n'
        std::set<int> ids;
        for (auto& p : keep) ids.insert(p.setId);
        std::vector<int> map(ids.empty() ? 1 : *ids.rbegin() + 1, 0);
        int nid = 0;
        for (int id : ids) map[id] = ++nid;
        for (auto& p : keep) p.setId = map[p.setId];
        pl.swap(keep);
    }
    stats_.seconds = elapsed();
    stats_.attempts += stats_attempts_.load();
    return pl;
}
