// Independent checker that mirrors the official rules (see docs/REPORT.md).
#pragma once
#include <string>
#include <vector>

#include "problem.hpp"

struct ValidationReport {
    bool formatOk = true;
    int nClaimed = 0;          // distinct set_id values
    int nValidSets = 0;        // complete sets with no violation ("after removing violating sets")
    int nStrict = 0;           // 0 if ANY violation exists (worst-case reading of the statement)
    double wasteArea = 0;      // L*W - nValidSets*A
    double utilization = 0;    // nValidSets*A / (L*W)
    double minGap = 1e300;     // smallest piece-to-piece distance found
    int violations = 0;
    std::vector<std::string> errors;  // human-readable, truncated list
    std::vector<int> badSets;         // set ids that contain a violation / are incomplete
};

struct CheckOptions {
    double eps = 1e-6;        // official tolerance
    double gapRequired = 1.0; // g
    int maxErrors = 50;
};

// Checks placements given in sheet coordinates (vertices/centers as submitted).
ValidationReport validate(const Problem& pb, const std::vector<Placement>& sub, const CheckOptions& opt);
