// Problem model: input parsing, output (placements) writing.
#pragma once
#include <string>
#include <vector>

#include "geometry.hpp"

struct PieceType {
    std::string id;
    int quantity = 0;
    bool isCircle = false;
    double radius = 0;   // circles
    geo::Poly verts;     // polygons, original order (CCW in the input)
    double area = 0;     // exact area of one piece
};

struct Problem {
    double L = 6000, W = 1500;
    double gap = 1.0;  // fixed by the statement (not in the file)
    std::vector<PieceType> types;
    double setArea() const;
    int piecesPerSet() const;
};

// One placed piece in final (sheet) coordinates.
struct Placement {
    int setId = 0;          // 1-based
    int type = 0;           // index into Problem::types
    double theta = 0;       // rotation (radians, CCW) applied to the input polygon
    geo::Pt t;              // translation: world = R(theta) * p + t   (circle: center = t)
    geo::Poly world;        // transformed vertices (same order as input), empty for circles
    geo::Pt center;         // circles only
};

Problem loadProblem(const std::string& path);           // path "-" = stdin
void writeSolution(const std::string& path, const Problem& pb, const std::vector<Placement>& pl,
                   int decimals = 10);                     // path "-" = stdout
std::vector<Placement> loadSolution(const std::string& path, const Problem& pb, std::string& err);
std::string readFile(const std::string& path);
