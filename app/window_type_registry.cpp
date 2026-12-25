// Window type registry — single source of truth for all spawnable window types.
// Keeps api_ipc.cpp free of per-type knowledge: adding a new type only requires
// a new entry in the k_specs table below.

#include "window_type_registry.h"
#include "gradient.h"
#include "frame_file_player_view.h"
#include "transparent_text_view.h"
#include "text_editor_view.h"
#include "resident_life.h"
#include "resident_tool.h"
#include "browser_view.h"
#include "art_view.h"
#include "art_windows.h"
#include "dive.h"
#include "still.h"
#include "when_window.h"
#include "game_of_life_view.h"
#include "animated_score_view.h"
#include "contour_map_view.h"
#include "generative_lab_view.h"
#include "wibwob_view.h"
#include "quadra_view.h"
#include "snake_view.h"
#include "rogue_view.h"
#include "deep_signal_view.h"
#include "app_launcher_view.h"
#include "ascii_gallery_view.h"
#include "scramble_view.h"
#include "room_chat_view.h"
#include "paint/paint_window.h"
#include "micropolis_ascii_view.h"
#include "tvterm_view.h"
#include "cast_player.h"
#include "backrooms_tv_view.h"
#include "figlet_text_view.h"
#include "tr808_view.h"
#include "sound/sound_host.h"
#include "sound/synth_view.h"
#include "sound/score_view.h"
#include "sound/tracker_view.h"
#include "sound/midi_view.h"
#include "ascii_image_view.h"
#include "feed_view.h"

// tvision for TRect
#define Uses_TRect
#include <tvision/tv.h>

#include <cstdlib>  // atoi
#include <cstring>  // strcmp

// ── Extern declarations for spawn helpers in wwdos_app.cpp ─────────────

class TWwdosApp; // forward decl (full type used only by called functions)

extern TWindow* api_open_window_type(TWwdosApp&, const WindowTypeSpec&, const TRect*);
extern void api_spawn_test(TWwdosApp&, const TRect*);
extern void api_spawn_gradient(TWwdosApp&, const std::string&, const TRect*);
extern void api_open_animation_path(TWwdosApp&, const std::string&, const TRect*, bool frameless, bool shadowless, const std::string& title);
extern void api_open_text_view_path(TWwdosApp&, const std::string&, const TRect*);
extern void api_spawn_text_editor(TWwdosApp&, const TRect*, const std::string&);
extern void api_spawn_browser(TWwdosApp&, const TRect*);
extern void api_spawn_paint(TWwdosApp&, const TRect*);
extern void api_spawn_terminal(TWwdosApp&, const TRect*);
extern void api_spawn_wibwob(TWwdosApp&, const TRect*);
extern void api_spawn_room_chat(TWwdosApp&, const TRect*);
extern void api_spawn_backrooms_tv(TWwdosApp&, const TRect*);
extern void api_spawn_tr808(TWwdosApp&, const TRect*, const std::map<std::string, std::string>&);
extern void api_spawn_figlet_text(TWwdosApp&, const TRect*,
    const std::string& text, const std::string& font,
    bool frameless, bool shadowless);

// ── Bounds helper ─────────────────────────────────────────────────────────────

static const TRect* opt_bounds(const std::map<std::string, std::string>& kv, TRect& buf) {
    auto xi = kv.find("x"), yi = kv.find("y");
    auto wi = kv.find("w"), hi = kv.find("h");
    if (xi == kv.end() || yi == kv.end() || wi == kv.end() || hi == kv.end())
        return nullptr;
    int x = std::atoi(xi->second.c_str()), y = std::atoi(yi->second.c_str());
    int w = std::atoi(wi->second.c_str()), h = std::atoi(hi->second.c_str());
    buf = TRect(x, y, x + w, y + h);
    return &buf;
}

// ── Spawn wrappers ────────────────────────────────────────────────────────────

static const char* spawn_test(TWwdosApp& app,
                               const std::map<std::string, std::string>& kv) {
    TRect r; api_spawn_test(app, opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_gradient(TWwdosApp& app,
                                   const std::map<std::string, std::string>& kv) {
    auto it = kv.find("gradient");
    std::string kind = (it != kv.end()) ? it->second : "horizontal";
    TRect r; api_spawn_gradient(app, kind, opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_frame_player(TWwdosApp& app,
                                       const std::map<std::string, std::string>& kv) {
    auto it = kv.find("path");
    if (it == kv.end() || it->second.empty()) return "err missing path";
    auto fi = kv.find("frameless");
    auto si = kv.find("shadowless");
    auto ti = kv.find("title");
    bool frameless   = (fi != kv.end() && (fi->second == "1" || fi->second == "true"));
    bool shadowless  = (si != kv.end() && (si->second == "1" || si->second == "true"));
    std::string title = (ti != kv.end()) ? ti->second : "";
    TRect r; api_open_animation_path(app, it->second, opt_bounds(kv, r), frameless, shadowless, title); return nullptr;
}

static const char* spawn_hill(TWwdosApp& app, const std::map<std::string, std::string>& kv) {
    TRect r; auto it = kv.find("path");
    TWindow* w = api_open_window_type(app, *find_window_type_by_name("hill"), opt_bounds(kv, r));
    return it == kv.end() || it->second.empty() ? nullptr : setHillText(w, it->second);
}

static const char* spawn_house(TWwdosApp& app, const std::map<std::string, std::string>& kv) {
    TRect r; auto it = kv.find("path");
    if (it == kv.end()) return "err missing path";
    return setHouse(api_open_window_type(app, *find_window_type_by_name("house"), opt_bounds(kv, r)), it->second);
}

static const char* spawn_when(TWwdosApp& app, const std::map<std::string, std::string>& kv) {
    TRect r; auto it = kv.find("age");
    const bool aged = it != kv.end() && !it->second.empty();
    if (aged && !when::isAge(it->second)) return when::kNoAge;
    TWindow* w = api_open_window_type(app, *find_window_type_by_name("when"), opt_bounds(kv, r));
    return aged ? when::setAge(w, it->second) : nullptr;
}

static const char* spawn_text_view(TWwdosApp& app,
                                    const std::map<std::string, std::string>& kv) {
    auto it = kv.find("path");
    if (it == kv.end() || it->second.empty()) return "err missing path";
    TRect r; api_open_text_view_path(app, it->second, opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_text_editor(TWwdosApp& app,
                                      const std::map<std::string, std::string>& kv) {
    const auto it = kv.find("title");
    const std::string title = (it != kv.end()) ? it->second : "";
    TRect r; api_spawn_text_editor(app, opt_bounds(kv, r), title); return nullptr;
}

static const char* spawn_browser(TWwdosApp& app,
                                  const std::map<std::string, std::string>& kv) {
    TRect r; api_spawn_browser(app, opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_paint(TWwdosApp& app,
                                const std::map<std::string, std::string>& kv) {
    TRect r; api_spawn_paint(app, opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_terminal(TWwdosApp& app,
                                   const std::map<std::string, std::string>& kv) {
    TRect r; api_spawn_terminal(app, opt_bounds(kv, r)); return nullptr;
}
static const char* spawn_room_chat(TWwdosApp& app,
                                   const std::map<std::string, std::string>& kv) {
    TRect r; api_spawn_room_chat(app, opt_bounds(kv, r)); return nullptr;
}
static const char* spawn_backrooms_tv(TWwdosApp& app, const std::map<std::string,std::string>& kv) {
    TRect r; api_spawn_backrooms_tv(app, opt_bounds(kv, r)); return nullptr; }
// kv: preset=<name>, play=1, audio=0|1, tempo=<bpm>
static const char* spawn_tr808(TWwdosApp& app, const std::map<std::string,std::string>& kv) {
    TRect r; api_spawn_tr808(app, opt_bounds(kv, r), kv); return nullptr; }
static const char* spawn_figlet_text(TWwdosApp& app, const std::map<std::string,std::string>& kv) {
    auto ti = kv.find("text");
    if (ti == kv.end() || ti->second.empty()) return "err missing text param";
    auto fi = kv.find("font");
    std::string font = (fi != kv.end()) ? fi->second : "standard";
    auto fli = kv.find("frameless");
    auto si = kv.find("shadowless");
    bool frameless  = (fli != kv.end() && (fli->second == "1" || fli->second == "true"));
    bool shadowless = (si != kv.end() && (si->second == "1" || si->second == "true"));
    TRect r;
    api_spawn_figlet_text(app, opt_bounds(kv, r), ti->second, font, frameless, shadowless);
    return nullptr;
}

template <typename ViewType>
static bool holds(TWindow* w) {
    if (!w) return false;
    TView* start = w->first();
    if (!start) return false;
    TView* v = start;
    do {
        if (dynamic_cast<ViewType*>(v)) return true;
        v = v->next;
    } while (v != start);
    return false;
}

template <typename WindowType>
static bool isA(TWindow* w) { return dynamic_cast<WindowType*>(w) != nullptr; }

static bool match_test_pattern(TWindow*) {
    // TTestPatternWindow/TTestPatternView are local to wwdos_app.cpp.
    // The app falls back to this registry's first entry when no matcher hits.
    return false;
}

static bool match_frame_player(TWindow* w) { return holds<FrameFilePlayerView>(w) || holds<TTextFileView>(w); }
extern void api_spawn_feed(TWwdosApp&, const TRect*, const std::string&);
static const char* spawn_feed(TWwdosApp& app, const std::map<std::string,std::string>& kv) {
    TRect r; auto b = kv.find("by"); api_spawn_feed(app, opt_bounds(kv, r), b == kv.end() ? "" : b->second); return nullptr;
}
static bool match_ascii_image(TWindow* w) { return isAsciiImageWindow(w); }
static const char* spawn_synth(TWwdosApp&, const std::map<std::string,std::string>& kv) {
    sound::command("open_synth", kv); return nullptr; }
// kv: score=<name> or text=<score>, start=1
static const char* spawn_event_score(TWwdosApp&, const std::map<std::string,std::string>& kv) {
    std::string r = sound::command("open_event_score", kv);
    static std::string err;
    if (r.rfind("err", 0) == 0) { err = r; return err.c_str(); }
    return nullptr; }
// kv: track=<name> or text=<song>, channels=, rows=, tempo=, play=1
static const char* spawn_tracker(TWwdosApp&, const std::map<std::string,std::string>& kv) {
    std::string r = sound::command("open_tracker", kv);
    static std::string err;
    if (r.rfind("err", 0) == 0) { err = r; return err.c_str(); }
    return nullptr; }
static const char* spawn_midi(TWwdosApp&, const std::map<std::string,std::string>& kv) {
    sound::command("open_midi", kv); return nullptr; }

// ── Registry table ────────────────────────────────────────────────────────────
// Add new window types here — nowhere else.

// A window that needs only its bounds gives its create function and default size (0 is nine
// tenths of the desk) and no spawn. A picture made with art_view.h needs no matcher either.

static const WindowTypeSpec k_specs[] = {
    // type, spawn, matches, create, width, height
    { "test_pattern", spawn_test, match_test_pattern },
    { "gradient", spawn_gradient, holds<TGradientView> },
    { "frame_player", spawn_frame_player, match_frame_player },
    { "text_view", spawn_text_view, isA<TTransparentTextWindow> },
    { "text_editor", spawn_text_editor, isA<TTextEditorWindow> },
    { "boot", nullptr, life::isBootWindow },  // the residents' boot screen
    { "dream", nullptr, life::isDreamWindow },  // a resident's dream while asleep
    { "own_time", nullptr, life::isOwnWindow },  // a resident's time of its own
    { "tool", nullptr, tools::isToolWindow },  // a program a resident wrote
    { "tool_list", nullptr, tools::isToolListWindow },  // the list of those programs
    { "film", nullptr, life::isFilmWindow },  // a waking replayed from ACTS.TXT
    { "door", nullptr, life::isDoorWindow },  // who came in by the door
    { "panel", nullptr, life::isPanelWindow },  // the operator's panel
    { "browser", spawn_browser, isA<TBrowserWindow> },
    { "verse", nullptr, nullptr, createGenerativeVerseWindow, 96, 30 },
    { "mycelium", nullptr, nullptr, createGenerativeMyceliumWindow, 96, 30 },
    { "orbit", nullptr, nullptr, createGenerativeOrbitWindow, 96, 30 },
    { "torus", nullptr, nullptr, createGenerativeTorusWindow, 90, 28 },
    { "cube", nullptr, nullptr, createGenerativeCubeWindow, 90, 28 },
    { "life", nullptr, holds<TGameOfLifeView>, createGameOfLifeWindow, 90, 28 },
    { "blocks", nullptr, nullptr, createAnimatedBlocksWindow, 84, 24 },
    { "score", nullptr, holds<TAnimatedScoreView>, createAnimatedScoreWindow, 108, 34 },
    { "ascii", nullptr, nullptr, createAnimatedAsciiWindow, 96, 30 },
    { "animated_gradient", nullptr, nullptr, createAnimatedGradientWindow, 84, 24 },
    { "monster_cam", nullptr, nullptr, createGenerativeMonsterCamWindow, 96, 30 },
    { "monster_verse", nullptr, nullptr, createGenerativeMonsterVerseWindow, 96, 30 },
    { "contour_map", nullptr, holds<TContourMapView>, [](const TRect& r) { return createContourMapWindow(r, 0, 5, 5, false, false); }, 96, 30 },
    { "generative_lab", nullptr, holds<TGenerativeLabView>, createGenerativeLabWindow, 96, 30 },
    { "monster_portal", nullptr, nullptr, createGenerativeMonsterPortalWindow, 96, 30 },
    { "when", spawn_when, nullptr, createWhenWindow, 44, 26 },
    { "room", nullptr, dive::isRoom, dive::createRoom, 58, 26 },
    { "bus", nullptr, still::isBus, still::createBus, 46, 32 },
    { "house", spawn_house, nullptr, createHouseWindow, 126, 90 },
    { "hill", spawn_hill, nullptr, createHillWindow, 80, 48 },
    { "paint", spawn_paint, isA<TPaintWindow> },
    { "micropolis_ascii", nullptr, holds<TMicropolisAsciiView>, createMicropolisAsciiWindow, 110, 34 },
    { "terminal", spawn_terminal, isA<TWibWobTerminalWindow> },
    { "room_chat", spawn_room_chat, isA<TRoomChatWindow> },
    // Internal-only types — recognised but not spawnable via IPC
    { "wibwob",            [](TWwdosApp& app, const std::map<std::string,std::string>& kv) -> const char* {
                               TRect r; api_spawn_wibwob(app, opt_bounds(kv, r)); return nullptr;
                           },                       isA<TWibWobWindow> },
    { "scramble", nullptr, isA<TScrambleWindow> },
    { "quadra", nullptr, holds<TQuadraView>, createQuadraWindow, 42, 26 },
    { "snake", nullptr, holds<TSnakeView>, createSnakeWindow, 60, 30 },
    { "rogue", nullptr, holds<TRogueView>, createRogueWindow, 80, 38 },
    { "deep_signal", nullptr, holds<TDeepSignalView>, createDeepSignalWindow, 70, 34 },
    { "backrooms_tv", spawn_backrooms_tv, holds<TBackroomsTvView> },
    { "app_launcher", nullptr, isA<TAppLauncherWindow>, createAppLauncherWindow, 63, 20 },
    { "gallery", nullptr, isA<TGalleryWindow>, createAsciiGalleryWindow, 0, 0 },
    { "figlet_text", spawn_figlet_text, isA<TFigletTextWindow> },
    { "tr808", spawn_tr808, isA<TTR808Window> },
    { "synth", spawn_synth, isA<TSynthWindow> },
    { "event_score", spawn_event_score, isA<TScoreWindow> },
    { "tracker", spawn_tracker, isA<TTrackerWindow> },
    { "midi", spawn_midi, isA<TMidiWindow> },
    { "ascii_image", nullptr, match_ascii_image },
    { "feed", spawn_feed, isA<TFeedWindow> },
    { "cast_player", nullptr, isA<TCastPlayerWindow> },   // open_cast file=
};

bool WindowTypeSpec::is(TWindow* w) const {
    if (matches) return matches(w);
    const char* art = create ? artKind(w) : nullptr;
    return art && std::strcmp(art, type) == 0;
}

const char* WindowTypeSpec::open(TWwdosApp& app, const std::map<std::string, std::string>& kv) const {
    if (spawn) return spawn(app, kv);
    TRect r;
    api_open_window_type(app, *this, opt_bounds(kv, r));
    return nullptr;
}

// ── Lookup implementations ────────────────────────────────────────────────────

const std::vector<WindowTypeSpec>& all_window_type_specs() {
    static std::vector<WindowTypeSpec> specs(
        k_specs, k_specs + sizeof(k_specs) / sizeof(k_specs[0]));
    return specs;
}

const WindowTypeSpec* find_window_type_by_name(const std::string& name) {
    for (const auto& spec : all_window_type_specs())
        if (name == spec.type) return &spec;
    return nullptr;
}

std::string get_window_types_json() {
    const auto& specs = all_window_type_specs();
    std::string json = "{\"window_types\":[";
    for (size_t i = 0; i < specs.size(); ++i) {
        if (i > 0) json += ",";
        json += "{\"type\":\"";
        json += specs[i].type;
        json += "\",\"spawnable\":";
        json += specs[i].spawnable() ? "true" : "false";
        json += "}";
    }
    json += "]}";
    return json;
}
