// The country between the old house and the new one (carry_country.h).
#include "carry_country.h"

#include <algorithm>
#include <cmath>

namespace carry { namespace country {

namespace {

const std::vector<Place> kPlaces = {
    {home, 74, 1, 0, 7}, {street, 84, 5, 7, 0}, {stairs, 88, 3, 15, 0}, {top, 100, 11, 2, 0},
    {bridge, 96, 14, 1, 11}, {wood, 100, 2, 6, 0}, {wet, 86, 8, 2, 0}, {there, 150, 12, 14, 6},
};

unsigned hash(int x, int y) {
    unsigned h = (unsigned) x * 374761393u + (unsigned) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
double start(int i) { double s = 0; while (i--) s += kPlaces[i].width; return s; }
double smooth(double u) { u = std::max(0., std::min(1., u)); return u * u * (3 - 2 * u); }
const double kPi = 3.14159265358979;

// How much higher this place is u columns in than where it began.
double rise(const Place& p, double u) {
    switch (p.kind) {
        case stairs: return 2 * std::min(9., std::max(0., std::floor((u - 6) / 8.5) + 1));
        case top: return 2.5 * std::sin(kPi * u / p.width) - 13 * smooth((u - 46) / 48);
        case bridge: return 5 * std::sin(kPi * u / p.width);
        case wood: return 2.4 * std::sin(4 * kPi * u / p.width);
        case wet: return -5 * smooth((u - 12) / 60);
        default: return 0;
    }
}

const std::vector<Thing>& all() {
    static std::vector<Thing> out;
    if (!out.empty()) return out;
    auto add = [&](int where, double x, int up, int ink, int paper, std::vector<std::string> rows) {
        size_t w = 0;
        for (const auto& r : rows) { size_t n = 0; for (unsigned char c : r) n += (c & 0xC0) != 0x80; w = std::max(w, n); }
        out.push_back({start(where) + x, up, ink, paper, (int) w, rows});
    };
    add(0, 4, 0, 14, 0, {
        "           ______________________________",
        "          /``````````````````````````````\\",
        "         /````````````````````````````````\\",
        "        /``````````````````````````````````\\",
        "       /____________________________________\\",
        "       |````````````````````````````````````|",
        "       |``.------.```````````````.------.```|",
        "       |``|``````|```````````````|``````|```|",
        "       |``|``````|```````````````|``````|```|",
        "       |``'------'```````````````'------'```|",
        "       |``````````````.------.``````````````|",
        "       |``.------.````|``````|```.------.```|",
        "       |``|``````|````|``````|```|``````|```|",
        "       |``|``````|````|`````o|```|``````|```|",
        "       |``'------'````|``````|```'------'```|",
        "       |______________|______|______________|"});
    add(0, 56, 0, 15, -1, {".--------.", "| we have |", "|  gone   |", "'----..---'", "     ||", "     ||"});
    for (int i = 0; i < 3; ++i) add(1, 6 + i * 30, 0, 14, -1, {
        "  .---.", " ( ooo )", "  '-+-'", "    |", "    |", "    |", "    |", "    |", "    |", "    |", "    |", "    |", "    |", "    |", "   _|_"});
    add(1, 16, 0, 15, 0, {".----------------.", "|`S`H`U`T`````````|", "|-----------------|", "|`.---.`.---.`.--.|", "|`|```|`|```|`|``||", "|`'---'`'---'`|`o||", "|_____________|__||"});
    add(1, 48, 0, 12, 0, {" _____ ", "/`````\\", "|=====|", "|`eat`|", "|`me``|", "|_____|"});
    add(1, 60, 0, 15, 0, {".---------------.", "|`o``o``o``o``o`|", "|---------------|", "|`all`the`other`|", "|`````keys``````|", "|_______________|"});
    add(2, 2, 0, 0, 14, {"`only`up`"});
    add(2, 46, 7, 15, -1, {"   .--.", " .(    )-.", "(___.___.__)"});
    add(2, 12, 17, 15, -1, {"    .--.", " .-(    ).", "(___.__)__)"});
    add(2, 74, 0, 0, 14, {"`more`up`"});
    add(3, 8, 0, 0, -1, {
        "|                                |", "|--.---.---.----.----.----.---.--|", "|  |```|   |````|    |````|   \\  |", "|  |```|   |_``_|    |````|    ) |", "|  |_|_|     ||      '-..-'      |", "|                                |", "|                                |", "|                                |"});
    add(3, 48, 0, 0, 15, {" .--.--. ", "(`````` )", "(`@`````)", " '-|-|-' "});
    add(3, 60, 0, 0, 15, {" .--.--. ", "( ``````)", "(``````@)", " '-|-|-' "});
    add(3, 76, 0, 4, -1, {"  \\ | /", " --(@)--", "  / | \\", "    |", "    |"});
    for (int i = 0; i < 4; ++i) add(4, 6 + i * 23, 0, 4, -1, {
        "        |", "        |", "       /|\\", "     /  |  \\", "   /    |    \\", " /      |      \\", "/       |       \\", "        |", "        |", "        |", "        |"});
    add(4, 30, -9, 14, -1, {"><(((o>"});
    add(4, 58, -12, 12, -1, {"<o)))><"});
    add(4, 80, -8, 15, -1, {"~ hello ~"});
    for (int i = 0; i < 5; ++i) add(5, 2 + i * 20 + i * i % 3, 0, i % 2 ? 10 : 14, i % 2 ? 0 : -1, {
        "      .-'''-.", "    .'```````'.", "   /```,`````` \\", "  (``````'````` )", "  (```,`````,``` )", "   \\``````````` /", "    '.``,`````.'", "      '-. .-'", "         |", "         |", "         |", "         |", "        /|\\"});
    add(5, 30, 0, 15, 0, {"`this`way`", "    |"});
    add(5, 36, 3, 15, 0, {"`also`this`way`"});
    add(5, 74, 0, 15, 4, {" .-----. ", "(`o`O`o`)", " '-|`|-' ", "   |_|"});
    add(6, 10, 0, 15, -1, {"  .-------.", " /`````````\\", "'----.|.----'", "      |", "      |", "     _)"});
    add(6, 34, 0, 0, -1, {"\\|/   \\|/    \\|/"});
    add(6, 56, 0, 14, 0, {".---------.", "|`mind`the`|", "|```mud````|", "'----..----'", "     ||"});
    add(7, 20, 0, 6, -1, {" \\|/", "--*--", " /|\\", "  |"});
    return out;
}

const Thing& newHouse() {
    static const Thing t {0, 0, 1, 15, 15, {
        "      _      ", "    /```\\    ", "  /```````\\  ", " /_________\\ ", " |`.-----.`| ", " |`|`````|`| ", " |`|`````|`| ", " |`|````o|`| ", " |_|_____|_| "}};
    return t;
}

}  // namespace

int length() { static const int n = (int) start((int) kPlaces.size()); return n; }

// The new house stands at the far end of the view, and it is small.
double houseAt() { return length() + 5; }
int houseTop() { return (int) newHouse().rows.size() - 1; }

int placeAt(double x) {
    for (int i = 0; i < (int) kPlaces.size(); ++i) { if (x < kPlaces[i].width) return i; x -= kPlaces[i].width; }
    return (int) kPlaces.size() - 1;
}

const Place& place(int i) { return kPlaces[i]; }

double height(double x) {
    double base = 0;
    for (const Place& p : kPlaces) {
        if (x < p.width || &p == &kPlaces.back()) return base + rise(p, std::max(0., x));
        base += rise(p, p.width - 1e-6);
        x -= p.width;
    }
    return base;
}

Cell air(const Place& p, int x, int y, int rows, int beat) {
    const unsigned k = hash(x, y) % 1000;
    switch (p.kind) {
        case home: return {k < 9 ? "." : k < 12 ? "*" : k < 14 ? "+" : " ", 15, 0};
        case street: return {k < 5 ? "." : " ", 13, 0};
        case top: {
            // The wind, going the other way.
            const int g = hash((x + beat) / 7, y) % 100;
            return {y < rows * 2 / 3 && g < 5 ? "~" : " ", 15, 0};
        }
        case wood: return {k < 40 ? "," : k < 70 ? "'" : " ", 10, 0};
        case wet: return {hash(x + (y - beat) / 2, y - beat) % 100 < 7 ? "/" : " ", 11, 0};
        case bridge: return {k < 2 ? "v" : " ", 6, 0};
        case there: return {k < 3 ? "-" : " ", 14, 0};
        default: return {" ", 15, 0};
    }
}

Cell earth(const Place& p, int x, int depth, int beat) {
    const unsigned k = hash(x, depth) % 100;
    switch (p.kind) {
        case home: return {depth == 0 ? "_" : k < 5 ? "." : " ", 7, p.ground};
        case street: return {depth == 0 ? "_" : depth % 3 == 2 ? (x % 12 < 9 ? "_" : "|") : depth && (x + depth / 3 * 6) % 12 == 9 ? "|" : " ", 8, p.ground};
        case stairs: return {depth == 0 ? "_" : k < 3 ? "." : " ", 3, p.ground};
        case top: return {k < 14 ? "," : k < 26 ? "'" : k < 28 ? "*" : " ", k == 26 || k == 27 ? 14 : 10, p.ground};
        case bridge:
            if (depth < 2) return {depth ? (x % 6 ? "_" : "|") : "=", 14, 4};
            return {hash((x + beat / 6) / 4, depth) % 100 < 16 ? "~" : " ", 11, p.ground};
        case wood: return {k < 12 ? "%" : k < 24 ? "," : k < 26 ? "o" : " ", 0, p.ground};
        case wet: return {depth == 0 ? "~" : k < 12 ? "\"" : " ", depth == 0 ? 11 : 0, p.ground};
        case there: return {k < 6 ? "." : k < 8 ? "," : " ", 6, p.ground};
    }
    return {" ", 0, p.ground};
}

void things(const std::function<void(const Thing&)>& each) {
    for (const Thing& t : all()) each(t);
    Thing h = newHouse();
    h.x = houseAt() - 6.5;
    each(h);
}

} }
