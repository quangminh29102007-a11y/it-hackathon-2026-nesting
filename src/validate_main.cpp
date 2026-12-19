// validate: independent checker for an (input, output) pair.
//   validate input.json output.json [--quiet]
// Exit code 0 = valid (no violation), 1 = violations found, 2 = usage / format error.
#include <iostream>
#include <string>

#include "problem.hpp"
#include "validator.hpp"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: validate input.json output.json [--quiet]\n";
        return 2;
    }
    bool quiet = argc > 3 && std::string(argv[3]) == "--quiet";
    try {
        Problem pb = loadProblem(argv[1]);
        std::string err;
        std::vector<Placement> sub = loadSolution(argv[2], pb, err);
        if (!err.empty()) {
            std::cout << "FORMAT ERROR: " << err << "\n";
            return 2;
        }
        ValidationReport rep = validate(pb, sub, CheckOptions{});
        if (!quiet)
            for (auto& e : rep.errors) std::cout << "  - " << e << "\n";
        std::cout.setf(std::ios::fixed);
        std::cout.precision(4);
        std::cout << (rep.violations == 0 && rep.badSets.empty() ? "VALID" : "INVALID")
                  << "  n=" << rep.nValidSets << "  n_if_any_violation_zeroes=" << rep.nStrict
                  << "  WA=" << rep.wasteArea << " mm2  utilization=" << rep.utilization * 100
                  << "%  min_gap=" << (rep.minGap > 1e299 ? -1.0 : rep.minGap) << " mm  violations=" << rep.violations
                  << "\n";
        return rep.violations == 0 && rep.badSets.empty() ? 0 : 1;
    } catch (const std::exception& e) {
        std::cout << "ERROR: " << e.what() << "\n";
        return 2;
    }
}
