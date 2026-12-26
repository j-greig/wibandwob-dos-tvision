// What the house looks like (house.h): each room with its frame, its light and whoever is in it, the weather behind them,
// and the little windows people speak in. Beings are the kit's own drawings, copied.
#include "house.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace removals {

static unsigned hash(int x, int y, int s = 0) { unsigned h = (unsigned) x * 374761393u + (unsigned) y * 668265263u + (unsigned) s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static double chance(int x, int y, int s = 0) { return (hash(x, y, s) & 0xFFFF) / 65536.; }
// Four by four, so that light has an even grain and not a noisy one.
static double grain(int x, int y) { static const int b[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}; return (b[(y & 3) * 4 + (x & 3)] + .5) / 16; }

// ---------------------------------------------------------------- beings

struct Body { std::vector<std::u32string> rows; int w; };
static Body body(int w, const Being& b, double clock) {
    const bool shut = b.asleep || b.blink < 0, stride = !b.way.empty() || std::abs(b.to - b.x) > .6;
    const bool open = b.talk > 0 && (int) (clock * 7) % 2;
    Body o;
    o.w = 11;
    if (w == kWib || w == kWob) {
        const bool wib = w == kWib;
        const std::u32string tl = wib ? U"╭" : U"┌";
        const char32_t left = shut ? U'-' : wib ? U'◕' : U'○', right = b.asleep ? U'-' : wib ? U'○' : (shut ? U'-' : U'◕');
        const std::u32string mouth = b.asleep ? (wib ? U"◡" : U"─") : open ? (wib ? U"o" : U"v") : wib ? U"◡" : U"─";
        o.rows = {tl + U"─┐`````" + tl + U"─┐", std::u32string(U"│") + left + U"│`````│" + right + U"│", U"│`└─────┘`│", U"│````" + mouth + U"````│", U"└────┬────┘"};
        o.rows[0].replace(3, 5, U"     "); o.rows[1].replace(3, 5, U"     ");
        if (stride && (int) (clock * 5) % 2) for (const char32_t* r : {U"     │", U"    ╱│╲", U"    ││ ╲", U"    ││  ╲"}) o.rows.push_back(r);
        else for (const char32_t* r : {U"     │", U"    ╱│╲", U"   ╱ │ ╲", U"  ╱  │  ╲"}) o.rows.push_back(r);
    } else if (w == kCat) {
        o.w = 12;
        const char32_t* tail = stride ? ((int) (clock * 5) % 2 ? U"(```````)──╮" : U"(```````)──╯") : U"(```````)───";
        o.rows = {b.asleep ? ((int) clock % 4 < 2 ? U" /ᐠ-ﻌ-ᐟ\\  z" : U" /ᐠ-ﻌ-ᐟ\\ zZ") : shut ? U" /ᐠ-ﻌ-ᐟ\\" : U" /ᐠ｡ﻌ｡ᐟ\\", tail, U" \\_____/", stride && (int) (clock * 7) % 2 ? U"  uu  uu" : U"   uu uu"};
    } else if (w == kNiff) { o.w = 9; o.rows = {shut ? U" ₍ᐢ-.-ᐢ₎" : U" ₍ᐢ..ᐢ₎"}; }
    else if (w == kBart) {
        o.w = 19;
        o.rows = {U",_    /) (\\    _,", U" >>  <<,_,>>  <<", U"//   _0.-.0_   \\\\", U"'.\\_/       \\_.'/", U" '-.\\.--.--./-.'", U" __/`:`:Y:`:`\\ _", U"(\\_|`:`:`|`:`:`|_)", U"    |:`:`:|:`:`:|", U"    |:`:`:|:`:`:|"};
        if (shut) { o.rows[2][6] = U'-'; o.rows[2][10] = U'-'; }
    } else if (w == kMech) {
        o.w = 11;
        o.rows = {U"  ┌───┐", shut ? U" ┌│- -│┐" : U" ┌│◡`◡│┐", U" │└───┘│", U" │`````│", U" │`````│", U"╱│╲   ╱│╲"};
    } else {
        o.w = 9;
        o.rows = {U" ╭╮╭╮╭╮", U"╭╯╰╯╰╯╰╮", shut ? U"│`-`-``│" : U"│`◕`◕``│", open ? U"│``o```│" : U"│``◡```│", U"│╭╮╭╮╭╮│", U"╰╯╰╯╰╯╰╯"};
        if (w == kWibbler2) o.rows = {U" ╭╮╭╮╭╮", U"╭╯╰╯╰╯╰╮", shut ? U"│```-``│" : U"│```◕``│", shut ? U"│`-````│" : U"│`○````│", shut ? U"│```-``│" : U"│```◕``│", U"│``````│", U"│╭╮╭╮╭╮│", U"╰╯╰╯╰╯╰╯"};
    }
    return o;
}

void House::drawBeing(Picture& p, int w, int x, int feet, const Room& r, int, int) {
    const Being& b = who[w];
    const Body o = body(w, b, clock);
    const int up = b.hop > 0 ? (int) (std::sin(b.hop / .5 * M_PI) * 3) : 0, y0 = feet - (int) o.rows.size() + 1 - up;
    double v = 0;
    for (int k = 2; k < o.w; k += 2) { const int xx = std::max(1, std::min(r.W() - 2, (int) b.x + 1 + k)), yy = r.H() - 6; v += (r.warm[(size_t) yy * r.W() + xx] + r.cool[(size_t) yy * r.W() + xx]) / (o.w / 2); }
    const bool lit = v > .22;
    for (size_t i = 0; i < o.rows.size(); ++i) for (size_t k = 0; k < o.rows[i].size(); ++k) {
        const char32_t c = o.rows[i][k];
        const int xx = x + (int) k, yy = y0 + (int) i;
        if (c == U' ' || xx < 1 || xx > p.W - 2) continue;
        const char32_t ch = c == U'`' ? U' ' : c;
        if (w == kWib || w == kWob) {
            if (i < 5) p.put(xx, yy, ch, 0, w == kWib ? (lit ? 13 : 5) : (lit ? 14 : 6));
            else p.put(xx, yy, ch, lit ? 15 : 7);
        } else p.put(xx, yy, ch, w == kCat ? 15 : lit ? (w == kBart ? 10 : w == kNiff ? 15 : w == kMech ? 11 : 13) : (w == kBart ? 2 : w == kMech ? 3 : w == kNiff ? 7 : 5), 0);
    }
    if (!b.holds.empty() && !b.asleep) p.text(std::min(x + 11, p.W - 7), feet - 3, wide(b.holds), 15, 0, true);
}

// ---------------------------------------------------------------- a room

void House::inside(Picture& p, Room& r, int) {
    const std::string& n = r.kind->name;
    const auto& a = r.kind->art;
    const double hr = hour();
    if (n == "study") {
        static const struct { const char* label; const char* key; } rows[] = {{"rooms moved", "moved"}, {"asked for", "asked"}, {"steps", "steps"}, {"jars", ""}, {"ducks", ""}, {"holes", ""}};
        for (int i = 0; i < 6; ++i) {
            const int v = i == 3 ? 14 : i == 4 ? 1 : i == 5 ? (int) std::count_if(rooms.begin(), rooms.end(), [](const Room& q) { return q.hand; }) : (count.count(rows[i].key) ? count.at(rows[i].key) : 0);
            const std::string num = std::to_string(v), lab = rows[i].label;
            p.text(3, 4 + i, wide(lab), 14); p.text(17 - (int) num.size() + 1, 4 + i, wide(num), 15);
        }
    } else if (n == "clock") {
        const double cx = 11.5, cy = 6, h12 = std::fmod(hr, 12) / 12 * 2 * M_PI, m = std::fmod(hr, 1) * 2 * M_PI;
        // One letter for every row of a steep hand, or for every column of a flat one, so it has no gaps.
        auto hand = [&](double ang, double len, int ink) {
            const double dx = std::sin(ang) * len * 2, dy = -std::cos(ang) * len;
            const bool flat = std::abs(dx) > 1.6 * std::abs(dy);
            const int n = (int) std::lround(std::max(1.0, flat ? std::abs(dx) : std::abs(dy)));
            const char32_t mark = std::abs(dy) < .3 * std::abs(dx) ? U'─' : std::abs(dx) < .45 * std::abs(dy) ? U'│' : (dx > 0) == (dy < 0) ? U'/' : U'\\';
            for (int k = 1; k <= n; ++k) p.put((int) std::lround(cx + dx * k / n), (int) std::lround(cy + dy * k / n), mark, ink);
        };
        for (int i = 0; i < 12; ++i) { const double k = i * M_PI / 6; const int x = (int) std::lround(cx + std::sin(k) * 8.6), y = (int) std::lround(cy - std::cos(k) * 4); if (i % 3) p.put(x, y, U'·', 14); else p.text(x - (i == 0), y, wide(i == 0 ? "12" : std::to_string(i)), 14); }
        hand(m, 3.6, 15); hand(h12, 2.5, 14); p.put((int) cx, (int) cy, U'o', 15);
        const double sw = std::sin(clock * M_PI) * .32 - r.push * .004;
        for (int y = 0; y < 9; ++y) p.put(12 + (int) std::lround(std::sin(sw) * y * 1.3), 13 + y, U'|', 14);
        const int bx = 11 + (int) std::lround(std::sin(sw) * 9 * 1.3);
        p.text(bx, 22, U"(o)", 15);
    } else if (n == "telly") {
        for (size_t y = 0; y < a.size(); ++y) for (size_t x = 0; x < a[y].size(); ++x) if (a[y][x] == U'.' && x > 28 && x < 45 && y > 2 && y < 11 && a[y].find(U"......") != std::u32string::npos && x + 1 < a[y].size() && (a[y][x + 1] == U'.' || a[y][x - 1] == U'.') && a[y][29] == U'|') p.put((int) x + 1, (int) y + 1, U' ', 15, 0);
        const double on = r.lamps.size() > 1 ? r.lamps[1].on : r.lamps[0].on;
        size_t row = 3; while (row < a.size() && a[row].find(U"......") == std::u32string::npos) ++row;
        const size_t col = row < a.size() ? a[row].find(U"......") : 0;
        if (on > .3 && !past.empty()) for (int f = 0; f < std::min(floors, 6); ++f) for (int c = 0; c < std::min(cols, 12); ++c) {
            const char k = past.front()[(size_t) f * cols + c];
            if (k == ' ') continue;
            const int i = k - 'A';
            p.put((int) (col + 1 + c), (int) (row + 1 + 5 - f), rooms[i].kind->title[0], i == who[kWib].room ? 13 : i == who[kWob].room ? 14 : i == who[kCat].room ? 15 : 11);
        }
    } else if (n == "weather") {
        for (int x = 2; x < p.W - 3; ++x) for (int k = 0; k < 2; ++k) {
            if (chance(x, k, 7) > .28) continue;
            const double fall = std::fmod(clock * (7 + 3 * chance(x, k, 8)) + 20 * chance(x, k, 9), 8.5);
            const int y = 5 + (int) fall, xx = x + (int) (r.push * -.04 * fall);
            if (y < 12 && xx > 0 && xx < p.W - 1) p.put(xx, y, U'\'', 9);
        }
    } else if (n == "boiler" || n == "kitchen") {
        const Lamp& f = r.lamps[n == "boiler" ? 1 : 1];
        if (f.kind == 'f') for (size_t y = 0; y < a.size(); ++y) for (size_t x = 0; x < a[y].size(); ++x) if (a[y][x] == U':' && x < 14 && (a[y].find(U"::::") != std::u32string::npos)) {
            const double v = chance((int) x, (int) (y * 3 + clock * 6)) + (y % 3) * .1;
            if (f.on > .2) p.put((int) x + 1, (int) y + 1, v > .75 ? U'^' : v > .4 ? U'\'' : U'.', v > .6 ? 14 : 12);
        }
    }
    if (!r.water.empty() && n == "bath") {
        size_t y = 0; while (y < a.size() && a[y].find(U"._________''") == std::u32string::npos) ++y;
        for (int x = 4; x < 38; ++x) { const double v = r.water[x]; p.put(x, (int) y + 1 - (v > .8 ? 1 : 0), v > .35 ? U'^' : v < -.35 ? U'_' : U'~', 11); }
    }
}

Picture House::draw(int me) {
    Room& r = rooms[me];
    const int w = r.W(), h = r.H();
    Picture p(w, h);
    const auto& a = r.kind->art;
    for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) {
        const double warm = r.warm[(size_t) y * w + x], cool = r.cool[(size_t) y * w + x], v = warm + cool;
        const char32_t c = y - 1 < (int) a.size() && x - 1 < (int) a[y - 1].size() ? a[y - 1][x - 1] : U' ';
        if (c == U' ') {                        // wall
            const double g = grain(x, y);
            if (v * .95 > g) p.put(x, y, v > .85 + g * .4 ? U':' : U'.', warm >= cool * .9 ? 6 : 8, 0);
        } else if (c == U'`') { if (v > .95 && grain(x, y) < .2) p.put(x, y, U'.', 6, 0); }
        else {
            int ink = v < .13 ? 8 : v < .5 ? 7 : 15;
            for (const Tint& t : r.kind->tints) if (x - 1 >= t.x && x - 1 < t.x + t.w && y - 1 >= t.y && y - 1 < t.y + t.h && v >= .13) ink = v > .5 ? t.colour : t.colour >= 8 ? t.colour - 8 : t.colour;
            if (ink == 0) ink = 8;
            p.put(x, y, c, ink, 0);
        }
    }
    if (r.plugged) {                             // a calculator that fits. It counts the steps nobody took.
        const std::string moved = std::to_string(count.count("moved") ? count.at("moved") : 0), sum = "4x" + moved + "=";
        const size_t at = (size_t) std::fmod(clock * 1.6, sum.size() + 9);
        const std::string shown = at == 0 ? "4" : at == 1 ? "4" : at < sum.size() - 1 ? moved.substr(0, at - 1) : std::to_string(4 * std::atoi(moved.c_str()));
        const char now = at < sum.size() ? sum[at] : ' ';
        for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) p.put(x, y, U' ', 0, 7);
        for (int x = 2; x < w - 2; ++x) p.put(x, 2, U' ', 10, 0);
        p.text(w - 4 - (int) shown.size(), 2, wide(shown), 10, 0, true);
        static const char* const keys[] = {"789/", "456x", "123-", "0.=+"};
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
            const char c = keys[y][x]; const bool down = c == now && std::fmod(clock * 1.6, 1) < .6;
            const int kx = 2 + x * 5, ky = 4 + y * 2;
            for (int i = 0; i < 4; ++i) p.put(kx + i + down, ky, i == 1 ? (char32_t) c : U' ', 15, down ? 10 : 2);
            if (!down) { p.put(kx + 4, ky, U'▄', 0, 7); for (int i = 1; i < 5; ++i) p.put(kx + i, ky + 1, U'▀', 0, 7); }
        }
    } else inside(p, r, me);
    if (table && r.floor == 0 && !r.hand) {      // one table through every open door on the ground floor
        const int top = h - 5;
        for (int x = 1; x < w - 1; ++x) {
            const int gx = (int) r.x + x;
            p.put(x, top, U'_', 15, 0); p.put(x, top + 1, U'=', 7, 0);
            for (int y = top + 2; y < h - 1; ++y) p.put(x, y, gx % 24 == 5 || gx % 24 == 6 ? U'|' : y == h - 2 ? U'_' : U' ', 7, 0);
        }
        for (int gx = (int) r.x - (int) r.x % 12; gx < r.x + w; gx += 12) {
            const int x = gx - (int) r.x;
            if (gx % 24 == 0) { p.put(x, top - 2, (int) (clock * 5 + gx) % 3 ? U'\'' : U',', 14, 0); p.put(x, top - 1, U'i', 15, 0); p.put(x, top, U'!', 15, 0); }
            else if (x > 0 && x + 3 < w) p.text(x, top, U"(__)", 15, 0, true);
        }
    }
    for (const Lamp& l : r.lamps) if (l.kind == 'l' && !r.plugged) {
        const double cord = 1 + l.drop;
        int lx = l.x + 1, ly = 1;
        for (int k = 1; k <= l.drop; ++k) { const int x = l.x + 1 + (int) std::lround(std::sin(l.swing) * k * 2), y = (int) std::lround(std::cos(l.swing) * k); p.put(x, std::max(1, y), l.swing > .25 ? U'\\' : l.swing < -.25 ? U'/' : U'|', 7); }
        lx = l.x + 1 + (int) std::lround(std::sin(l.swing) * cord * 2); ly = std::max(1, (int) std::lround(std::cos(l.swing) * cord));
        p.text(lx - 2, ly, U"/___\\", l.on > .4 ? 14 : 8, 0, true);
        if (l.on > .4) p.put(lx, ly + 1, U'o', 15, 0);
    }
    for (int k : {kBart, kMech, kNiff, kWibbler, kWibbler2, kWob, kWib, kCat}) if (who[k].room == me) {
        // The bed is up off the floor, and so is anybody in it.
        const bool inBed = who[k].asleep && r.kind->name == "bedroom" && k <= kWob;
        drawBeing(p, k, (int) std::lround(who[k].x) + 1, h - 2 - (inBed ? 3 : 0) - (r.kind->name == "garden" ? 1 : 0), r, 0, 0);
    }
    // The frame.
    const bool held = (r.hand && r.hand != 4) || active == me;
    double most = 0;
    for (size_t i = 0; i < r.warm.size(); i += 7) most += r.warm[i] + r.cool[i];
    most = most * 7 / r.warm.size();
    const int ink = held ? 15 : most > .12 ? 7 : 8;
    const char32_t *f = held ? U"╔═╗║╚╝" : U"┌─┐│└┘";
    for (int x = 1; x < w - 1; ++x) { p.put(x, 0, f[1], ink, 0); p.put(x, h - 1, f[1], ink, 0); }
    for (int y = 1; y < h - 1; ++y) { p.put(0, y, f[3], ink, 0); p.put(w - 1, y, f[3], ink, 0); }
    p.put(0, 0, f[0], ink, 0); p.put(w - 1, 0, f[2], ink, 0); p.put(0, h - 1, f[4], ink, 0); p.put(w - 1, h - 1, f[5], ink, 0);
    for (const Thing& t : things) p.text((int) (t.x - r.x), (int) (t.y - r.y), wide(t.art), 15, 0, true);
    if (r.hand == 1 || r.hand == 2) p.text(w - 8, 0, r.hand == 1 ? U"◤ wib " : U"◤ wob ", 0, r.hand == 1 ? 13 : 14, true);
    p.text(2, 0, held ? U"[■]" : U"[ ]", held ? 10 : ink, 0, true);
    const std::u32string t = U" " + wide(r.plugged ? "Calculator" : r.kind->title) + U" ";
    p.text((w - (int) t.size()) / 2, 0, t, held ? 15 : most > .12 ? 15 : 7, 0, true);
    for (int s = 0; s < 2; ++s) {
        const int x = s ? w - 1 : 0, d = (int) std::lround(r.door[s]);
        if (d > 0) {
            for (int y = h - 1 - d; y < h - 1; ++y) {
                const double v = r.warm[(size_t) y * w + (s ? w - 2 : 1)] + r.cool[(size_t) y * w + (s ? w - 2 : 1)];
                p.put(x, y, y == h - 2 ? U'_' : v > grain(x, y) ? U'.' : U' ', y == h - 2 ? 7 : 6, 0);
            }
            p.put(x, h - 2 - d, s ? U'┤' : U'├', ink, 0);
        } else if (r.outer[s] && !held) for (int y = h - 11; y < h - 5; ++y) p.put(x, y, U'¦', sunHeight() > 0 ? 11 : 1, 0);
    }
    if (r.kind->name == "garden" && count.count("garden eaten") && count.at("garden eaten") > 1) {      // until tomorrow
        static const int bite[] = {5, 9, 12, 15, 14, 17, 16, 13, 14, 11, 6};
        for (int y = 2; y < 13; ++y) for (int x = w - bite[y - 2]; x < w; ++x) p.put(x, y, x == w - bite[y - 2] ? (y < 7 ? U'(' : U'{') : U' ', 2, 0);
    }
    if (held) p.text(w - (r.hand == 1 || r.hand == 2 ? 12 : 5), 0, U"[↑]", 10, 0, true);
    const int rows = std::max(1, (int) std::lround(h * r.down));
    if (rows < h) { p.H = rows; p.c.resize((size_t) w * rows); }        // rolled up
    return p;
}

// ---------------------------------------------------------------- everything behind

static const char32_t* const kGary[] = {
    U"  /\\        /\\", U" //\\\\      //\\\\", U"(/\\`\\\\,,,,//`/\\)", U"   \\```````/", U"  (___)(___)-.", U"   (0)``(0)```-._", U"    |~```~`,``-._", U"    |``````|``-._",
    U"    |`````/\\```-._        __..---'''''-.._.._", U"    |`````|`\\```-._``_.--'````````````````_``.", U"    )`````|``\\``````````````````````````\\`\\``\\", U"   /``````|```\\`````````````````````````|``\\`\\",
    U"  /_....__)````\\````````````````````````|```\\\\", U" /````````\\`````|``````````````````````/``````))", U"|``````````|````|`````````````````````/``````((((", U"|``````````|````|````````````````````/````````))))",
    U"|`()`()````|`````\\`````|``````````|``_.-'`````(((", U"`.````````.'``````._.`|______..|`|-'|", U"  '------'           |`||`|     |`||`|", U"                     |`||`|     |`||`|", U"                     |`||`|     |`||`|", U"                     |`||`|     |`||`|",
    U"               _____`|`||`|_____|`||`|", U"              /```````|``/```````|`|`|", U"              \\________\\__\\_______\\__\\"};

void House::outside(Picture& p) {
    const double high = sunHeight(), hr = hour(), a = sunrise(), b = sunset(), k = (hr - a) / (b - a);
    const bool day = high > .22, low = high > -.25 && !day;
    // The sky is letters too, thicker towards where the light is.
    for (int y = 0; y < ground && y < p.H; ++y) for (int x = 0; x < p.W; ++x) {
        const double up = 1 - (double) y / ground;
        if (day || low) {
            // Bands of colour, a row at a time, and clouds that go over slowly, whole letters at a time.
            const double here = high + (y % 2 ? .035 : 0) + (y % 4 == 2 ? .018 : 0), rise = 1 - up;
            const int bg = high > .30 ? (cloud > .6 ? 7 : 3) : here > .08 + rise * .34 ? 3 : here > -.02 && rise > .8 - high ? 6 : here > -.24 + (1 - rise) * .2 ? 1 : 0;
            const double drift = x + clock * .22, v = std::sin(drift * .031 + y * .11 + 1) + std::sin(drift * .073 - y * .23) * .7 + std::sin(drift * .017 + y * .35 + 4) * .9 + std::sin(drift * .19 + y * .9) * .25 + cloud * 1.2;
            const double edge = v - 1.45, g = grain(x, y);
            p.put(x, y, edge > .7 * g ? (edge > .45 + g * .4 ? U'#' : U':') : U' ', bg == 0 ? 8 : 15, bg);
        }
        else { const double s = chance(x, y, 1); const bool tw = chance(x, y, (int) (clock * .4) + 11) < .03; p.put(x, y, s < .0025 ? (tw ? U' ' : U'*') : s < .011 ? U'.' : U' ', s < .0025 ? 15 : s < .006 ? 7 : 8, 0); }
    }
    // Whatever is up there tonight, going over from right to left.
    const bool sun = high > -.2;
    const double t = sun ? k : hr > b ? (hr - b) / (24 - b + a) : (hr + 24 - b) / (24 - b + a);
    const int cx = (int) (p.W * (.96 - .92 * t)), cy = (int) (ground - 5 - std::pow(std::sin(std::max(0., std::min(1., t)) * M_PI), .5) * (ground - 13)), rad = sun ? 6 : 4;
    const double phase = std::fmod((now() / 86400. - 10962.6) / 29.530588, 1.);     // new moon 6 Jan 2000
    for (int y = -rad; y <= rad; ++y) for (int x = -rad * 2 - 1; x <= rad * 2 + 1; ++x) {
        const double d = std::hypot(x / 2., y) / (rad + .2);
        if (d > 1 || cy + y >= ground) continue;
        if (sun) p.put(cx + x, cy + y, d > .86 ? U'\'' : d > .6 ? U':' : U'#', low ? 12 : 14);
        else {
            const double edge = std::cos(phase * 2 * M_PI) * std::sqrt(std::max(0., 1 - (double) y * y / ((rad + .2) * (rad + .2))));
            const double u = x / 2. / (rad + .2);
            const bool lit = phase < .5 ? u > edge : u < -edge;
            p.put(cx + x, cy + y, lit ? (chance(x + 40, y + 40) < .2 ? U'o' : U'#') : U'.', lit ? 15 : 8, 0);
        }
    }
    if (rain > .25) for (int i = 0; i < p.W * 2; ++i) { const int x = (int) (hash(i, 1) % p.W), y = (int) std::fmod(chance(i, 2) * ground + clock * (26 + 12 * chance(i, 3)), ground); if (chance(i, 5) < rain) p.put(x, y, U'\'', 9); }
    // The ground, and what is in it.
    for (int x = 0; x < p.W; ++x) {
        p.put(x, ground, chance(x, 0, 21) < .3 ? U'"' : chance(x, 0, 22) < .3 ? U',' : U'_', day ? 10 : 2, 0);
        for (int y = ground + 1; y < p.H; ++y) { const double c = chance(x, y, 23); p.put(x, y, c < .05 ? U'o' : c < .2 ? U'.' : c < .3 ? U'`' : U' ', 6, 0); }
    }
    const auto g = grid();
    // Under a room with nothing below it.
    for (int c = 0; c < cols; ++c) {
        int f = 0;
        while (f < floors) {
            if (g[(size_t) f * cols + c] >= 0) { ++f; continue; }
            int e = f;
            while (e < floors && g[(size_t) e * cols + c] < 0) ++e;
            if (e < floors && !rooms[g[(size_t) e * cols + c]].hand) {
                const int y0 = ground - e * kTall, y1 = ground - f * kTall, x0 = left + c * kWide;
                for (int y = y0; y < y1; ++y) for (int s = 0; s < 2; ++s) {
                    const int x = x0 + (s ? 18 : 4), i = (y - y0) % 7;
                    p.text(x, y, i == 0 ? U"|_|" : U"| |", 7, 0, true);
                    if (!s && i > 0) { p.put(x + 3 + (i - 1) * 2, y, U'\\', 8); p.put(x + 13 - (i - 1) * 2, y, U'/', 8); }
                }
            }
            f = e;
        }
    }
    // On top of a room with nothing above it.
    for (int c = 0; c < cols; ++c) for (int f = 0; f < floors; ++f) {
        const int i = g[(size_t) f * cols + c];
        if (i < 0 || rooms[i].hand || rooms[i].shut || (f + 1 < floors && g[(size_t) (f + 1) * cols + c] >= 0)) continue;
        const int y = ground - (f + 1) * kTall - 1, x0 = left + c * kWide;
        if (rooms[i].kind->name == "garden") continue;
        for (int x = 0; x < kWide; x += 6) { p.text(x0 + x, y - 1, U" ___  ", 7, 0, true); p.text(x0 + x, y, U"|   |_", 7, 0, true); }
        if (rooms[i].kind->name == "boiler" || rooms[i].kind->name == "kitchen") {
            const int x = x0 + 6;
            if (c == rooms[i].col) for (int s = 0; s < 14; ++s) { const double up = std::fmod(clock * 1.4 + s, 14); const int sx = x + (int) (std::sin(up * .7 + s) * (1 + up * .3) + up * .8); if (y - 2 - (int) up >= 0) p.put(sx, y - 2 - (int) up, up < 4 ? U'(' : up < 9 ? U'o' : U'.', up < 7 ? 7 : 8); }
        }
    }
    if (p.W >= 300) {
        const int gx = left + cols * kWide + 2, gy = ground - 24;
        const bool shut = std::fmod(clock, 7) < .16 || hr > 23 || hr < 6;
        for (int y = 0; y < 25; ++y) for (int x = 0; kGary[y][x]; ++x) {
            char32_t c = kGary[y][x];
            if (c == U' ') continue;
            if (y == 5 && c == U'0' && shut) c = U'-';
            p.put(gx + x, gy + y, c == U'`' ? U' ' : c, day || low ? 15 : 7, 0);
        }
    }
}

// ---------------------------------------------------------------- what people say

static std::vector<std::string> wrap(const std::string& s, size_t w) {
    std::vector<std::string> out {""};
    size_t i = 0;
    while (i < s.size()) { size_t e = s.find(' ', i); if (e == std::string::npos) e = s.size(); const std::string word = s.substr(i, e - i); if (!out.back().empty() && out.back().size() + 1 + word.size() > w) out.push_back(""); out.back() += (out.back().empty() ? "" : " ") + word; i = e + 1; }
    return out;
}

Picture House::bubble(const Speech& s) const {
    const auto rows = wrap(s.text, s.typing ? 34 : 26);
    size_t w = s.title.size() + 6;
    for (const auto& r : rows) w = std::max(w, r.size() + (s.typing ? 1 : 0));
    Picture p((int) w + 4, (int) rows.size() + 2);
    const int bg = s.typing ? 1 : s.who == kWib ? 13 : s.who == kWob ? 14 : s.who == kCat || s.who == kDonkey ? 15 : s.who == kBart ? 10 : 11, fg = s.typing ? 15 : 0;
    for (Cell& c : p.c) { c.bg = (uint8_t) bg; c.fg = (uint8_t) fg; }
    for (int x = 0; x < p.W; ++x) { p.put(x, 0, U'─', fg); p.put(x, p.H - 1, U'─', fg); }
    for (int y = 0; y < p.H; ++y) { p.put(0, y, y == 0 ? U'┌' : y == p.H - 1 ? U'└' : U'│', fg); p.put(p.W - 1, y, y == 0 ? U'┐' : y == p.H - 1 ? U'┘' : U'│', fg); }
    p.text(2, 0, wide(" " + s.title + " "), fg, -1, true);
    size_t show = (size_t) (s.shown * (s.typing ? 20 : 45));
    for (size_t i = 0; i < rows.size(); ++i) {
        const size_t n = std::min(show, rows[i].size());
        p.text(2, 1 + (int) i, wide(rows[i].substr(0, n)), fg);
        if (s.typing && show >= rows[i].size() * 0 && n < rows[i].size()) { p.put(2 + (int) n, 1 + (int) i, U'█', fg); break; }
        show -= std::min(show, rows[i].size());
    }
    return p;
}

void House::bubblePlace(const Speech& s, int& x, int& y) const {
    const Being& b = who[s.who];
    const Picture p = bubble(s);
    if (s.who == kDonkey) { x = left + cols * kWide + 6; y = ground - 24 - p.H; return; }
    const Room& r = rooms[b.room];
    const int tall = s.who == kCat ? 4 : s.who == kNiff ? 2 : s.who == kWibbler ? 6 : s.who == kWibbler2 ? 8 : 9;
    x = std::max(1, std::min(W - p.W - 1, (int) (r.x + b.x + 6 - p.W / 2)));
    y = std::max(0, (int) (r.y + r.H() - 2 - tall - p.H + 1));
}

std::vector<Over> House::overs() const {
    std::vector<Over> out;
    auto box = [](Picture& p, int fg, int bg, bool twice) {
        const char32_t* f = twice ? U"╔═╗║╚╝" : U"┌─┐│└┘";
        for (Cell& c : p.c) c = {U' ', (uint8_t) fg, (uint8_t) bg};
        for (int x = 1; x < p.W - 1; ++x) { p.put(x, 0, f[1], fg); p.put(x, p.H - 1, f[1], fg); }
        for (int y = 1; y < p.H - 1; ++y) { p.put(0, y, f[3], fg); p.put(p.W - 1, y, f[3], fg); }
        p.put(0, 0, f[0], fg); p.put(p.W - 1, 0, f[2], fg); p.put(0, p.H - 1, f[4], fg); p.put(p.W - 1, p.H - 1, f[5], fg);
    };
    if (about) {
        // A window for every letter: PASS THE over KITCHEN.
        static const char32_t* const letters[2][7][4] = {{{U" ___", U"| _ \\", U"|  _/", U"|_|"}, {U"   _", U"  /_\\", U" / _ \\", U"/_/ \\_\\"}, {U" ___", U"/ __|", U"\\__ \\", U"|___/"}, {U" ___", U"/ __|", U"\\__ \\", U"|___/"}, {U" _____", U"|_   _|", U"  | |", U"  |_|"}, {U" _  _", U"| || |", U"| __ |", U"|_||_|"}, {U" ___", U"| __|", U"| _|", U"|___|"}},
            {{U" _  __", U"| |/ /", U"| ' <", U"|_|\\_\\"}, {U" ___", U"|_ _|", U" | |", U"|___|"}, {U" _____", U"|_   _|", U"  | |", U"  |_|"}, {U"  ___", U" / __|", U"| (__", U" \\___|"}, {U" _  _", U"| || |", U"| __ |", U"|_||_|"}, {U" ___", U"| __|", U"| _|", U"|___|"}, {U" _  _", U"| \\| |", U"| .` |", U"|_|\\_|"}}};
        const int w = 90, h = 24;
        Picture p(w, h);
        box(p, 15, 7, true);
        p.text(2, 0, U"[■]", 10, 7, true); p.text(w / 2 - 4, 0, U" About ", 15, 7, true);
        for (int row = 0; row < 2; ++row) for (int i = 0; i < 7; ++i) {
            const int x = 5 + i * 11 + (row ? 2 : i > 3 ? 4 : 0), y = 2 + row * 7;
            const bool front = row == 1 && i == 0;
            Picture q(10, 6);
            box(q, front ? 15 : 7, 0, front);
            q.text(1, 0, front ? U"[■]" : U"[ ]", front ? 10 : 7, 0, true);
            size_t across = 0;
            for (const char32_t* r : letters[row][i]) across = std::max(across, std::u32string(r).size());
            for (int k = 0; k < 4; ++k) q.text((11 - (int) across) / 2, 1 + k, letters[row][i][k], row ? 14 : 13, 0);
            for (int yy = 0; yy < q.H; ++yy) for (int xx = 0; xx < q.W; ++xx) if (Cell* c = p.at(x + xx, y + yy)) *c = q.c[(size_t) yy * q.W + xx];
        }
        auto mid = [&](int y, const std::string& s, int ink) { const auto t = wide(s); p.text((w - (int) t.size()) / 2, y, t, ink, 7, true); };
        mid(16, std::to_string(rooms.size()) + " windows. nobody gets up.", 0);
        mid(17, "wib&wob", 0);
        p.text(w / 2 - 5, 19, U"    OK    ", 15, 2, true); p.put(w / 2 + 5, 19, U'▄', 0, 7);
        for (int x = 0; x < 10; ++x) p.put(w / 2 - 4 + x, 20, U'▀', 0, 7);
        out.push_back({p, (W - w) / 2, H / 2 - 12});
    }
    if (menuAt > -2) {
        const auto m = menu();
        Picture p(44, (int) m.size() + 2);
        box(p, 0, 7, false);
        for (int i = 0; i < (int) m.size(); ++i) {
            if (m[i] == "-") { p.put(0, i + 1, U'├', 0); for (int x = 1; x < p.W - 1; ++x) p.put(x, i + 1, U'─', 0); p.put(p.W - 1, i + 1, U'┤', 0); continue; }
            const int bg = i == menuAt ? 2 : 7;
            const size_t bar = m[i].find('|');
            const std::string key = bar == std::string::npos ? "" : m[i].substr(bar + 1);
            for (int x = 1; x < p.W - 1; ++x) p.put(x, i + 1, U' ', 0, bg);
            p.text(3, i + 1, wide(m[i].substr(0, bar)), 0, bg, true);
            p.text(p.W - 3 - (int) key.size(), i + 1, wide(key), 0, bg, true);
        }
        out.push_back({p, 20, 0});
    }
    if (pointing) {                                 // three rows, so that what is beside it shows
        static const char32_t* const rows[] = {U"|\\", U"|`\\", U"|``\\", U"|/\\|"};
        for (int i = 0; i < 4; ++i) { Picture p((int) std::u32string(rows[i]).size(), 1); p.text(0, 0, rows[i], 0, 15, true); out.push_back({p, (int) std::lround(px), (int) std::lround(py) + i}); }
    }
    return out;
}

Picture House::whole() {
    Picture p(W, H);
    outside(p);
    std::vector<int> order(rooms.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return (rooms[a].hand ? 1000000 : 0) + rooms[a].z < (rooms[b].hand ? 1000000 : 0) + rooms[b].z; });
    auto paste = [&](const Picture& q, int x, int y) { for (int j = 0; j < q.H; ++j) for (int i = 0; i < q.W; ++i) if (Cell* c = p.at(x + i, y + j)) *c = q.c[(size_t) j * q.W + i]; };
    auto shade = [&](int x, int y, int w, int h) {
        for (int j = 1; j <= h; ++j) for (int i = 2; i < w + 2; ++i) if (j == h || i >= w) if (Cell* c = p.at(x + i, y + j)) { c->fg = 8; c->bg = 0; }
    };
    for (int i : order) {
        Room& r = rooms[i];
        if (r.shut) continue;
        const Picture q = draw(i);
        const int x = (int) std::lround(r.x), y = (int) std::lround(r.y);
        if (r.hand && q.H > 1) shade(x, y, q.W, q.H);
        paste(q, x, y);
    }
    for (const Speech& s : said) if (s.who == kDonkey || who[s.who].room >= 0) { int x, y; bubblePlace(s, x, y); paste(bubble(s), x, y); }
    for (const Over& o : overs()) { if (o.p.H > 1) shade(o.x, o.y, o.p.W, o.p.H); paste(o.p, o.x, o.y); }
    return p;
}

}  // namespace removals
