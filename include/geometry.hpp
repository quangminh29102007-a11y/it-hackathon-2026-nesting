// Exact (double precision) 2D geometry used by the solver and the validator.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace geo {

constexpr double PI = 3.14159265358979323846;

struct Pt {
    double x = 0, y = 0;
};
inline Pt operator+(Pt a, Pt b) { return {a.x + b.x, a.y + b.y}; }
inline Pt operator-(Pt a, Pt b) { return {a.x - b.x, a.y - b.y}; }
inline Pt operator*(Pt a, double k) { return {a.x * k, a.y * k}; }
inline double dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
inline double cross(Pt a, Pt b) { return a.x * b.y - a.y * b.x; }
inline double norm2(Pt a) { return dot(a, a); }

using Poly = std::vector<Pt>;

struct BBox {
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    void add(Pt p) {
        x0 = std::min(x0, p.x); y0 = std::min(y0, p.y);
        x1 = std::max(x1, p.x); y1 = std::max(y1, p.y);
    }
    bool overlaps(const BBox& o, double pad) const {
        return !(o.x0 > x1 + pad || o.x1 < x0 - pad || o.y0 > y1 + pad || o.y1 < y0 - pad);
    }
    double w() const { return x1 - x0; }
    double h() const { return y1 - y0; }
};

inline BBox bboxOf(const Poly& p) {
    BBox b;
    for (auto& q : p) b.add(q);
    return b;
}

// Signed area (positive = counter-clockwise).
inline double signedArea(const Poly& p) {
    double s = 0;
    for (size_t i = 0, n = p.size(); i < n; ++i) s += cross(p[i], p[(i + 1) % n]);
    return 0.5 * s;
}

// Rigid rotation about the origin (counter-clockwise, radians).
inline Pt rotate(Pt p, double c, double s) { return {c * p.x - s * p.y, s * p.x + c * p.y}; }
inline Poly rotatePoly(const Poly& p, double theta) {
    const double c = std::cos(theta), s = std::sin(theta);
    Poly r;
    r.reserve(p.size());
    for (auto& q : p) r.push_back(rotate(q, c, s));
    return r;
}

inline double pointSegDist2(Pt p, Pt a, Pt b) {
    Pt ab = b - a;
    double L2 = norm2(ab);
    double t = L2 > 0 ? std::clamp(dot(p - a, ab) / L2, 0.0, 1.0) : 0.0;
    return norm2(p - (a + ab * t));
}

inline int orient(Pt a, Pt b, Pt c) {
    double v = cross(b - a, c - a);
    return (v > 0) - (v < 0);
}

// Proper or improper intersection of closed segments.
inline bool segsIntersect(Pt a, Pt b, Pt c, Pt d) {
    int o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
    if (o1 != o2 && o3 != o4) return true;
    auto onSeg = [](Pt p, Pt q, Pt r) {  // r on segment pq (given collinear)
        return std::min(p.x, q.x) <= r.x && r.x <= std::max(p.x, q.x) && std::min(p.y, q.y) <= r.y &&
               r.y <= std::max(p.y, q.y);
    };
    if (o1 == 0 && onSeg(a, b, c)) return true;
    if (o2 == 0 && onSeg(a, b, d)) return true;
    if (o3 == 0 && onSeg(c, d, a)) return true;
    if (o4 == 0 && onSeg(c, d, b)) return true;
    return false;
}

inline double segSegDist(Pt a, Pt b, Pt c, Pt d) {
    if (segsIntersect(a, b, c, d)) return 0.0;
    double m = std::min(std::min(pointSegDist2(a, c, d), pointSegDist2(b, c, d)),
                        std::min(pointSegDist2(c, a, b), pointSegDist2(d, a, b)));
    return std::sqrt(m);
}

// Ray casting, boundary points may go either way (callers handle boundary via distances).
inline bool pointInPolygon(Pt p, const Poly& poly) {
    bool in = false;
    for (size_t i = 0, n = poly.size(), j = n - 1; i < n; j = i++) {
        const Pt& a = poly[i];
        const Pt& b = poly[j];
        if ((a.y > p.y) != (b.y > p.y)) {
            double x = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (p.x < x) in = !in;
        }
    }
    return in;
}

// Minimum Euclidean distance between two simple polygons (0 if they overlap/touch/contain).
// Stops early and returns a value < stopBelow as soon as one is found (pass 0 for the exact minimum).
inline double polyPolyDistance(const Poly& A, const BBox& ba, const Poly& B, const BBox& bb, double stopBelow,
                               double searchPad) {
    double best = 1e300;
    // Edges of B that can be within searchPad of A's box.
    std::vector<int> eb;
    eb.reserve(B.size());
    for (size_t j = 0, m = B.size(); j < m; ++j) {
        const Pt& c = B[j];
        const Pt& d = B[(j + 1) % m];
        BBox e; e.add(c); e.add(d);
        if (e.overlaps(ba, searchPad)) eb.push_back(static_cast<int>(j));
    }
    const size_t n = A.size(), m = B.size();
    for (size_t i = 0; i < n && !eb.empty(); ++i) {
        const Pt& a = A[i];
        const Pt& b = A[(i + 1) % n];
        BBox e; e.add(a); e.add(b);
        if (!e.overlaps(bb, searchPad)) continue;
        for (int j : eb) {
            const Pt& c = B[j];
            const Pt& d = B[(j + 1) % m];
            // cheap reject using segment boxes
            BBox f; f.add(c); f.add(d);
            if (!e.overlaps(f, std::min(searchPad, best))) continue;
            double dd = segSegDist(a, b, c, d);
            if (dd < best) {
                best = dd;
                if (best < stopBelow) return best;
            }
        }
    }
    // No boundary contact: overlap is still possible if one polygon is inside the other.
    if (pointInPolygon(A[0], B) || pointInPolygon(B[0], A)) return 0.0;
    return best;
}

// Distance from point to polygon region (0 if inside).
inline double pointPolyDistance(Pt p, const Poly& P) {
    if (pointInPolygon(p, P)) return 0.0;
    double m = 1e300;
    for (size_t i = 0, n = P.size(); i < n; ++i) m = std::min(m, pointSegDist2(p, P[i], P[(i + 1) % n]));
    return std::sqrt(m);
}

inline Poly convexHull(Poly pts) {
    std::sort(pts.begin(), pts.end(), [](Pt a, Pt b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    if (pts.size() < 3) return pts;
    Poly h(2 * pts.size());
    size_t k = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(h[k - 1] - h[k - 2], pts[i] - h[k - 2]) <= 0) --k;
        h[k++] = pts[i];
    }
    for (size_t i = pts.size() - 1, t = k + 1; i-- > 0;) {
        while (k >= t && cross(h[k - 1] - h[k - 2], pts[i] - h[k - 2]) <= 0) --k;
        h[k++] = pts[i];
    }
    h.resize(k - 1);
    return h;
}

// Rotation angle (radians) that makes the minimum-area bounding box axis aligned,
// with the long side along x.
inline double minAreaRectAngle(const Poly& poly) {
    Poly h = convexHull(poly);
    double bestA = 1e300, bestT = 0;
    for (size_t i = 0; i < h.size(); ++i) {
        Pt e = h[(i + 1) % h.size()] - h[i];
        double t = -std::atan2(e.y, e.x);
        double c = std::cos(t), s = std::sin(t);
        BBox b;
        for (auto& q : h) b.add(rotate(q, c, s));
        double a = b.w() * b.h();
        if (a < bestA - 1e-9) {
            bestA = a;
            bestT = (b.w() >= b.h()) ? t : t + PI / 2;
        }
    }
    return bestT;
}

}  // namespace geo
