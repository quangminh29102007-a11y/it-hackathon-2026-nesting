// Static SVG rendering of a layout (no interactive app needed: open the file in any browser).
#pragma once
#include <string>
#include <vector>

#include "problem.hpp"

// Draws the first 'upto' placements (all if upto < 0). y axis is flipped so (0,0) is bottom-left.
void writeSvg(const std::string& path, const Problem& pb, const std::vector<Placement>& pl, int upto = -1,
              const std::string& caption = "");
