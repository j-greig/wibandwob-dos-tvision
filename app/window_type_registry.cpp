// Window type registry — single source of truth for all spawnable window types.
// Keeps api_ipc.cpp free of per-type knowledge: adding a new type only requires
// a new entry in the k_specs table below.

#include "dive.h"
#include "still.h"
#include "when_window.h"
#include "window_type_registry.h"
#include "app_api.h"
#include "command_params.h"
#include "desk_feature.h"
#include "gradient.h"
#include "frame_file_player_view.h"
#include "transparent_text_view.h"
#include "text_editor_view.h"
#include "resident_life.h"
#include "resident_tool.h"
#include "browser_view.h"
#include "art_view.h"
#include "art_windows.h"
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

#include <cstring>  // strcmp

using KV = std::map<std::string, std::string>;

// ── How a type with parameters of its own opens ───────────────────────────────
// Each returns nullptr, or its error.

// Where it was asked for; a size with no place is in the middle of the desk.
static const TRect* opt_bounds(const KV& kv, TRect& buf) {
    const Params p(kv);
    if (const TRect* box = p.bounds(buf)) return box;
    if (p.wide() <= 0 || p.high() <= 0) return nullptr;
    const TPoint desk = TProgram::deskTop->size;
    const int x = p.num("x", std::max(0, (desk.x - p.wide()) / 2)), y = p.num("y", std::max(0, (desk.y - p.high()) / 2));
    buf = TRect(x, y, x + p.wide(), y + p.high());
    return &buf;
}

// A window that reads only x, y, w and h.
template <void (*F)(TWwdosApp&, const TRect*)>
static const char* spawns(TWwdosApp& app, const KV& kv) {
    TRect r; F(app, opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_gradient(TWwdosApp& app, const KV& kv) {
    TRect r; api_spawn_gradient(app, Params(kv).str("gradient", "horizontal"), opt_bounds(kv, r)); return nullptr;
}

static const char* spawn_frame_player(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (p.str("path").empty()) return "err missing path";
    TRect r;
    api_open_animation_path(app, p.str("path"), p.bounds(r), p.on("frameless"), p.on("shadowless"),
                            p.str("title", fileNameOf(p.str("path")).c_str()));
    return nullptr;
}

static const char* spawn_ascii_image(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (p.str("path").empty()) return "err missing path";
    TRect r;
    return api_open_ascii_image(app, p.str("path"), p.str("title", fileNameOf(p.str("path")).c_str()), p.bounds(r)) ? nullptr
           : "err not a picture that can be read (PNG or JPEG)";
}

static const char* spawn_when(TWwdosApp& app, const KV& kv) {
    TRect r;
    const std::string age = Params(kv).str("age");
    if (!age.empty() && !when::isAge(age)) return when::kNoAge;
    TWindow* w = api_open_window_type(app, *find_window_type_by_name("when"), opt_bounds(kv, r));
    const Params p(kv);
    when::lookAt(w, p.num("place_x", 0), p.num("place_y", 0));
    return age.empty() ? nullptr : when::setAge(w, age);
}

static const char* spawn_hill(TWwdosApp& app, const KV& kv) {
    TRect r;
    const std::string path = Params(kv).str("path");
    TWindow* w = api_open_window_type(app, *find_window_type_by_name("hill"), opt_bounds(kv, r));
    const char* err = path.empty() ? nullptr : setHillText(w, path);
    if (!path.empty() && !err)
        if (auto* tile = dynamic_cast<TTileWindow*>(w)) tile->setTitle(fileNameOf(path));      // a title= of the caller's comes after this
    return err;
}

static ContourStart g_contour;                         // of the map that is opening; the menu opens a plain meadow
static const char* spawn_contour_map(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    TRect r;
    g_contour = {p.str("terrain"), p.str("mode"), (int)p.num("seed", 0), (int)p.num("levels", 5), p.on("grow"), p.on("triptych")};
    const char* err = contourRefusal(g_contour);
    if (!err) api_open_window_type(app, *find_window_type_by_name("contour_map"), opt_bounds(kv, r));
    g_contour = {};
    return err;
}

// Where a window goes when only some of x y w h are given: the rest are its own size, in the middle. Null for no wish at all.
static const TRect* boundsFor(const WindowTypeSpec& type, const KV& kv, TRect& r) {
    const Params p(kv);
    if (const TRect* box = p.bounds(r)) return box;
    if (type.width <= 0 || !(p.sized() || p.has("x") || p.has("y"))) return nullptr;
    const TPoint desk = TProgram::deskTop->size;
    const int wide = p.wide(type.width), high = p.high(type.height);
    const int x = p.num("x", std::max(0, (desk.x - wide) / 2)), y = p.num("y", std::max(0, (desk.y - high) / 2));
    r = TRect(x, y, x + wide, y + high);
    return &r;
}

// A picture that has a second way to look (TArtView::otherwise): word=1 asks for it.
static void openPicture(TWwdosApp& app, const KV& kv, const char* type, const char* word) {
    TRect r;
    const bool other = Params(kv).on(word);
    const WindowTypeSpec& spec = *find_window_type_by_name(type);
    TWindow* w = api_open_window_type(app, spec, boundsFor(spec, kv, r));
    if (w && other) artOtherwise(w);
}
static const char* spawn_blocks(TWwdosApp& app, const KV& kv) { openPicture(app, kv, "blocks", "calm"); return nullptr; }
static const char* spawn_torus(TWwdosApp& app, const KV& kv) { openPicture(app, kv, "torus", "whole"); return nullptr; }
static const char* spawn_cube(TWwdosApp& app, const KV& kv) { openPicture(app, kv, "cube", "whole"); return nullptr; }

static const char* spawn_generative_lab(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    TRect r;
    const std::string preset = p.str("preset");
    if (!TGenerativeLabView::isPreset(preset)) return TGenerativeLabView::kNoPreset;
    auto* w = dynamic_cast<TGenerativeLabWindow*>(api_open_window_type(app, *find_window_type_by_name("generative_lab"), opt_bounds(kv, r)));
    w->getView()->start(preset, p.num("seed", -1));
    return nullptr;
}

static const char* spawn_text_view(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (p.str("path").empty()) return "err missing path";
    TRect r; api_open_text_view_path(app, p.str("path"), p.bounds(r)); return nullptr;
}

// tests/room/test_menu_cleanup.py reads this one's lines.
static const char* spawn_text_editor(TWwdosApp& app, const KV& kv) {
    const auto it = kv.find("title");
    const std::string title = (it != kv.end()) ? it->second : "";
    TRect r; api_spawn_text_editor(app, opt_bounds(kv, r), title); return nullptr;
}

// kv: preset=<name>, play=1, audio=0|1, tempo=<bpm>
static const char* spawn_tr808(TWwdosApp& app, const KV& kv) {
    TRect r; api_spawn_tr808(app, opt_bounds(kv, r), kv); return nullptr;
}

static const char* spawn_figlet_text(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    if (p.str("text").empty()) return "err missing text param";
    TRect r;
    api_spawn_figlet_text(app, p.bounds(r), p.str("text"), p.str("font", "standard"), p.on("frameless"), p.on("shadowless"));
    return nullptr;
}

static const char* spawn_feed(TWwdosApp& app, const KV& kv) {
    TRect r; api_spawn_feed(app, opt_bounds(kv, r), Params(kv).str("by")); return nullptr;
}

static const char* spawn_synth(TWwdosApp&, const KV& kv) { sound::command("open_synth", kv); return nullptr; }
static const char* spawn_midi(TWwdosApp&, const KV& kv) { sound::command("open_midi", kv); return nullptr; }
// These two may refuse: a score or a track that cannot be read.
static const char* refusal(const std::string& answer) {
    static std::string err;
    err = answer;
    return err.rfind("err", 0) == 0 ? err.c_str() : nullptr;
}
// kv: score=<name> or text=<score>, start=1
static const char* spawn_event_score(TWwdosApp&, const KV& kv) { return refusal(sound::command("open_event_score", kv)); }
// kv: track=<name> or text=<song>, channels=, rows=, tempo=, play=1
static const char* spawn_tracker(TWwdosApp&, const KV& kv) { return refusal(sound::command("open_tracker", kv)); }

// ── Whose window it is ────────────────────────────────────────────────────────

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
    // Not matched here: the app falls back to this registry's first entry when no matcher hits.
    return false;
}

static bool match_frame_player(TWindow* w) { return holds<FrameFilePlayerView>(w) || holds<TTextFileView>(w); }
static bool match_ascii_image(TWindow* w) { return isAsciiImageWindow(w); }

// ── Registry table ────────────────────────────────────────────────────────────
// Add new window types here — nowhere else.

// A window that needs only its bounds gives its create function and default size (0 is nine
// tenths of the desk) and no spawn. A picture made with art_view.h needs no matcher either.

static const WindowTypeSpec k_specs[] = {
    // type, spawn, matches, create, width, height
    { "test_pattern", spawns<api_spawn_test>, match_test_pattern },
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
    { "browser", spawns<api_spawn_browser>, isA<TBrowserWindow> },
    { "verse", nullptr, nullptr, createGenerativeVerseWindow, 96, 30 },
    { "mycelium", nullptr, nullptr, createGenerativeMyceliumWindow, 96, 30 },
    { "orbit", nullptr, nullptr, createGenerativeOrbitWindow, 96, 30 },
    { "torus", spawn_torus, nullptr, createGenerativeTorusWindow, 90, 28 },
    { "cube", spawn_cube, nullptr, createGenerativeCubeWindow, 90, 28 },
    { "life", nullptr, holds<TGameOfLifeView>, createGameOfLifeWindow, 90, 28 },
    { "blocks", spawn_blocks, nullptr, createAnimatedBlocksWindow, 84, 24 },
    { "score", nullptr, holds<TAnimatedScoreView>, createAnimatedScoreWindow, 108, 34 },
    { "ascii", nullptr, nullptr, createAnimatedAsciiWindow, 96, 30 },
    { "animated_gradient", nullptr, nullptr, createAnimatedGradientWindow, 84, 24 },
    { "monster_cam", nullptr, nullptr, createGenerativeMonsterCamWindow, 96, 30 },
    { "monster_verse", nullptr, nullptr, createGenerativeMonsterVerseWindow, 96, 30 },
    { "contour_map", spawn_contour_map, holds<TContourMapView>, [](const TRect& r) { return createContourMapWindow(r, g_contour); }, 96, 30 },
    { "generative_lab", spawn_generative_lab, holds<TGenerativeLabView>, createGenerativeLabWindow, 96, 30 },
    { "monster_portal", nullptr, nullptr, createGenerativeMonsterPortalWindow, 96, 30 },
    { "hill", spawn_hill, nullptr, createHillWindow, 80, 48 },
    { "when", spawn_when, nullptr, createWhenWindow, 44, 26 },
    { "room", nullptr, dive::isRoom, dive::createRoom, 58, 26 },
    { "bus", nullptr, still::isBus, still::createBus, 46, 32 },
    { "paint", spawns<api_spawn_paint>, isA<TPaintWindow> },
    { "micropolis_ascii", nullptr, holds<TMicropolisAsciiView>, createMicropolisAsciiWindow, 110, 34 },
    { "terminal", spawns<api_spawn_terminal>, isA<TWibWobTerminalWindow> },
    { "room_chat", spawns<api_spawn_room_chat>, isA<TRoomChatWindow> },
    // Internal-only types — recognised but not spawnable via IPC
    { "wibwob", spawns<api_spawn_wibwob>, isA<TWibWobWindow> },
    { "scramble", nullptr, isA<TScrambleWindow> },
    { "quadra", nullptr, holds<TQuadraView>, createQuadraWindow, 42, 26 },
    { "snake", nullptr, holds<TSnakeView>, createSnakeWindow, 60, 30 },
    { "rogue", nullptr, holds<TRogueView>, createRogueWindow, 80, 38 },
    { "deep_signal", nullptr, holds<TDeepSignalView>, createDeepSignalWindow, 70, 34 },
    { "backrooms_tv", spawns<api_spawn_backrooms_tv>, holds<TBackroomsTvView> },
    { "app_launcher", nullptr, isA<TAppLauncherWindow>, createAppLauncherWindow, 63, 20 },
    { "gallery", nullptr, isA<TGalleryWindow>, createAsciiGalleryWindow, 0, 0 },
    { "figlet_text", spawn_figlet_text, isA<TFigletTextWindow> },
    { "tr808", spawn_tr808, isA<TTR808Window> },
    { "synth", spawn_synth, isA<TSynthWindow> },
    { "event_score", spawn_event_score, isA<TScoreWindow> },
    { "tracker", spawn_tracker, isA<TTrackerWindow> },
    { "midi", spawn_midi, isA<TMidiWindow> },
    { "ascii_image", spawn_ascii_image, match_ascii_image },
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
    api_open_window_type(app, *this, boundsFor(*this, kv, r));
    return nullptr;
}

// ── Lookup implementations ────────────────────────────────────────────────────

const std::vector<WindowTypeSpec>& all_window_type_specs() {
    static const std::vector<WindowTypeSpec> specs = [] {
        std::vector<WindowTypeSpec> all(k_specs, k_specs + sizeof(k_specs) / sizeof(k_specs[0]));
        ww::featuresAppendWindowTypes(all);   // desk_feature.h
        return all;
    }();
    return specs;
}

const WindowTypeSpec* find_window_type_by_name(const std::string& name) {
    for (const auto& spec : all_window_type_specs())
        if (name == spec.type) return &spec;
    return nullptr;
}

std::string get_window_types_json() {
    std::string json = "{\"window_types\":[";
    const char* comma = "";
    for (const auto& spec : all_window_type_specs()) {
        json += std::string(comma) + "{\"type\":\"" + spec.type + "\",\"spawnable\":" + (spec.spawnable() ? "true" : "false") + "}";
        comma = ",";
    }
    return json + "]}";
}
