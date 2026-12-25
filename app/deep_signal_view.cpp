#define Uses_TKeys
#include "deep_signal_view.h"

using art::ink;

namespace {

// Drawings hidden in the stars. A space is see-through; * and # shine whatever the colour.
struct Drawing { int x, y; uint32_t colour; std::vector<const char*> rows; };
const Drawing kDrawings[] = {
    {10, 5, 0xDC3C1E, {   // Nebula Vortex: a spiral
        "       .~~.",
        "     .~~~~*.",
        "   .~~~~~~*~.",
        "  ~~~~~~#*~~~.",
        " ~~~~~##**~~~~.",
        "~~~~~####*~~~~~",
        " ~~~~~##**~~~~.",
        "  ~~~~~~#*~~~.",
        "   .~~~~~~*~.",
        "     .~~~~*.",
        "       .~~.",
    }},
    {55, 3, 0x325ADC, {   // Cosmic Eye: rings
        "     .~~~~~.",
        "   .~~.....~~.",
        "  ~~..     ..~~",
        " ~~.    *    .~~",
        "~~.    ***    .~~",
        " ~~.    *    .~~",
        "  ~~..     ..~~",
        "   .~~.....~~.",
        "     .~~~~~.",
    }},
    {15, 28, 0x8C8C8C, {   // Derelict Fleet: wrecks
        "  /==\\       /=\\",
        " /|  |\\     /| |\\",
        "< |==| >   < |=| >",
        " \\|  |/     \\| |/",
        "  \\==/       \\=/",
        "       /=\\",
        "      < * >    .  .",
        "       \\=/",
    }},
    {60, 30, 0x28D2D2, {   // Crystal Array
        "       *",
        "      /|\\",
        "     / | \\",
        "    /  *  \\",
        "   /  /|\\  \\",
        "    \\  *  /",
        "     \\ | /",
        "      \\|/",
        "       *",
    }},
};

const uint32_t kTones[] = {0x3CDC50, 0xDC3C28, 0x5078C8, 0xDCC828};

std::string num(int n) { return std::to_string(n); }

// A colour of the map, dimmed to pct.
TColorRGB dim(uint32_t rgb, int pct) {
    TColorRGB c(rgb);
    return TColorRGB(c.getRed() * pct / 100, c.getGreen() * pct / 100, c.getBlue() * pct / 100);
}

} // namespace

TDeepSignalView::TDeepSignalView(const TRect& bounds) : TArtView(bounds, "deep_signal", 0) {
    options |= ofFirstClick;
    generateMap();
    look();
    say("Deep Signal v1.0 — Probe deployed", Info);
    say("Arrow keys: move | Q/E: rotate scanner", Info);
    say("D: deep scan (3 fuel) | F: refuel at depot", Info);
    say("Find and decode all 5 signal sources!", Found);
}

// ── The map ─────────────────────────────────────────────────────────────────

void TDeepSignalView::generateMap() {
    map.assign(MAP_W * MAP_H, Cell{Empty, 0, 0, 0});
    things.clear();
    for (Cell& c : map) {
        const int r = roll(0, 100);
        c.tile = r < 8 ? Star : r < 12 ? BrightStar : r < 14 ? LargeStar : Empty;
    }
    for (const Drawing& d : kDrawings)
        for (int row = 0; row < (int)d.rows.size(); ++row)
            for (int col = 0; d.rows[row][col]; ++col) {
                const char ch = d.rows[row][col];
                if (ch == ' ' || !onMap(d.x + col, d.y + row)) continue;
                at(d.x + col, d.y + row) = {Nebula, ch, ch == '*' || ch == '#' ? 0xFFFFC8 : d.colour, 0};
            }
    asteroids(35, 12, 25);
    asteroids(50, 25, 20);
    asteroids(25, 20, 15);
    place(Signal, {{18, 10}, {65, 8}, {12, 35}, {68, 34}, {55, 15}});
    place(FuelDepot, {{30, 8}, {55, 20}, {20, 32}, {65, 38}});
    place(Anomaly, {{45, 10}, {25, 25}, {60, 28}});
    for (int dy = -1; dy <= 1; ++dy)             // room to start in
        for (int dx = -1; dx <= 1; ++dx) at(probe.x + dx, probe.y + dy).tile = Empty;
    updateCamera();
}

// A field that wanders from its first rock. They stop the scanner as well as the probe.
void TDeepSignalView::asteroids(int x, int y, int count) {
    while (count--) {
        if (!at(x, y).art) at(x, y).tile = Asteroid;
        switch (roll(0, 3)) {
            case 0: ++x; break;
            case 1: --x; break;
            case 2: ++y; break;
            case 3: --y; break;
        }
        x = std::max(1, std::min(x, MAP_W - 2));
        y = std::max(1, std::min(y, MAP_H - 2));
    }
}

// One of a kind near each point, on the first free cell a short walk finds.
void TDeepSignalView::place(Tile kind, std::initializer_list<TPoint> near) {
    int id = 0;
    for (TPoint p : near) {
        for (int tries = 0; tries < 20; ++tries) {
            Cell& c = at(p.x, p.y);
            if (c.tile < Asteroid && !c.art) {
                c.tile = kind;
                things.push_back({kind, p.x, p.y, id, false});
                break;
            }
            p.x += roll(-2, 2);
            p.y += roll(-2, 2);
            p.x = std::max(1, std::min(p.x, MAP_W - 2));
            p.y = std::max(1, std::min(p.y, MAP_H - 2));
        }
        ++id;
    }
}

// ── The scanner ─────────────────────────────────────────────────────────────

// A quarter of the circle ahead, as far as range, with no asteroid in the way.
bool TDeepSignalView::inCone(int x, int y, int range) const {
    const int dx = x - probe.x, dy = y - probe.y;
    if (!dx && !dy) return true;
    if (dx * dx + dy * dy > range * range) return false;
    const int ahead = probe.facing == North ? -dy : probe.facing == South ? dy : probe.facing == East ? dx : -dx;
    if (ahead <= 0 || std::max(std::abs(dx), std::abs(dy)) > ahead) return false;
    const int w = std::abs(dx), h = std::abs(dy);
    int cx = probe.x, cy = probe.y, err = w - h;
    for (;;) {
        const int e2 = 2 * err;
        if (e2 > -h) { err -= h; cx += dx > 0 ? 1 : -1; }
        if (e2 < w) { err += w; cy += dy > 0 ? 1 : -1; }
        if (cx == x && cy == y) return true;
        if (blocked(cx, cy)) return false;
    }
}

void TDeepSignalView::look(int range) {
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x) if (inCone(x, y, range)) at(x, y).scanned = turn;
}

void TDeepSignalView::turnScanner(int by) {
    static const char* const names[] = {"North", "East", "South", "West"};
    probe.facing = (probe.facing + by + 4) % 4;
    ++turn;
    look();
    checkDiscoveries();
    say(std::string("Scanner facing ") + names[probe.facing], Info);
}

void TDeepSignalView::deepScan() {
    if (probe.fuel < 3) return say("Not enough fuel for deep scan! (need 3)", Bad);
    probe.fuel -= 3;
    ++turn;
    look(kDeepRange);
    checkDiscoveries();
    say("DEEP SCAN: Extended range pulse!", Found);
}

void TDeepSignalView::checkDiscoveries() {
    for (Thing& t : things) {
        if (t.kind == FuelDepot || t.done || at(t.x, t.y).scanned != turn) continue;
        t.done = true;
        if (t.kind == Signal) say("SIGNAL DECODED! (" + num(++decoded) + "/5 total) Spawning analyzer...", Found);
        else say("Anomaly detected! Analyzing...", Found);
        TEvent ev {};
        ev.what = evCommand;
        ev.message.command = cmDeepSignalTerminal;
        ev.message.infoInt = t.kind == Signal ? t.id : 10 + t.id;
        putEvent(ev);
        if (t.kind == Signal && decoded >= 5) {
            victory = true;
            say("=== ALL SIGNALS DECODED! MISSION COMPLETE! ===", Good);
        }
    }
}

void TDeepSignalView::tryMove(int dx, int dy) {
    const int x = probe.x + dx, y = probe.y + dy;
    if (blocked(x, y)) return say("Asteroid blocks path!", Bad);
    if (probe.fuel <= 0) {                       // a deep scan can burn the last of it
        gameOver = true;
        return say("OUT OF FUEL! Probe is stranded.", Bad);
    }
    probe.fuel -= at(x, y).tile == Nebula ? 2 : 1;
    probe.x = x;
    probe.y = y;
    ++turn;
    updateCamera();
    look();
    checkDiscoveries();
    for (Thing& t : things)
        if (t.kind == FuelDepot && t.x == x && t.y == y && !t.done) {
            const int refuel = std::min(50, kTank - probe.fuel);
            probe.fuel += refuel;
            t.done = true;
            say("Fuel depot: +" + num(refuel) + " fuel (now " + num(probe.fuel) + ")", Good);
        }
    if (probe.fuel <= 0 && !victory) {
        say("FUEL EXHAUSTED! Probe lost in deep space.", Bad);
        gameOver = true;
    } else if (probe.fuel <= 20) {
        say("WARNING: Fuel critically low! (" + num(probe.fuel) + ")", Bad);
    }
}

void TDeepSignalView::say(const std::string& text, Tone tone) {
    log.push_back({text, tone});
    if (log.size() > LOG_LINES * 2) log.pop_front();
}

// ── The screen ──────────────────────────────────────────────────────────────

void TDeepSignalView::updateCamera() {
    const int viewW = size.x, viewH = size.y - LOG_LINES - 2;
    camX = std::max(0, std::min(probe.x - viewW / 2, MAP_W - viewW));
    camY = std::max(0, std::min(probe.y - viewH / 2, MAP_H - viewH));
}

void TDeepSignalView::draw() {
    art::Canvas c(*this, ink(0, 0));
    const int mapRows = c.h - LOG_LINES - 2;     // then the gauges, a line, and the log

    struct Look { char glyph; uint32_t colour; };
    static const Look looks[] = {{'.', 0x141928}, {'.', 0x646478}, {'*', 0xC8C8DC}, {'+', 0xC8C878}, {0, 0}, {'o', 0x827864}};
    for (int sy = 0; sy < mapRows; ++sy)
        for (int sx = 0; sx < c.w; ++sx) {
            const int x = camX + sx, y = camY + sy;
            if (!onMap(x, y)) continue;
            const Cell& cell = at(x, y);
            const bool lit = inCone(x, y, kRange);
            if (!lit && (!cell.scanned || cell.tile == Empty)) continue;
            // What was seen fades with the turns since.
            const int age = lit ? 0 : turn - cell.scanned;
            const int pct = age <= 0 ? 100 : age <= 12 ? 70 : age <= 25 ? 45 : 20;
            Look look = cell.art ? Look{cell.art, cell.colour} : cell.tile <= Asteroid ? looks[cell.tile] : Look{0, 0};
            if (x == probe.x && y == probe.y) look = {"^>v<"[probe.facing], 0x00FF00};
            else if (cell.tile > Asteroid) {
                const bool done = std::any_of(things.begin(), things.end(), [&](const Thing& t) { return t.x == x && t.y == y && t.done; });
                if (cell.tile == Signal) look = done ? Look{'S', 0x3C3C3C} : turn % 2 ? Look{'*', 0x00DC00} : Look{'S', 0xDCDC00};
                else if (cell.tile == Anomaly) look = {'?', done ? 0x502864u : turn % 3 ? 0xA032DCu : 0xDC32DCu};
                else look = {'F', done ? 0x3C3C3Cu : 0x00DCDCu};
            }
            c.put(sx, sy, look.glyph, TColorAttr(TColorRGB(lit ? 0x05080F : 0), dim(look.colour, pct)));
        }

    const int filled = std::max(0, probe.fuel * 15 / kTank);
    std::string hud = " FUEL:[" + std::string(filled, '=') + std::string(15 - filled, ' ') + "] " + num(probe.fuel) + "/" + num(kTank) +
                      "  DIR:" + "NESW"[probe.facing] + "  SIG:" + num(decoded) + "/5  T:" + num(turn) + "  [" + num(probe.x) + "," +
                      num(probe.y) + "]" + (victory ? "  ** MISSION COMPLETE **" : gameOver ? "  ** GAME OVER — R to restart **" : "");
    c.text(0, mapRows, hud, ink(0x0A0A14, victory ? 0x00FF64 : gameOver ? 0xFF3C28 : 0x8CA0C8));
    c.text(7, mapRows, hud.substr(7, 17), ink(0x0A0A14, probe.fuel > 100 ? 0x00C864 : probe.fuel > 40 ? 0xC8C800 : 0xDC321E));
    c.row(0, mapRows + 1, c.w, '-', ink(0, 0x3C3C50));
    const int first = std::max(0, (int)log.size() - LOG_LINES);
    for (int i = first; i < (int)log.size(); ++i) c.text(0, mapRows + 2 + i - first, log[i].text, ink(0, kTones[log[i].tone]));
    c.show();
}

bool TDeepSignalView::press(const KeyDownEvent& k) {
    const char ch = k.charScan.charCode;
    if (gameOver || victory) {
        if (ch != 'r' && ch != 'R') return false;
        probe = Probe{};
        decoded = 0;
        turn = 1;
        gameOver = victory = false;
        log.clear();
        generateMap();
        look();
        say("Probe redeployed. Find all 5 signals!", Info);
        return true;
    }
    switch (k.keyCode) {
        case kbUp: tryMove(0, -1); return true;
        case kbDown: tryMove(0, 1); return true;
        case kbLeft: tryMove(-1, 0); return true;
        case kbRight: tryMove(1, 0); return true;
    }
    switch (ch) {
        case 'q': case 'Q': turnScanner(-1); return true;
        case 'e': case 'E': turnScanner(1); return true;
        case 'd': case 'D': deepScan(); return true;
    }
    return false;
}

void TDeepSignalView::changeBounds(const TRect& bounds) {
    TView::changeBounds(bounds);
    updateCamera();
    drawView();
}

std::string TDeepSignalView::describeState() const {
    std::string s = std::string("deep signal game, ") + (victory ? "won" : gameOver ? "game over" : "playing") + ": turn " + num(turn) +
                    ", fuel " + num(probe.fuel) + "/" + num(kTank) + ", " + num(decoded) + " of " +
                    num((int)std::count_if(things.begin(), things.end(), [](const Thing& t) { return t.kind == Signal; })) + " signals decoded";
    if (!log.empty()) s += "; last message: " + ww::clipText(log.back().text, 60);
    return s;
}

bool TDeepSignalView::describeText(std::vector<std::string>& out) const {
    for (const auto& m : log) out.push_back(m.text);
    return true;
}

TWindow* createDeepSignalWindow(const TRect& bounds) { return artWindow<TDeepSignalView>(bounds, "Deep Signal"); }
