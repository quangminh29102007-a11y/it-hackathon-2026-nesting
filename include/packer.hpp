// Nesting engine: maximise the number of complete sets on an L x W sheet.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "problem.hpp"
#include "raster.hpp"

struct SolverConfig {
    double timeLimit = 60.0;   // seconds (wall clock) for the whole run
    double resolution = 1.0;   // raster cell size in mm (smaller = tighter, slower)
    double safety = 0.002;     // extra clearance per side (mm): real gap >= 1 + 2*safety
    int rotations = 4;         // equally spaced angles (4 => 0/90/180/270)
    bool minRectAngles = false; // also try the angle of the minimum-area bounding box (+k*90)
    int threads = 0;           // 0 = auto
    uint64_t seed = 12345;
    int ystepDiv = 24;         // row step = max(1, piece_rows / ystepDiv); 0 = exhaustive
    double alpha = -1;         // rotation score x + alpha*width; <0 = random mix per attempt
    bool verbose = true;
};

struct Orientation {
    int type = 0;
    double theta = 0;      // radians, CCW
    geo::Pt shift;         // local = R(theta)*p + shift ; local bbox starts at (0,0)
    double w = 0, h = 0;   // exact local bbox size
    Mask mask;
};

struct PlacedItem {
    int type = 0;
    int orient = 0;   // index into Packer::orients_
    int cx = 0, cy = 0;
};

struct Stats {
    int upperBound = 0;
    int attempts = 0;
    double seconds = 0;
    std::vector<std::pair<double, int>> history;  // (time, n) whenever n improves
};

class Packer {
public:
    Packer(const Problem& pb, const SolverConfig& cfg);
    // Returns placements of complete sets only (set ids 1..n), already exact-checked.
    std::vector<Placement> solve();
    const Stats& stats() const { return stats_; }
    // Converts raw items (in placement order) into final placements with set ids.
    std::vector<Placement> toPlacements(const std::vector<PlacedItem>& items, int nSets) const;

private:
    const Problem& pb_;
    SolverConfig cfg_;
    std::vector<Orientation> orients_;
    std::vector<std::vector<int>> orientsOfType_;
    int gridCols_ = 0, gridRows_ = 0, pad_ = 0;
    std::chrono::steady_clock::time_point start_;
    Stats stats_;

    std::mutex mu_;
    std::atomic<int> bestN_{0};
    std::vector<PlacedItem> bestItems_;
    std::atomic<long long> stats_attempts_{0};
    double tileEnd_ = 0;

    double elapsed() const;
    bool timeUp() const { return elapsed() >= cfg_.timeLimit; }
    void buildOrientations();
    // Places items in the given order on the fixed sheet. Pieces that do not fit are skipped.
    // Returns unplaced area; fills 'placed' and 'failed' (indices into order).
    double runAttempt(Grid& g, const std::vector<int>& orderTypes, double alpha, double abortAbove,
                      std::vector<PlacedItem>& placed, std::vector<int>& failed, bool clearFirst = true) const;
    // --- periodic tile strategy (all sets are identical) ---
    struct Tile {
        int m = 0;                       // sets inside one tile
        std::vector<PlacedItem> items;   // tile pieces (cell coordinates)
        double len = 0;                  // exact x-extent of the tile (mm)
        int period = 0;                  // interlocking shift between copies (cells)
        double score = -1;               // fractional number of sets on the sheet
    };
    bool evalTile(Grid& g, int m, const std::vector<int>& orderTypes, double alpha, Tile& out,
                  std::vector<PlacedItem>& placed, std::vector<int>& failed) const;
    int minPeriod(const Grid& g, int maxShift) const;
    Tile searchTile(int m, double seconds, uint64_t seed);
    int assembleTile(const Tile& t, std::vector<PlacedItem>& items, uint64_t seed);
    void tileWorker(int tid);
    bool greedyFeasible(Grid& g, int n, std::vector<PlacedItem>& placed);
    void improveWorker(int tid);
    void publish(int n, const std::vector<PlacedItem>& items);
};
