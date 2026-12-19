#include "problem.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>

#include "json.hpp"

using geo::Pt;

std::string readFile(const std::string& path) {
    std::stringstream ss;
    if (path == "-") {
        ss << std::cin.rdbuf();
    } else {
        std::ifstream f(path, std::ios::binary);
        if (!f) throw std::runtime_error("cannot open " + path);
        ss << f.rdbuf();
    }
    return ss.str();
}

double Problem::setArea() const {
    double a = 0;
    for (auto& t : types) a += t.area * t.quantity;
    return a;
}

int Problem::piecesPerSet() const {
    int n = 0;
    for (auto& t : types) n += t.quantity;
    return n;
}

Problem loadProblem(const std::string& path) {
    mjson::Value root = mjson::parse(readFile(path));
    if (!root.isObj()) throw std::runtime_error("input root must be an object");
    Problem pb;
    if (auto v = root.get("L"); v && v->isNum()) pb.L = v->num;  // demo files omit L/W
    if (auto v = root.get("W"); v && v->isNum()) pb.W = v->num;
    const mjson::Value* pcs = root.get("pieces");
    if (!pcs || !pcs->isArr()) throw std::runtime_error("missing 'pieces' array");
    for (auto& p : pcs->arr) {
        PieceType t;
        if (auto v = p.get("id"); v && v->isStr()) t.id = v->str;
        else if (v && v->isNum()) t.id = std::to_string(static_cast<long long>(v->num));
        if (auto v = p.get("quantity"); v && v->isNum()) t.quantity = static_cast<int>(v->num + 0.5);
        if (auto v = p.get("radius"); v && v->isNum()) {
            t.isCircle = true;
            t.radius = v->num;
            t.area = geo::PI * t.radius * t.radius;
        } else if (auto vv = p.get("vertices"); vv && vv->isArr()) {
            for (auto& q : vv->arr) {
                if (!q.isArr() || q.arr.size() < 2) throw std::runtime_error("bad vertex in " + t.id);
                t.verts.push_back({q.arr[0].num, q.arr[1].num});
            }
            double a = geo::signedArea(t.verts);
            t.area = std::abs(a);
            if (t.verts.size() < 3 || t.area <= 0) throw std::runtime_error("degenerate polygon " + t.id);
        } else {
            throw std::runtime_error("piece " + t.id + " has neither vertices nor radius");
        }
        if (t.quantity > 0) pb.types.push_back(std::move(t));
    }
    return pb;
}

static void writeNum(std::ostream& o, double v, int dec) {
    if (std::abs(v) < 0.5 * std::pow(10.0, -dec)) v = 0.0;  // avoid "-0.000"
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", dec, v);
    o << buf;
}

void writeSolution(const std::string& path, const Problem& pb, const std::vector<Placement>& pl, int dec) {
    std::ostringstream o;
    o << "{\"placements\": [\n";
    for (size_t k = 0; k < pl.size(); ++k) {
        const Placement& p = pl[k];
        const PieceType& t = pb.types[p.type];
        o << "  {\"set_id\": " << p.setId << ", \"piece_id\": \"" << mjson::escape(t.id) << "\", ";
        if (t.isCircle) {
            o << "\"center\": [";
            writeNum(o, p.center.x, dec);
            o << ", ";
            writeNum(o, p.center.y, dec);
            o << "]}";
        } else {
            o << "\"vertices\": [";
            for (size_t i = 0; i < p.world.size(); ++i) {
                if (i) o << ",";
                o << "[";
                writeNum(o, p.world[i].x, dec);
                o << ",";
                writeNum(o, p.world[i].y, dec);
                o << "]";
            }
            o << "]}";
        }
        o << (k + 1 < pl.size() ? ",\n" : "\n");
    }
    o << "]}\n";
    if (path == "-") {
        std::cout << o.str();
    } else {
        std::ofstream f(path, std::ios::binary);
        if (!f) throw std::runtime_error("cannot write " + path);
        f << o.str();
    }
}

std::vector<Placement> loadSolution(const std::string& path, const Problem& pb, std::string& err) {
    std::vector<Placement> out;
    mjson::Value root = mjson::parse(readFile(path));
    const mjson::Value* arr = root.get("placements");
    if (!arr || !arr->isArr()) { err = "missing 'placements' array"; return out; }
    std::map<std::string, int> idx;
    for (size_t i = 0; i < pb.types.size(); ++i) idx[pb.types[i].id] = static_cast<int>(i);
    for (auto& e : arr->arr) {
        Placement p;
        auto sid = e.get("set_id");
        auto pid = e.get("piece_id");
        if (!sid || !sid->isNum() || !pid || !pid->isStr()) { err = "placement without set_id/piece_id"; return {}; }
        p.setId = static_cast<int>(sid->num);
        auto it = idx.find(pid->str);
        if (it == idx.end()) { err = "unknown piece_id " + pid->str; return {}; }
        p.type = it->second;
        if (auto c = e.get("center"); c && c->isArr() && c->arr.size() >= 2) {
            p.center = {c->arr[0].num, c->arr[1].num};
        } else if (auto v = e.get("vertices"); v && v->isArr()) {
            for (auto& q : v->arr) p.world.push_back({q.arr[0].num, q.arr[1].num});
        } else {
            err = "placement of " + pid->str + " has neither center nor vertices";
            return {};
        }
        out.push_back(std::move(p));
    }
    return out;
}
