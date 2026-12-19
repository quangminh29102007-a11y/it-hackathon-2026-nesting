// nester: IT Hackathon 2026 (HCMIU) fabric nesting solver.
//
//   nester input.json output.json [options]
//   nester -i input.json -o output.json --time 60 --svg layout.svg
//   cat input.json | nester > output.json          (stdin/stdout when no files are given)
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>

#include "packer.hpp"
#include "problem.hpp"
#include "svg.hpp"
#include "validator.hpp"

static void usage() {
    std::cerr <<
        "usage: nester [input.json] [output.json] [options]\n"
        "  -i, --input FILE     input JSON ('-' = stdin, default)\n"
        "  -o, --output FILE    output JSON ('-' = stdout, default)\n"
        "  -t, --time SEC       wall-clock budget in seconds (default 60; contest limit is 120)\n"
        "  --res MM             raster cell size in mm (default 1.0; 0.5 = tighter but slower)\n"
        "  --rot K              K equally spaced rotations (default 4 = 0/90/180/270)\n"
        "  --minrect            also try min-area-bounding-box angles (+k*90 deg)\n"
        "  --alpha A            rotation choice score = x + A*width (default: random mix)\n"
        "  --ystep-div D        coarse row step = piece_rows / D (default 24, 0 = exhaustive)\n"
        "  --threads N          worker threads (default: min(4, cores))\n"
        "  --seed S             random seed (default 12345)\n"
        "  --svg FILE           write the final layout as SVG\n"
        "  --frames DIR         write DIR/frame_XX.svg showing the layout being built step by step\n"
        "  --nframes N          number of frames (default 12)\n"
        "  -q, --quiet          no progress on stderr\n";
}

int main(int argc, char** argv) {
    std::string in = "-", out = "-", svg, framesDir;
    int nframes = 12;
    SolverConfig cfg;
    std::vector<std::string> positional;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { usage(); std::exit(2); }
            return argv[++i];
        };
        if (a == "-h" || a == "--help") { usage(); return 0; }
        else if (a == "-i" || a == "--input") in = next();
        else if (a == "-o" || a == "--output") out = next();
        else if (a == "-t" || a == "--time" || a == "--time_limit") cfg.timeLimit = std::stod(next());
        else if (a == "--res") cfg.resolution = std::stod(next());
        else if (a == "--rot") cfg.rotations = std::stoi(next());
        else if (a == "--no-minrect") cfg.minRectAngles = false;
        else if (a == "--minrect") cfg.minRectAngles = true;
        else if (a == "--threads") cfg.threads = std::stoi(next());
        else if (a == "--ystep-div") cfg.ystepDiv = std::stoi(next());
        else if (a == "--alpha") cfg.alpha = std::stod(next());
        else if (a == "--seed") cfg.seed = std::stoull(next());
        else if (a == "--svg") svg = next();
        else if (a == "--frames") framesDir = next();
        else if (a == "--nframes") nframes = std::stoi(next());
        else if (a == "-q" || a == "--quiet") cfg.verbose = false;
        else if (!a.empty() && a[0] == '-' && a != "-") { std::cerr << "unknown option " << a << "\n"; usage(); return 2; }
        else positional.push_back(a);
    }
    if (!positional.empty()) in = positional[0];
    if (positional.size() > 1) out = positional[1];

    try {
        Problem pb = loadProblem(in);
        Packer packer(pb, cfg);
        std::vector<Placement> pl = packer.solve();

        // Output sorted by set id (placement order is kept for the frames).
        std::vector<Placement> sorted = pl;
        std::stable_sort(sorted.begin(), sorted.end(),
                         [](const Placement& a, const Placement& b) { return a.setId < b.setId; });
        writeSolution(out, pb, sorted);

        ValidationReport rep = validate(pb, pl, CheckOptions{});
        const Stats& st = packer.stats();
        std::ostringstream cap;
        cap.setf(std::ios::fixed);
        cap.precision(2);
        cap << "n=" << rep.nValidSets << " (upper bound " << st.upperBound << ")  WA=" << rep.wasteArea
            << " mm2  utilization=" << rep.utilization * 100 << "%  time=" << st.seconds << "s";
        if (cfg.verbose) {
            std::cerr << "RESULT " << cap.str() << "  attempts=" << st.attempts << "  min gap=" << (rep.minGap > 1e299 ? std::string("n/a") : std::to_string(rep.minGap))
                      << " mm  violations=" << rep.violations << "\n";
        }
        if (!svg.empty()) writeSvg(svg, pb, pl, -1, cap.str());
        if (!framesDir.empty()) {
            std::filesystem::create_directories(framesDir);
            for (int f = 1; f <= nframes; ++f) {
                int upto = static_cast<int>((static_cast<long long>(pl.size()) * f + nframes - 1) / nframes);
                char name[64];
                std::snprintf(name, sizeof name, "/frame_%02d.svg", f);
                writeSvg(framesDir + name, pb, pl, upto,
                         "step " + std::to_string(f) + "/" + std::to_string(nframes) + "  pieces " +
                             std::to_string(upto) + "/" + std::to_string(pl.size()) + "  " + cap.str());
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        // Always leave a valid (empty) answer: n = 0 is still a legal submission.
        try { writeSolution(out, Problem{}, {}); } catch (...) {}
        return 1;
    }
    return 0;
}
