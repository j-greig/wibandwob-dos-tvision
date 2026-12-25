#define Uses_TKeys
#include "micropolis_ascii_view.h"

#include <cstring>
#include <sys/stat.h>

namespace {

const int kWorldW = 120, kWorldH = 100, kSeed = 1337;
const int kQuery = 5;

// The tools on the keys 1 to 9, by their numbers in vendor/MicropolisCore/MicropolisEngine/src/tool.h.
const struct { int id; const char *name, *cost; } kTools[] = {
    {kQuery, "Query", "$0"}, {7, "Bulldoze", "$1"}, {9, "Road", "$10"}, {6, "Wire", "$5"}, {0, "Res", "$100"},
    {1, "Com", "$100"}, {2, "Ind", "$100"}, {13, "CoalPwr", "$3k"}, {14, "NucPwr", "$5k"}};

const struct { int ticks; const char *label, *word; } kSpeeds[] = {     // ticks of the city for one of the timer
    {0, "||PAUSE", "paused"}, {1, "1-SLOW", "slow"}, {4, "2-MED", "medium"}, {16, "3-FAST", "fast"}, {64, "4-ULTRA", "ultra"}};

std::string funds(const MicropolisSnapshot& s, const char* gap) {
    const int month = std::max(0, std::min(11, (int)(s.city_time % 48 / 4)));
    return "$" + std::to_string(s.total_funds) + gap + std::string("JanFebMarAprMayJunJulAugSepOctNovDec").substr(month * 3, 3) + " " +
           std::to_string(s.city_time / 48 + 1900);
}

std::string signedText(int v) { return (v >= 0 ? "+" : "") + std::to_string(v); }

std::string slotPath(int slot) { return "saves/slot" + std::to_string(slot) + ".city"; }

// The colour of a map letter. The second letter of a zone, a level or a dot, goes by the first.
uchar colourOf(char c, char zone = 0) {
    if (zone == 'r' || zone == 'c' || zone == 'i') {
        const char* levels = zone == 'r' ? "\x02\x0A\x0F" : zone == 'c' ? "\x01\x09\x0B" : "\x06\x0E\x0C";
        if (c >= '1' && c <= '3') return levels[c - '1'];
        if (c == '.') c = zone;
    }
    switch (c) {
        case '~': return 0x1F;                                          // water
        case '"': return 0x2F;                                          // woods
        case '-': case '|': case '+': case '#': case ':': return 0x08;  // roads, rail, rubble
        case 'w': return 0x0B;                                          // wire
        case 'r': return 0x02;
        case 'c': return 0x01;
        case 'i': return 0x06;
        case 'H': return 0x0D;                                          // hospital
        case 'P': return 0x1E;                                          // police
        case 'F': return 0x4F;                                          // fire station
        case '*': return 0x4E;                                          // fire, power plant
        default:  return 0x07;
    }
}

} // namespace

TMicropolisAsciiView::TMicropolisAsciiView(const TRect& bounds) : TArtView(bounds, "micropolis_ascii", 120) {
    city.initialize_new_city(kSeed, 2);
    mkdir("saves", 0777);
}

void TMicropolisAsciiView::follow(int margin) {
    const int w = std::max(1, size.x / 2), h = std::max(1, size.y - 2);     // two columns a tile, a bar above and below
    if (margin) {
        if (curX < camX + margin) camX = curX - margin;
        if (curX >= camX + w - margin) camX = curX - w + margin + 1;
        if (curY < camY + margin) camY = curY - margin;
        if (curY >= camY + h - margin) camY = curY - h + margin + 1;
    }
    camX = std::max(0, std::min(camX, kWorldW - w));
    camY = std::max(0, std::min(camY, kWorldH - h));
}

void TMicropolisAsciiView::step() {
    if (kSpeeds[speed].ticks) city.tick(kSpeeds[speed].ticks);
    if (resultTicks > 0) --resultTicks;
}

void TMicropolisAsciiView::draw() {
    art::Canvas c(*this, TColorAttr(0x07));
    for (int y = 1; y < c.h - 1; ++y)
        for (int tile = 0; tile < c.w / 2; ++tile) {
            const int wx = camX + tile, wy = camY + y - 1;
            if (wx >= kWorldW || wy >= kWorldH) continue;
            const std::string pair = city.glyph_pair_for_tile(city.tile_at(wx, wy)) + "  ";
            const bool cursor = wx == curX && wy == curY;
            c.put(tile * 2, y, pair[0], TColorAttr(cursor ? 0x70 : colourOf(pair[0])));
            c.put(tile * 2 + 1, y, pair[1], TColorAttr(cursor ? 0x70 : colourOf(pair[1], pair[0])));
        }

    if (c.h >= 2) {
        std::string hint = "[";
        for (const auto& t : kTools) if (t.id == tool) hint += t.name;
        hint += "] 1:Qry 2:Blz 3:Rd 4:Wr 5:R 6:C 7:I 8:Coal 9:Nuc  Ent:place Esc:cancel";
        if (resultTicks > 0 && !result.empty()) hint += "  >> " + result;
        c.row(0, c.h - 1, c.w, ' ', TColorAttr(0x30));
        c.text(0, c.h - 1, hint, TColorAttr(0x30));
    }
    const MicropolisSnapshot s = city.snapshot();
    c.row(0, 0, c.w, ' ', TColorAttr(0x70));
    c.text(0, 0, funds(s, "  ") + "  Pop:" + std::to_string(s.total_pop) + "  Score:" + std::to_string(s.city_score) +
        "  R:" + signedText(s.res_valve) + " C:" + signedText(s.com_valve) + " I:" + signedText(s.ind_valve) +
        "  [" + kSpeeds[speed].label + "] -/+  Slot:" + std::to_string(slot) + "  F2:save F3:load", TColorAttr(0x70));
    c.show();
}

void TMicropolisAsciiView::drawTools(TView& panel) const {
    art::Canvas c(panel, TColorAttr(0x07));
    int y = 0;
    auto line = [&](const std::string& text, uchar colour) {
        c.row(0, y, c.w, ' ', TColorAttr(colour));
        c.text(0, y++, text, TColorAttr(colour));
    };
    const MicropolisSnapshot s = city.snapshot();
    line(funds(s, " "), 0x70);
    line("Pop: " + std::to_string(s.total_pop), 0x70);
    line(std::string(c.w, '-'), 0x07);
    for (const auto& t : kTools) {
        const uchar colour = t.id == tool ? 0x1F : 0x03;
        line((t.id == tool ? ">" : " ") + std::to_string(y - 2) + " " + t.name, colour);
        c.text(std::max(0, c.w - (int)std::strlen(t.cost)), y - 1, t.cost, TColorAttr(colour));
    }
    line(std::string(c.w, '-'), 0x07);
    line(resultTicks > 0 && !result.empty() ? ">> " + result : "", 0x70);
    for (const std::string& text : {"Slot: " + std::to_string(slot), std::string("F2 save"), std::string("F3 load"), std::string("Tab: slot")})
        line(text, 0x08);
    c.show();
}

bool TMicropolisAsciiView::press(const KeyDownEvent& k) {
    const char ch = k.charScan.charCode;
    switch (k.keyCode) {
        case kbLeft: --curX; break;
        case kbRight: ++curX; break;
        case kbUp: --curY; break;
        case kbDown: ++curY; break;
        case kbPgUp: curY -= 8; break;
        case kbPgDn: curY += 8; break;
        case kbHome: curX = 60; curY = 50; break;
        case kbF2: say(city.save_city(slotPath(slot)).message); break;
        case kbF3: {
            const CityIOResult loaded = city.load_city(slotPath(slot));
            say(loaded.message);
            if (loaded.ok) camX = camY = 0;
            break;
        }
        case kbTab: slot = slot % 3 + 1; say("Slot " + std::to_string(slot)); break;
        default:
            if (ch >= '1' && ch <= '9') tool = kTools[ch - '1'].id;
            else if (ch == 'p' || ch == 'P') speed = speed == 0;
            else if (ch == '-' || ch == '_') speed = std::max(0, speed - 1);
            else if (ch == '+' || ch == '=') speed = std::min(4, speed + 1);
            else if (ch == ' ' || k.keyCode == kbEnter) { if (tool != kQuery) say(city.apply_tool(tool, curX, curY).message); }
            else if (ch == 'q' || k.keyCode == kbEsc) { tool = kQuery; result.clear(); resultTicks = 0; }
            else return false;
    }
    curX = std::max(0, std::min(curX, kWorldW - 1));
    curY = std::max(0, std::min(curY, kWorldH - 1));
    follow(2);
    return true;
}

std::string TMicropolisAsciiView::describeState() const {
    return "city simulation (seed " + std::to_string(kSeed) + ") at speed " + kSpeeds[speed].word + ", cursor at " + std::to_string(curX) + "," +
           std::to_string(curY) + ", tool " + std::to_string(tool) + ", save slot " + std::to_string(slot) +
           (result.empty() ? "" : "; last: " + ww::clipText(result, 50));
}

namespace {

class TCityTools : public TView {
public:
    TCityTools(const TRect& r, const TMicropolisAsciiView& map) : TView(r), map(map) {
        growMode = gfGrowHiX | gfGrowHiY;
        eventMask |= evBroadcast;
    }
    void draw() override { map.drawTools(*this); }
    void handleEvent(TEvent& ev) override {
        TView::handleEvent(ev);
        if (ev.what == evBroadcast && ev.message.command == cmTimerExpired) drawView();
    }
private:
    const TMicropolisAsciiView& map;
};

class TCityWindow : public TTileWindow {
public:
    TCityWindow(const TRect& bounds) : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, "WibWobCity") {
        TRect map = inside(), tools = map;
        map.b.x = tools.a.x = map.b.x - 16;
        auto* view = new TMicropolisAsciiView(map);
        insert(view);
        insert(new TCityTools(tools, *view));
    }
};

} // namespace

TWindow* createMicropolisAsciiWindow(const TRect& bounds) { return new TCityWindow(bounds); }
