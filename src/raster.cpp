#include "raster.hpp"

#include <algorithm>
#include <cmath>
#if defined(_MSC_VER)
#include <intrin.h>
#endif

using geo::Pt;

namespace {

// count trailing zeros (x != 0), portable: GCC/Clang builtin or MSVC intrinsic
inline int ctz64(uint64_t x) {
#if defined(_MSC_VER)
    unsigned long idx;
    _BitScanForward64(&idx, x);
    return static_cast<int>(idx);
#else
    return __builtin_ctzll(x);
#endif
}

// Distance from the closed axis-aligned square [x0,x1]x[y0,y1] to segment ab (0 if they meet).
double squareSegDist(double x0, double y0, double x1, double y1, Pt a, Pt b) {
    // Liang-Barsky clip: does the segment enter the square?
    double t0 = 0, t1 = 1, dx = b.x - a.x, dy = b.y - a.y;
    auto clip = [&](double p, double q) {
        if (p == 0) return q >= 0;
        double r = q / p;
        if (p < 0) { if (r > t1) return false; if (r > t0) t0 = r; }
        else { if (r < t0) return false; if (r < t1) t1 = r; }
        return true;
    };
    if (clip(-dx, a.x - x0) && clip(dx, x1 - a.x) && clip(-dy, a.y - y0) && clip(dy, y1 - a.y)) return 0.0;
    auto ptSq = [&](Pt p) {
        double ex = std::max({x0 - p.x, 0.0, p.x - x1});
        double ey = std::max({y0 - p.y, 0.0, p.y - y1});
        return ex * ex + ey * ey;
    };
    double m = std::min(ptSq(a), ptSq(b));
    m = std::min(m, geo::pointSegDist2({x0, y0}, a, b));
    m = std::min(m, geo::pointSegDist2({x1, y0}, a, b));
    m = std::min(m, geo::pointSegDist2({x0, y1}, a, b));
    m = std::min(m, geo::pointSegDist2({x1, y1}, a, b));
    return std::sqrt(m);
}

Mask toMask(const std::vector<uint8_t>& bm, int i0, int j0, int nc, int nr) {
    Mask m;
    // trim empty rows/cols
    int rmin = nr, rmax = -1, cmin = nc, cmax = -1;
    for (int r = 0; r < nr; ++r)
        for (int c = 0; c < nc; ++c)
            if (bm[static_cast<size_t>(r) * nc + c]) {
                rmin = std::min(rmin, r); rmax = std::max(rmax, r);
                cmin = std::min(cmin, c); cmax = std::max(cmax, c);
            }
    m.i0 = i0 + cmin;
    m.j0 = j0 + rmin;
    m.ncols = cmax - cmin + 1;
    m.nrows = rmax - rmin + 1;
    m.spans.resize(m.nrows);
    for (int r = rmin; r <= rmax; ++r) {
        int c = 0;
        while (c < nc) {
            while (c < nc && !bm[static_cast<size_t>(r) * nc + c]) ++c;
            if (c >= nc) break;
            int s = c;
            while (c < nc && bm[static_cast<size_t>(r) * nc + c]) ++c;
            m.spans[r - rmin].push_back({i0 + s, i0 + c - 1});
            m.cells += c - s;
        }
    }
    return m;
}

}  // namespace

Mask rasterizePolygon(const geo::Poly& poly, double h, double r) {
    geo::BBox b = geo::bboxOf(poly);
    const int i0 = static_cast<int>(std::floor((b.x0 - r) / h)) - 1;
    const int i1 = static_cast<int>(std::floor((b.x1 + r) / h)) + 1;
    const int j0 = static_cast<int>(std::floor((b.y0 - r) / h)) - 1;
    const int j1 = static_cast<int>(std::floor((b.y1 + r) / h)) + 1;
    const int nc = i1 - i0 + 1, nr = j1 - j0 + 1;
    std::vector<uint8_t> bm(static_cast<size_t>(nc) * nr, 0);
    auto mark = [&](int i, int j) {
        if (i < i0 || i > i1 || j < j0 || j > j1) return;
        bm[static_cast<size_t>(j - j0) * nc + (i - i0)] = 1;
    };
    const size_t n = poly.size();
    // 1) interior: cells whose centre is inside (even-odd scanline)
    std::vector<double> xs;
    for (int j = j0; j <= j1; ++j) {
        double yc = (j + 0.5) * h;
        xs.clear();
        for (size_t k = 0; k < n; ++k) {
            Pt p = poly[k], q = poly[(k + 1) % n];
            if ((p.y <= yc) != (q.y <= yc)) xs.push_back(p.x + (yc - p.y) * (q.x - p.x) / (q.y - p.y));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) {
            int ia = static_cast<int>(std::ceil(xs[k] / h - 0.5));
            int ib = static_cast<int>(std::floor(xs[k + 1] / h - 0.5));
            for (int i = ia; i <= ib; ++i) mark(i, j);
        }
    }
    // 2) boundary capsules: every cell within distance r of an edge (exact test)
    const double rr = r + 1e-9;
    for (size_t k = 0; k < n; ++k) {
        Pt p = poly[k], q = poly[(k + 1) % n];
        int ja = static_cast<int>(std::floor((std::min(p.y, q.y) - r) / h)) - 1;
        int jb = static_cast<int>(std::floor((std::max(p.y, q.y) + r) / h)) + 1;
        for (int j = ja; j <= jb; ++j) {
            double y0 = j * h - r, y1 = (j + 1) * h + r;
            // x-range of the part of pq with y in [y0,y1]
            double xa, xb;
            if (std::abs(q.y - p.y) < 1e-15) {
                if (p.y < y0 || p.y > y1) continue;
                xa = std::min(p.x, q.x); xb = std::max(p.x, q.x);
            } else {
                double ta = (y0 - p.y) / (q.y - p.y), tb = (y1 - p.y) / (q.y - p.y);
                if (ta > tb) std::swap(ta, tb);
                ta = std::max(ta, 0.0); tb = std::min(tb, 1.0);
                if (ta > tb) continue;
                double xA = p.x + ta * (q.x - p.x), xB = p.x + tb * (q.x - p.x);
                xa = std::min(xA, xB); xb = std::max(xA, xB);
            }
            int ia = static_cast<int>(std::floor((xa - r) / h)) - 1;
            int ib = static_cast<int>(std::floor((xb + r) / h)) + 1;
            for (int i = ia; i <= ib; ++i) {
                if (squareSegDist(i * h, j * h, (i + 1) * h, (j + 1) * h, p, q) <= rr) mark(i, j);
            }
        }
    }
    return toMask(bm, i0, j0, nc, nr);
}

Mask rasterizeCircle(geo::Pt c, double R, double h, double r) {
    const double rad = R + r + 1e-9;
    const int i0 = static_cast<int>(std::floor((c.x - rad) / h)) - 1;
    const int i1 = static_cast<int>(std::floor((c.x + rad) / h)) + 1;
    const int j0 = static_cast<int>(std::floor((c.y - rad) / h)) - 1;
    const int j1 = static_cast<int>(std::floor((c.y + rad) / h)) + 1;
    const int nc = i1 - i0 + 1, nr = j1 - j0 + 1;
    std::vector<uint8_t> bm(static_cast<size_t>(nc) * nr, 0);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) {
            double ex = std::max({i * h - c.x, 0.0, c.x - (i + 1) * h});
            double ey = std::max({j * h - c.y, 0.0, c.y - (j + 1) * h});
            if (ex * ex + ey * ey <= rad * rad) bm[static_cast<size_t>(j - j0) * nc + (i - i0)] = 1;
        }
    return toMask(bm, i0, j0, nc, nr);
}

// ---------------------------------------------------------------- Grid

Grid::Grid(int cols, int rows, int pad) : cols_(cols), rows_(rows), pad_(pad) {
    words_ = (cols_ + 63) / 64;
    bits_.assign(static_cast<size_t>(words_) * rows_, 0);
}

void Grid::clear() { std::fill(bits_.begin(), bits_.end(), 0); }

int Grid::nextOne(int j, int from) const {
    if (from >= cols_) return cols_;
    if (from < 0) from = 0;
    const uint64_t* rw = row(j);
    int w = from >> 6;
    uint64_t x = rw[w] & (~0ULL << (from & 63));
    while (true) {
        if (x) {
            int pos = (w << 6) + ctz64(x);
            return pos < cols_ ? pos : cols_;
        }
        if (++w >= words_) return cols_;
        x = rw[w];
    }
}

int Grid::nextZero(int j, int from) const {
    if (from >= cols_) return cols_;
    if (from < 0) from = 0;
    const uint64_t* rw = row(j);
    int w = from >> 6;
    uint64_t x = ~rw[w] & (~0ULL << (from & 63));
    while (true) {
        if (x) {
            int pos = (w << 6) + ctz64(x);
            return pos < cols_ ? pos : cols_;
        }
        if (++w >= words_) return cols_;
        x = ~rw[w];
    }
}

int Grid::nextZeroRun(int j, int from, int len) const {
    int pos = from;
    while (true) {
        int z = nextZero(j, pos);
        if (z >= cols_) return cols_;
        int o = nextOne(j, z);
        if (o - z >= len) return z;
        if (o >= cols_) return cols_;
        pos = o;
    }
}

void Grid::setSpan(int j, int a, int b) {
    uint64_t* rw = row(j);
    for (int c = a; c <= b;) {
        int w = c >> 6, off = c & 63;
        int take = std::min(64 - off, b - c + 1);
        uint64_t m = (take == 64) ? ~0ULL : (((1ULL << take) - 1) << off);
        rw[w] |= m;
        c += take;
    }
}

bool Grid::fits(const Mask& m, int cx, int cy) const {
    for (int r = 0; r < m.nrows; ++r) {
        int gj = cy + m.j0 + r + pad_;
        for (auto& s : m.spans[r]) {
            int ca = cx + s.first + pad_, cb = cx + s.second + pad_;
            if (nextOne(gj, ca) <= cb) return false;
        }
    }
    return true;
}

void Grid::place(const Mask& m, int cx, int cy) {
    for (int r = 0; r < m.nrows; ++r) {
        int gj = cy + m.j0 + r + pad_;
        for (auto& s : m.spans[r]) setSpan(gj, cx + s.first + pad_, cx + s.second + pad_);
    }
}

bool Grid::findLeftmost(const Mask& m, int cxMax, int cyMax, int cxLimit, int& outCx, int& outCy, int ystep) const {
    int lim = std::min(cxMax, cxLimit - 1);
    if (lim < 0 || cyMax < 0) return false;
    if (ystep < 1) ystep = 1;
    bool found = false;
    thread_local std::vector<int> order;
    order.resize(m.nrows);
    for (int r = 0; r < m.nrows; ++r) order[r] = r;
    // widest rows first: they reject most positions
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        auto width = [&](int r) { return m.spans[r].empty() ? 0 : m.spans[r].back().second - m.spans[r].front().first; };
        return width(a) > width(b);
    });
    // leftmost feasible cx for row cy with cx <= limit (or -1)
    auto scanRow = [&](int cy, int limit) -> int {
        int cx = 0;
        while (cx <= limit) {
            bool ok = true;
            for (int k = 0; k < m.nrows && ok; ++k) {
                int r = order[k];
                int gj = cy + m.j0 + r + pad_;
                for (auto& s : m.spans[r]) {
                    int ca = cx + s.first + pad_, cb = cx + s.second + pad_;
                    int o = nextOne(gj, ca);
                    if (o <= cb) {
                        int z = nextZeroRun(gj, o + 1, s.second - s.first + 1);
                        cx = z - s.first - pad_;
                        ok = false;
                        if (k > 0) std::swap(order[k], order[k / 2]);  // promote blocking row
                        break;
                    }
                }
            }
            if (ok) return cx;
        }
        return -1;
    };
    auto consider = [&](int cy, int limit) {
        int cx = scanRow(cy, limit);
        if (cx >= 0 && (!found || cx < outCx || (cx == outCx && cy < outCy))) {
            found = true;
            outCx = cx;
            outCy = cy;
            lim = std::min(lim, cx);
        }
    };
    for (int cy = 0; cy <= cyMax; cy += ystep) {
        consider(cy, found ? lim - 1 : lim);
        if (found && lim <= 0) break;
    }
    if (ystep > 1) {
        if (cyMax % ystep != 0) consider(cyMax, found ? lim - 1 : lim);
        if (found) {  // refine the rows skipped around the best one
            int c0 = outCy;
            for (int cy = std::max(0, c0 - ystep + 1); cy <= std::min(cyMax, c0 + ystep - 1); ++cy)
                if (cy != c0) consider(cy, lim);
        }
    }
    if (found) {  // gravity: slide down while it still fits
        while (outCy > 0 && fits(m, outCx, outCy - 1)) --outCy;
    }
    return found;
}

void Grid::rowRuns(int j, std::vector<std::pair<int, int>>& out) const {
    out.clear();
    int pos = 0;
    while (true) {
        int a = nextOne(j, pos);
        if (a >= cols_) return;
        int b = nextZero(j, a);
        out.push_back({a, b - 1});
        if (b >= cols_) return;
        pos = b;
    }
}
