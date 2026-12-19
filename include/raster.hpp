// Conservative rasterization + bitset occupancy grid.
//
// Safety argument (why the 1 mm gap can never be violated):
//   Each piece is dilated by r = gap/2 + delta (delta > 0). A cell is marked when the closed cell
//   square intersects that dilated shape (exact square-to-segment distance test, no sampling).
//   Two pieces whose marked cell sets are disjoint have disjoint dilated shapes, therefore their
//   true distance is >= 2r = gap + 2*delta. Placements are integer cell offsets, so the mask
//   computed once per orientation is exact for every position.
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "geometry.hpp"

struct Mask {
    int i0 = 0, j0 = 0;  // relative index of the first column / row (may be negative)
    int ncols = 0, nrows = 0;
    // spans[r] = list of [a,b] (inclusive) relative column indices marked in row j0 + r
    std::vector<std::vector<std::pair<int, int>>> spans;
    long long cells = 0;
};

// poly in local coordinates; cell (i,j) covers [i*h,(i+1)*h] x [j*h,(j+1)*h].
Mask rasterizePolygon(const geo::Poly& poly, double h, double r);
Mask rasterizeCircle(geo::Pt c, double R, double h, double r);

class Grid {
public:
    Grid() = default;
    Grid(int cols, int rows, int pad);
    void clear();
    int cols() const { return cols_; }
    int rows() const { return rows_; }
    int pad() const { return pad_; }

    // first set bit >= from in row j (returns cols_ if none)
    int nextOne(int j, int from) const;
    // first clear bit >= from in row j (returns cols_ if none)
    int nextZero(int j, int from) const;
    // first start z >= from of a run of >= len clear bits (returns cols_ if none)
    int nextZeroRun(int j, int from, int len) const;
    void setSpan(int j, int a, int b);

    // Bottom-left search: smallest cx (then smallest cy) with cx in [0,cxMax], cy in [0,cyMax],
    // cx < cxLimit. Returns false if nothing found.
    // ystep > 1 scans every ystep-th row first, then refines around the best row (much faster for big pieces).
    bool findLeftmost(const Mask& m, int cxMax, int cyMax, int cxLimit, int& outCx, int& outCy, int ystep = 1) const;
    void place(const Mask& m, int cx, int cy);
    // runs of set bits in row j as [a,b] (inclusive)
    void rowRuns(int j, std::vector<std::pair<int, int>>& out) const;
    bool fits(const Mask& m, int cx, int cy) const;

    const std::vector<uint64_t>& data() const { return bits_; }
    void restore(const std::vector<uint64_t>& d) { bits_ = d; }

private:
    int cols_ = 0, rows_ = 0, pad_ = 0, words_ = 0;
    std::vector<uint64_t> bits_;
    const uint64_t* row(int j) const { return bits_.data() + static_cast<size_t>(j) * words_; }
    uint64_t* row(int j) { return bits_.data() + static_cast<size_t>(j) * words_; }
};
