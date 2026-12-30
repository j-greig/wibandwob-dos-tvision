// The parts as a plain C library, for tools/land.py: worlds without a desk.
#include <cstring>
#include <string>

#include "place.h"

namespace {
struct Door { land::Place place; std::string text; };
const char* keep(Door* d, std::string s) { d->text = std::move(s); return d->text.c_str(); }
std::string quoted1(const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c == '\n') o += "\\n"; else o += c; } return o + "\""; }
std::string moans(const std::vector<land::Moan>& all) {
    std::string o = "[";
    for (auto& m : all) o += (o.size() > 1 ? "," : "") + ("[" + std::to_string(m.line) + ",") + quoted1(m.what) + "]";
    return o + "]";
}
}  // namespace

extern "C" {
Door* land_open(const char* text) { auto* d = new Door; d->place.load(text); return d; }
void land_close(Door* d) { delete d; }
const char* land_line(Door* d, const char* text) { return keep(d, d->place.line(text)); }
double land_length(Door* d) { return d->place.length(); }
const char* land_moans(Door* d) { return keep(d, moans(d->place.moans)); }
const char* land_check(Door* d, int w, int h) { return keep(d, moans(d->place.check(w, h))); }
const char* land_lines(Door* d) { return keep(d, d->place.lines()); }
const char* land_language() { static const std::string s = land::Place::language(); return s.c_str(); }
// The camera at a second, for a light or a shadow of your own: where it is, ahead, right, up (three numbers each), then cells for a block one block off, across and down.
void land_eye(Door* d, double t, int w, int h, double* n) {
    const land::Eye e = d->place.camera(t, w, h);
    int i = 0;
    for (const land::V& v : {e.at, e.ahead, e.right, e.up}) { n[i++] = v.x; n[i++] = v.y; n[i++] = v.z; }
    n[i++] = e.fx; n[i++] = e.fy;
}
// cells: w * h * 3 numbers, the character, its ink and its paper as 0xRRGGBB. Gives back who is where, as JSON.
const char* land_frame(Door* d, double t, int w, int h, uint32_t* cells) {
    const land::Frame f = d->place.frame(t, w, h);
    std::memcpy(cells, f.cells.data(), f.cells.size() * sizeof(land::Cell));
    std::string o = "[";
    for (auto& s : f.seen) {
        if (s.thing) continue;
        char b[160];
        std::snprintf(b, sizeof b, ",\"x\":%.1f,\"y\":%.1f,\"face\":%d,\"hidden\":%.2f,\"out\":%s}", s.x, s.y, s.face, s.hidden, s.out ? "true" : "false");
        o += (o.size() > 1 ? "," : "") + std::string("{\"name\":") + quoted1(s.name) + ",\"saying\":" + quoted1(s.saying) + b;
    }
    return keep(d, o + "]");
}
}
