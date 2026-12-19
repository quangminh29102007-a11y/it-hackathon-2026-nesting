#include "svg.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>

// hue -> "#rrggbb" (s=65%, l=62%); plain hex works in every SVG renderer
static void hslHex(int hue, char* out) {
    double s = 0.65, l = 0.62, c = (1 - std::abs(2 * l - 1)) * s, hp = hue / 60.0;
    double x = c * (1 - std::abs(std::fmod(hp, 2.0) - 1)), r = 0, g = 0, b = 0;
    if (hp < 1) { r = c; g = x; } else if (hp < 2) { r = x; g = c; } else if (hp < 3) { g = c; b = x; }
    else if (hp < 4) { g = x; b = c; } else if (hp < 5) { r = x; b = c; } else { r = c; b = x; }
    double m = l - c / 2;
    std::snprintf(out, 8, "#%02x%02x%02x", int((r + m) * 255), int((g + m) * 255), int((b + m) * 255));
}

void writeSvg(const std::string& path, const Problem& pb, const std::vector<Placement>& pl, int upto,
              const std::string& caption) {
    const double margin = 40, scale = 0.25;  // 1 mm = 0.25 px -> 6000 mm = 1500 px
    const double Wpx = pb.L * scale + 2 * margin, Hpx = pb.W * scale + 2 * margin + 30;
    std::ostringstream o;
    o << "<svg xmlns='http://www.w3.org/2000/svg' width='" << Wpx << "' height='" << Hpx << "' viewBox='0 0 "
      << Wpx << " " << Hpx << "' font-family='monospace'>\n";
    o << "<rect width='100%' height='100%' fill='#ffffff'/>\n";
    o << "<text x='" << margin << "' y='24' font-size='16' fill='#222'>" << caption << "</text>\n";
    // world (mm, y up) -> screen: translate then flip y
    o << "<g transform='translate(" << margin << "," << (margin + 30 + pb.W * scale) << ") scale(" << scale << ","
      << -scale << ")'>\n";
    o << "<rect x='0' y='0' width='" << pb.L << "' height='" << pb.W
      << "' fill='#f3f1ea' stroke='#333' stroke-width='4'/>\n";
    // 500 mm grid lines
    for (double x = 500; x < pb.L; x += 500)
        o << "<line x1='" << x << "' y1='0' x2='" << x << "' y2='" << pb.W << "' stroke='#ddd' stroke-width='2'/>\n";
    const size_t n = upto < 0 ? pl.size() : std::min(pl.size(), static_cast<size_t>(upto));
    char buf[64];
    for (size_t k = 0; k < n; ++k) {
        const Placement& p = pl[k];
        const PieceType& t = pb.types[p.type];
        int hue = (p.setId * 47) % 360;
        hslHex(hue, buf);
        if (t.isCircle) {
            o << "<circle cx='" << p.center.x << "' cy='" << p.center.y << "' r='" << t.radius << "' fill='" << buf
              << "' stroke='#222' stroke-width='1.5'/>\n";
        } else {
            o << "<polygon points='";
            for (auto& v : p.world) {
                std::snprintf(buf + 32, 32, "%.2f,%.2f ", v.x, v.y);
                o << (buf + 32);
            }
            hslHex(hue, buf);
            o << "' fill='" << buf << "' stroke='#222' stroke-width='1.5'><title>" << t.id << " set " << p.setId
              << "</title></polygon>\n";
        }
    }
    o << "</g>\n</svg>\n";
    std::ofstream f(path);
    if (!f) throw std::runtime_error("cannot write " + path);
    f << o.str();
}
