#include "validator.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>

using geo::BBox;
using geo::Poly;
using geo::Pt;

namespace {

struct Shape {
    int idx = 0;
    int setId = 0;
    bool circle = false;
    Poly poly;   // fitted exact copy of the input polygon
    Pt c;
    double r = 0;
    BBox box;
};

// Best rigid fit (rotation + translation, no reflection) of input P onto submitted Q.
// Returns max residual; 'fitted' receives R*P+T.
double rigidFit(const Poly& P, const Poly& Q, Poly& fitted) {
    const size_t n = P.size();
    Pt pc{0, 0}, qc{0, 0};
    for (size_t i = 0; i < n; ++i) { pc = pc + P[i]; qc = qc + Q[i]; }
    pc = pc * (1.0 / n);
    qc = qc * (1.0 / n);
    // complex: sum conj(p)*q
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i) {
        Pt p = P[i] - pc, q = Q[i] - qc;
        re += p.x * q.x + p.y * q.y;
        im += p.x * q.y - p.y * q.x;
    }
    double len = std::hypot(re, im);
    double c = len > 0 ? re / len : 1.0, s = len > 0 ? im / len : 0.0;
    fitted.resize(n);
    double worst = 0;
    for (size_t i = 0; i < n; ++i) {
        Pt v = geo::rotate(P[i] - pc, c, s) + qc;
        fitted[i] = v;
        worst = std::max(worst, std::sqrt(geo::norm2(v - Q[i])));
    }
    return worst;
}

double shapeDistance(const Shape& a, const Shape& b, double stopBelow, double pad) {
    if (a.circle && b.circle) return std::sqrt(geo::norm2(a.c - b.c)) - a.r - b.r;
    if (a.circle) return geo::pointPolyDistance(a.c, b.poly) - a.r;
    if (b.circle) return geo::pointPolyDistance(b.c, a.poly) - b.r;
    return geo::polyPolyDistance(a.poly, a.box, b.poly, b.box, stopBelow, pad);
}

}  // namespace

ValidationReport validate(const Problem& pb, const std::vector<Placement>& sub, const CheckOptions& opt) {
    ValidationReport rep;
    auto err = [&](const std::string& s) {
        if (static_cast<int>(rep.errors.size()) < opt.maxErrors) rep.errors.push_back(s);
    };
    std::set<int> badSets;
    std::vector<Shape> shapes;
    shapes.reserve(sub.size());
    const double eps = opt.eps;

    for (size_t k = 0; k < sub.size(); ++k) {
        const Placement& p = sub[k];
        const PieceType& t = pb.types[p.type];
        Shape s;
        s.idx = static_cast<int>(k);
        s.setId = p.setId;
        if (t.isCircle) {
            s.circle = true;
            s.c = p.center;
            s.r = t.radius;
            s.box.add({s.c.x - s.r, s.c.y - s.r});
            s.box.add({s.c.x + s.r, s.c.y + s.r});
        } else {
            if (p.world.size() != t.verts.size()) {
                err("placement #" + std::to_string(k) + " (" + t.id + "): vertex count " +
                    std::to_string(p.world.size()) + " != " + std::to_string(t.verts.size()));
                badSets.insert(p.setId);
                rep.violations++;
                continue;
            }
            double res = rigidFit(t.verts, p.world, s.poly);
            if (res > eps) {
                std::ostringstream o;
                o << "placement #" << k << " (" << t.id << ", set " << p.setId
                  << "): not a rigid copy (residual " << res << " mm) -> flipped/scaled/rounded?";
                err(o.str());
                badSets.insert(p.setId);
                rep.violations++;
                continue;
            }
            s.box = geo::bboxOf(s.poly);
        }
        if (s.box.x0 < -eps || s.box.y0 < -eps || s.box.x1 > pb.L + eps || s.box.y1 > pb.W + eps) {
            std::ostringstream o;
            o << "placement #" << k << " (" << t.id << ", set " << p.setId << ") outside the sheet";
            err(o.str());
            badSets.insert(p.setId);
            rep.violations++;
        }
        shapes.push_back(std::move(s));
    }

    // Pairwise clearance with a uniform bucket grid on bounding boxes.
    const double need = opt.gapRequired - eps;
    const double cell = 200.0;
    std::unordered_map<long long, std::vector<int>> buckets;
    auto key = [](int i, int j) { return (static_cast<long long>(i) << 32) ^ static_cast<unsigned>(j); };
    for (size_t a = 0; a < shapes.size(); ++a) {
        const BBox& b = shapes[a].box;
        for (int i = static_cast<int>(std::floor(b.x0 / cell)); i <= static_cast<int>(std::floor(b.x1 / cell)); ++i)
            for (int j = static_cast<int>(std::floor(b.y0 / cell)); j <= static_cast<int>(std::floor(b.y1 / cell)); ++j)
                buckets[key(i, j)].push_back(static_cast<int>(a));
    }
    std::set<std::pair<int, int>> tested;
    for (auto& kv : buckets) {
        auto& v = kv.second;
        for (size_t x = 0; x < v.size(); ++x)
            for (size_t y = x + 1; y < v.size(); ++y) {
                int a = std::min(v[x], v[y]), b = std::max(v[x], v[y]);
                if (!shapes[a].box.overlaps(shapes[b].box, opt.gapRequired + 1.0)) continue;
                if (!tested.insert({a, b}).second) continue;
                double d = shapeDistance(shapes[a], shapes[b], 0.0, opt.gapRequired + 1.0);
                rep.minGap = std::min(rep.minGap, d);
                if (d < need) {
                    std::ostringstream o;
                    o << "gap violation: " << pb.types[sub[shapes[a].idx].type].id << " (set " << shapes[a].setId
                      << ") vs " << pb.types[sub[shapes[b].idx].type].id << " (set " << shapes[b].setId
                      << "): distance " << d << " mm";
                    err(o.str());
                    rep.violations++;
                    badSets.insert(shapes[a].setId);
                    badSets.insert(shapes[b].setId);
                }
            }
    }

    // Set completeness.
    std::map<int, std::vector<int>> count;  // set -> per-type counts
    for (auto& p : sub) {
        auto& c = count[p.setId];
        if (c.empty()) c.assign(pb.types.size(), 0);
        c[p.type]++;
    }
    rep.nClaimed = static_cast<int>(count.size());
    for (auto& kv : count) {
        bool ok = true;
        for (size_t t = 0; t < pb.types.size(); ++t)
            if (kv.second[t] != pb.types[t].quantity) ok = false;
        if (!ok) {
            err("set " + std::to_string(kv.first) + " is incomplete or has extra pieces");
            badSets.insert(kv.first);
        }
    }
    for (auto& kv : count)
        if (!badSets.count(kv.first)) rep.nValidSets++;
    rep.nStrict = rep.violations == 0 && badSets.empty() ? rep.nValidSets : 0;
    rep.badSets.assign(badSets.begin(), badSets.end());
    const double A = pb.setArea();
    rep.wasteArea = pb.L * pb.W - rep.nValidSets * A;
    rep.utilization = rep.nValidSets * A / (pb.L * pb.W);
    rep.formatOk = true;
    return rep;
}
