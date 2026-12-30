// Niff's garden (docs/garden-and-door.md). Wib & Wob: "one sprout, very slow, only hums. nothing to win."
//
// The garden is a date: the day its soil was first dug, kept in WWDOS_HOME/GARDEN.TXT. What grows there is
// worked out from the wall clock each time somebody looks, so it goes on while the desk is off, and no key,
// command, rain or hum has anything to change. The report stays "nothing yet" for two and a half days; then
// there is one sprout, and every three days it is one character taller, up to seven.
//
// WWDOS_GARDEN_SCALE (tests only) makes the garden's clock run that many times faster.
#include "desk_clock.h"
#include "garden.h"

#define Uses_TDeskTop
#define Uses_TProgram
#define Uses_TWindow
#define Uses_TFrame
#include <tvision/tv.h>

#include "command_params.h"
#include "core/json_utils.h"
#include "describe.h"
#include "desk_feature.h"
#include "resident_life.h"
#include "row_view.h"
#include "sound/soft.h"
#include "sound/sound_host.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>

namespace {

using KV = std::map<std::string, std::string>;

const double kDay = 86400;
const double kFirst = 2.5 * kDay;     // from the digging to the sprout
const double kEach = 3 * kDay;        // from one character to the next
// The sprout from the soil up. It has no flower.
const char* const kSprout[] = {",", ")", "(", ")", "(", ")", "'"};
const int kMost = sizeof kSprout / sizeof *kSprout;

// modules/wibwob-2026/primers/being-niff-small.txt, whole (test_garden_door.py compares it): never redraw Niff here.
const char* const kNiff[] = {" ₍ᐢ..ᐢ₎  ", "^^^^^^^^ "};
const int kNiffX = 3, kNiffW = 8;

double wall() { return ww::wallSeconds(); }

struct Bed { double dug = 0, rained = 0, hummed = 0; } g_bed;   // wall clock seconds; 0: not yet
double g_scale = 1;
bool g_saved = true;
std::vector<std::string> g_shown;                                // window ids
sound::SoftVoice g_voice;
double g_humAt = 0, g_rainLook = 0;
int g_hums = 0;                                                  // since the desk started

std::string file() { return life::home() + "/GARDEN.TXT"; }

void save() {
    const std::string path = file();
    std::ofstream f(path + ".tmp", std::ios::trunc);
    f << "; Niff's garden: when the soil was dug, when it last rained there, when Niff last hummed\n" << std::fixed
      << "dug " << g_bed.dug << "\nrained " << g_bed.rained << "\nhummed " << g_bed.hummed << "\n";
    f.close();
    g_saved = f && std::rename((path + ".tmp").c_str(), path.c_str()) == 0;
}

void load() {
    std::ifstream f(file());
    for (std::string line; std::getline(f, line);) {
        std::sscanf(line.c_str(), "dug %lf", &g_bed.dug);
        std::sscanf(line.c_str(), "rained %lf", &g_bed.rained);
        std::sscanf(line.c_str(), "hummed %lf", &g_bed.hummed);
    }
}

double age() { return g_bed.dug ? std::max(0.0, wall() - g_bed.dug) * g_scale : 0; }
int height() { return age() < kFirst ? 0 : std::min(kMost, 1 + (int)((age() - kFirst) / kEach)); }

std::string span(double s) {
    struct { double size; const char* name; } units[] = {{kDay, "day"}, {3600, "hour"}, {60, "minute"}};
    for (const auto& u : units)
        if (s >= u.size) {
            const long n = (long)(s / u.size);
            return std::to_string(n) + " " + u.name + (n == 1 ? "" : "s");
        }
    return "less than a minute";
}
double since(double when) { return std::max(0.0, wall() - when); }

// Three to five soft notes, each near the one before.
void hum() {
    static const int scale[] = {57, 60, 62, 64, 67, 69};         // A-3 C-4 D-4 E-4 G-4 A-4
    sound::Note n;
    sound::softPatch("hum", n.patch);
    double at = sound::clockMs();
    int step = 1 + (int)(sound::chance() * 3);
    for (int left = 3 + (int)(sound::chance() * 3); left > 0; --left) {
        n.midi = scale[step];
        n.vel = 26;
        n.durMs = 450 + sound::chance() * 500;
        g_voice.at(at, n, "niff", "hum");
        at += n.durMs + 120;
        step = std::max(0, std::min(5, step + (sound::chance() < 0.5 ? -1 : 1)));
    }
    g_bed.hummed = wall();
    ++g_hums;
    save();
}
// Four to nine minutes between hums; a test's fast clock shortens that, but not to a song.
double rest(double least, double most) { return std::max(4.0, (least + sound::chance() * (most - least)) / g_scale); }

// Rain that falls on a window showing the garden, as the weather itself tells it.
void lookForRain(TWwdosApp& app) {
    bool handled = false;
    const std::string w = ww::featuresExec(app, "get_weather", {}, &handled);
    if (!handled || (w.find("\"sky\":\"rain\"") == std::string::npos && w.find("\"sky\":\"drizzle\"") == std::string::npos)) return;
    for (const auto& id : g_shown) {
        const size_t at = w.find("{\"id\":\"" + id + "\"");
        if (at == std::string::npos) continue;
        const size_t on = w.find("\"falling_on\":", at);
        if (on == std::string::npos || w.compare(on + 13, 4, "true") != 0) continue;
        const bool fresh = since(g_bed.rained) > 60;             // once a minute is enough for the file
        g_bed.rained = wall();
        if (fresh) save();
        return;
    }
}

void tick(TWwdosApp& app) {
    if (g_shown.empty()) return;
    const double now = wall();
    if (now >= g_rainLook || g_rainLook > now + 60) { g_rainLook = now + 1; lookForRain(app); }
    if (g_humAt > now + 3600) g_humAt = now + rest(20, 60);      // the wall clock was set back
    if (now >= g_humAt) {
        if (!life::asleep()) hum();
        g_humAt = now + rest(240, 540);
    }
    g_voice.tick(sound::clockMs());
}

void start(TWwdosApp&) {
    load();
    if (const char* s = std::getenv("WWDOS_GARDEN_SCALE")) g_scale = std::max(1.0, std::atof(s));
}

}  // namespace

namespace garden {

void show(const std::string& window) {
    if (!g_bed.dug) { g_bed.dug = wall(); save(); }
    if (g_shown.empty()) {
        g_voice.begin(window);
        g_humAt = wall() + rest(20, 60);
    }
    g_shown.push_back(window);
}

void leave(const std::string& window) {
    g_shown.erase(std::remove(g_shown.begin(), g_shown.end(), window), g_shown.end());
    if (g_voice.window == window) g_voice.begin(g_shown.empty() ? "" : g_shown.front());
}

std::string report() { return height() ? "one sprout" : "nothing yet"; }

int sproutX(int w) { return w * 2 / 3; }

std::vector<std::string> rows(int w, int h) {
    ww::Grid g(w, h);
    const int soil = h - 4;                                      // three rows of it, and the report under them
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < w; ++x) {
            unsigned k = (unsigned)x * 374761393u + (unsigned)y * 668265263u;   // scattered, and the same each time
            k = (k ^ (k >> 13)) * 1274126177u;
            k = (k ^ (k >> 16)) % 14;
            if (k < 3) g.put(x, soil + y, k == 0 ? "." : k == 1 ? "·" : ",");
        }
    for (int i = 0; i < 2; ++i) g.put(kNiffX, soil - 2 + i, kNiff[i]);
    for (int i = 0; i < height(); ++i) g.put(sproutX(w), soil - 1 - i, kSprout[i]);
    // The hum goes up from beside Niff and is gone.
    for (int i = 0; g_bed.hummed && i < 2; ++i) {
        const double t = since(g_bed.hummed) - i * 1.6;
        if (t >= 0 && t < 7) g.put(kNiffX + kNiffW + 1 + (int)(t / 1.4) + i, soil - 3 - (int)(t / 1.8), "~");
    }
    g.centre(h - 1, report());
    return g.rows();
}

std::string says() {
    const int n = height();
    std::string s = report();
    if (n) s += ", " + std::to_string(n) + (n == 1 ? " character" : " characters") + " tall";
    if (g_bed.hummed) s += "; Niff hummed " + span(since(g_bed.hummed)) + " ago";
    if (g_bed.rained) s += "; it rained on the garden " + span(since(g_bed.rained)) + " ago";
    return s;
}

std::string stateJson() {
    auto ago = [](double when) { return when ? std::to_string((long)since(when)) : std::string("null"); };
    const int n = height();
    return "{\"report\":\"" + report() + "\",\"says\":\"" + json_escape(says()) + "\",\"dug\":" + (g_bed.dug ? "true" : "false") +
           ",\"age\":\"" + (g_bed.dug ? span(age()) : "") + "\",\"age_s\":" + std::to_string((long long)age()) +
           ",\"sprouts\":" + (n ? "1" : "0") + ",\"height\":" + std::to_string(n) + ",\"hummed_s_ago\":" + ago(g_bed.hummed) +
           ",\"hums\":" + std::to_string(g_hums) + ",\"rained_s_ago\":" + ago(g_bed.rained) +
           ",\"saved\":" + (g_saved ? "true" : "false") + "}";
}

}  // namespace garden

namespace {

class TGardenWindow : public TWindow, public ww::Describable {
public:
    explicit TGardenWindow(const TRect& r) : TWindowInit(&TWindow::initFrame), TWindow(r, "Niff's garden", wnNoNumber) {
        options |= ofTileable;
        TRect in = getExtent();
        in.grow(-1, -1);
        insert(view = new ww::TRowView(in));
        refresh();
    }
    void refresh() { view->show(garden::rows(view->size.x, view->size.y)); }
    void changeBounds(const TRect& r) override { TWindow::changeBounds(r); refresh(); }
    void sizeLimits(TPoint& min, TPoint& max) override { TWindow::sizeLimits(min, max); min.x = 24; min.y = 9; }
    void shutDown() override;
    TPoint inside() const { return view->size; }
    std::string describeState() const override { return "Niff's garden: " + garden::says(); }
    bool describeText(std::vector<std::string>& out) const override { out = view->rows; return true; }
    WW_COLOUR_PALETTE_OVERRIDE

    std::string id;
private:
    ww::TRowView* view;
};

TGardenWindow* g_window = nullptr;   // there is one garden

void TGardenWindow::shutDown() {
    if (g_window == this) { g_window = nullptr; garden::leave(id); }
    TWindow::shutDown();
}

const int kW = 38, kH = 15;

void open(TWwdosApp& app, const KV& kv) {
    if (g_window) { g_window->select(); return; }
    const Params p(kv);
    const TRect d = TProgram::deskTop->getExtent();
    const int w = p.num("w", kW), h = p.num("h", kH);
    const int x = p.num("x", std::max(0, (d.b.x - w) / 2)), y = p.num("y", std::max(0, (d.b.y - h) / 2));
    g_window = new TGardenWindow(TRect(x, y, x + std::max(24, w), y + std::max(9, h)));
    g_window->id = ww::deskInsert(app, g_window);
    garden::show(g_window->id);
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    if (name == "open_garden") {
        const bool there = g_window != nullptr;
        open(app, kv);
        return "{\"ok\":true,\"id\":\"" + g_window->id + "\"" + (there ? ",\"already_open\":true,\"says\":\"there is one garden: it came to the front and stayed where it was\"" : "") + "}";
    }
    if (Params(kv).str("action", "state") != "state") return "err action is state; there is nothing to do in the garden";
    std::string where;                                      // the cell of the window it comes out of the soil at, as window_text and a sprite with win= count them
    if (g_window) {
        const TPoint in = g_window->inside();
        where = "\"sprout_x\":" + std::to_string(1 + garden::sproutX(in.x)) + ",\"sprout_y\":" + std::to_string(1 + in.y - 5) + ",";
    }
    return "{\"ok\":true,\"id\":\"" + std::string(g_window ? g_window->id : "") + "\"," + where + garden::stateJson().substr(1);
}

const char* spawn(TWwdosApp& app, const KV& kv) { open(app, kv); return nullptr; }
bool matches(TWindow* w) { return dynamic_cast<TGardenWindow*>(w) != nullptr; }

}  // namespace

WW_DESK_FEATURE(garden) {
    f.commands = {
        {"open_garden", "Open Niff's garden: bare soil, and after days of real time one sprout. Nothing makes it faster (optional x, y, w, h). There is one garden: when it is open it comes to the front, and the answer has already_open", false},
        {"garden", "action=state: the report (\"nothing yet\" or \"one sprout\"), the sprout's height in characters, sprout_x and sprout_y (the cell of the window where it stands, or will), how old the garden is, when Niff last hummed and when it last rained there. Changes nothing", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV&) { return name == "garden" ? std::string() : name; };
    f.windowTypes = {{"garden", spawn, matches, nullptr, kW, kH}};
    f.menu = {{"Niff's ~g~arden", "open_garden"}};
    f.start = start;
    f.tick = [](TWwdosApp& app) { tick(app); if (g_window) g_window->refresh(); };
}
