// The commands a person, a resident or an agent runs by name. One table: a command is declared once, with its
// description, what it needs and what runs it. To add one from outside, see desk_feature.h.
#include "wild.h"
#include "sun.h"
#include "carry.h"
#include "dive.h"
#include "still.h"
#include "when_window.h"
#include "command_registry.h"

#include "app_api.h"
#include "desk_windows.h"
#include "backrooms_tv_view.h"
#include "command_params.h"
#include "command_scope.h"
#include "core/base64_util.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "desk_status.h"
#include "page_window.h"
#include "figlet_utils.h"
#include "llm/base/command_pipe.h"
#include "resident_hands.h"
#include "resident_input.h"
#include "resident_life.h"
#include "resident_listen.h"
#include "resident_room.h"
#include "resident_senses.h"
#include "resident_teach.h"
#include "rex_sense.h"
#include "screen_text.h"
#include "window_type_registry.h"

#include <sys/stat.h>

#include <algorithm>
#include <sstream>

#define Uses_TRect
#define Uses_TEvent
#define Uses_TProgram
#include <tvision/tv.h>

using KV = std::map<std::string, std::string>;

// The machine's sound (app/sound/sound_host.cpp). Weak, so tests that link the
// registry without the sound files still link; there it is null.
std::string sound_registry_command(const std::string& name, const KV& kv, bool* handled) __attribute__((weak));
// Terminal transport (app/terminal_transport.cpp): weak for the same reason.
std::string terminal_registry_command(const std::string& name, const KV& kv, bool* handled) __attribute__((weak));

namespace {

struct Call : Params {
    TWwdosApp& app;
    const std::string& name;
    Call(TWwdosApp& app, const std::string& name, const KV& kv) : Params(kv), app(app), name(name) {}
};

struct Command {
    const char* name;
    const char* needs;   // Params::missing, checked before it runs
    std::string (*run)(Call& c);
    bool requires_path;
    const char* description;
};

// ── What runs a command, when it is one call ─────────────────────────────────

template <void (*F)(TWwdosApp&)>
std::string does(Call& c) { F(c.app); return "ok"; }

template <std::string (*F)(TWwdosApp&)>
std::string says(Call& c) { return F(c.app); }

template <void (*F)(TWwdosApp&, const TRect*)>
std::string opens(Call& c) { TRect box; F(c.app, c.bounds(box)); return "ok"; }

template <std::string (*F)(TWwdosApp&, const std::string& id)>
std::string withId(Call& c) { return F(c.app, c.str("id")); }

template <std::string (*F)(const KV&)>
std::string reads(Call& c) { return F(c.kv); }

template <std::string (*F)(const std::string& name, const KV&)>
std::string named(Call& c) { return F(c.name, c.kv); }

template <std::string (*F)(TWwdosApp&, const std::string&, int, int, int, int, bool)>
std::string paintShape(Call& c) {
    return F(c.app, c.str("id"), c.num("x0"), c.num("y0"), c.num("x1"), c.num("y1"), c.str("erase") == "1");
}

// Answered before the table by the weak hooks above; unknown in a build without them.
const auto kSound = static_cast<std::string (*)(Call&)>(nullptr);
const auto kTerminal = kSound;

// ── The rest ─────────────────────────────────────────────────────────────────

std::string openWorkspace(Call& c) {
    const std::string why = api_open_workspace_path(c.app, c.str("path"));
    return why.empty() ? "ok" : "err " + why;
}

std::string patternMode(Call& c) {
    const std::string mode = c.str("mode", "continuous");
    if (mode != "continuous" && mode != "tiled") return "err mode is continuous or tiled";
    api_set_pattern_mode(c.app, mode);
    return "ok";
}

// open_<type> for every window that needs only its bounds (window_type_registry.cpp), named in the table or not.
std::string openTypeNamed(TWwdosApp& app, const std::string& type, const std::map<std::string, std::string>& kv) {
    const WindowTypeSpec* spec = find_window_type_by_name(type);
    if (!spec || !spec->spawnable()) return "err unknown command";
    const char* err = spec->open(app, kv);
    return err ? err : "ok";
}
std::string openType(Call& c) { return openTypeNamed(c.app, c.name.substr(5), c.kv); }
std::string openApps(Call& c) { return openTypeNamed(c.app, "app_launcher", c.kv); }

std::string openHill(Call& c) {
    const char* err = find_window_type_by_name("hill")->open(c.app, c.kv);
    return err ? err : "ok";
}

std::string openFeed(Call& c) {
    TRect box;
    api_spawn_feed(c.app, c.bounds(box), c.str("by"));
    return "ok";
}

std::string openTr808(Call& c) {
    TRect box;
    api_spawn_tr808(c.app, c.bounds(box), c.kv);
    return "ok";
}

std::string openGradient(Call& c) {
    TRect box;
    api_spawn_gradient(c.app, c.str("kind", c.str("gradient").c_str()), c.bounds(box));
    return "ok";
}

std::string openBackroomsTv(Call& c) {
    TRect box;
    if (!c.has("theme")) {   // the dialog the menu shows
        api_spawn_backrooms_tv(c.app, c.bounds(box));
        return "ok";
    }
    BackroomsChannel ch;
    ch.theme = c.str("theme");
    ch.turns = std::max(1, c.num("turns", ch.turns));
    if (c.has("primers")) ch.primers = c.str("primers");
    if (c.has("model")) ch.model = c.str("model");
    api_spawn_backrooms_tv(c.app, c.bounds(box), &ch);
    return "ok";
}

std::string openFigletText(Call& c) {
    KV kv = c.kv;
    kv.emplace("text", "Hello");
    if (c.str("shadow") == "false") kv["shadowless"] = "1";
    return openTypeNamed(c.app, "figlet_text", kv);
}

std::string openPrimer(Call& c) {
    std::string path = c.str("path");
    if (path.find('/') == std::string::npos && path.find('\\') == std::string::npos)
        path = findPrimerDir() + "/" + path;
    struct stat st;
    if (stat(path.c_str(), &st) != 0)
        return "err file not found: " + path;
    TRect box;
    api_open_animation_path(c.app, path, c.bounds(box), c.on("frameless"), c.on("shadowless"), c.str("title", fileNameOf(path).c_str()));
    std::string id = api_take_last_registered_window_id(c.app);
    std::string colour = c.str("colour"), ink = c.str("ink");
    if (!id.empty() && !(colour.empty() && ink.empty())) {
        std::string r = api_window_colour(c.app, id, colour, ink);
        if (r.rfind("err", 0) == 0) return r;
    }
    return id.empty() ? "ok" : "{\"ok\":true,\"id\":\"" + id + "\"}";
}

std::string openTerminal(Call& c) {
    TRect box;
    const TRect* bounds = c.bounds(box);
    std::string exec = c.str("exec"), title = c.str("title");
    if (!bounds && exec.empty() && title.empty()) {
        api_spawn_terminal(c.app, nullptr);
        return "ok";
    }
    return api_spawn_terminal_exec(c.app, bounds, exec, title, c.on("hold"));
}

// A live Rex terminal as a desk window: a terminal running tools/rex/rex_mirror.py (docs/rex.md).
std::string openRex(Call& c) {
    std::string block = c.str("block"), session = c.str("session"), title = c.str("title");
    if (block.empty()) return "err open_rex needs block=<id or label> (rex block ls)";
    std::string exec = "python3 tools/rex/rex_mirror.py " + shell_quote(block);
    if (!session.empty()) exec += " -s " + shell_quote(session);
    if (c.str("fit") == "1") exec += " --fit";
    int x = c.num("x", 2), y = c.num("y", 1);
    TRect bounds(x, y, x + c.num("w", 82), y + c.num("h", 26));
    if (title.empty()) title = "Rex: " + block + (session.empty() ? std::string() : " in " + session);
    return api_spawn_terminal_exec(c.app, &bounds, exec, title, true);
}

std::string openPaintFile(Call& c) {
    TRect box;
    return api_spawn_paint_with_file(c.app, c.str("path"), c.bounds(box));
}

std::string paintGrid(Call& c) {
    auto unb64 = [](const std::string& v) {
        return ww::base64Decode(v.rfind("base64:", 0) == 0 ? v.substr(7) : v);
    };
    return api_paint_grid(c.app, c.str("id"), c.num("x"), c.num("y"), c.num("w"), c.num("h"),
                          unb64(c.str("chars")), unb64(c.str("attrs")));
}

std::string stampFiglet(Call& c) {
    return api_paint_stamp_figlet(c.app, c.str("id"), c.str("text"), c.str("font", "standard"),
                                  c.num("x"), c.num("y"), c.num("fg", 15), c.num("bg"));
}

std::string previewFiglet(Call& c) {
    std::string text = c.str("text"), font = c.str("font", "standard");
    std::string rendered = api_preview_figlet(text, font, c.num("width", 80));
    if (c.str("info") != "true") return rendered;
    // The size it takes, and the window that would hold it.
    int lines = 0, widest = 0;
    std::istringstream in(rendered);
    for (std::string line; std::getline(in, line); ++lines) widest = std::max(widest, (int)line.size());
    int fontHeight = figlet::fontHeight(font);
    int rows = fontHeight > 0 && lines > 0 ? lines / fontHeight : 1;
    std::ostringstream os;
    os << "{\"text\":\"" << text << "\",\"font\":\"" << font << "\",\"font_height\":" << fontHeight
       << ",\"total_lines\":" << lines << ",\"max_width\":" << widest << ",\"rows\":" << rows
       << ",\"wrapped\":" << (rows > 1 ? "true" : "false") << ",\"window_width\":" << widest + 6
       << ",\"window_height\":" << (fontHeight > 0 ? fontHeight : lines) + 3 << "}";
    return os.str();
}

std::string injectCommand(Call& c) {
    int id = c.num("cmd_id");
    TEvent ev = {};
    ev.what = evCommand;
    ev.message.command = (ushort)id;
    TProgram::application->putEvent(ev);
    return "ok injected " + std::to_string(id);
}

// ── The table ────────────────────────────────────────────────────────────────
// Name, what it needs, what runs it, whether get_capabilities says it takes parameters, and its description. The
// order and the words are what get_capabilities answers: residents and tools read them.

const Command kCommands[] = {
    {"cascade", "", does<api_cascade>, false, "Cascade all windows on desktop"},
    {"tile", "", does<api_tile>, false, "Tile all windows on desktop"},
    {"close_all", "", does<api_close_all>, false, "Close all windows"},
    {"save_workspace", "", [](Call& c) { return api_save_workspace(c.app, c.str("path")); }, false, "Save current workspace in workspaces/, or in the file path=; answers with the file"},
    {"open_workspace", "path!", openWorkspace, true, "Open workspace from a path"},
    {"screenshot", "", [](Call& c) { return api_screenshot(c.app, c.str("path")); }, false, "The screen as text in logs/screenshots/, plain (.txt) and with its colours (.ans), or one file path= (with colours when it ends in .ans); answers with the files. desk_frame file= writes its cells where you say"},
    {"pattern_mode", "", patternMode, false, "Set pattern mode: continuous or tiled"},
    {"set_theme_mode", "mode!", [](Call& c) { return api_set_theme_mode(c.app, c.str("mode")); }, true,
        "Set theme mode: light or dark"},
    {"set_theme_variant", "variant!", [](Call& c) { return api_set_theme_variant_sweep(c.app, c.str("variant"), c.num("sweep_ms")); }, true,
        "Set theme variant: monochrome, dark_pastel, ega or dream (optional sweep_ms: the new colours roll down the screen over that time)"},
    {"reset_theme", "", says<api_reset_theme>, false, "Reset theme to default (monochrome + light)"},
    {"open_scramble", "", does<api_toggle_scramble>, false, "Toggle Scramble cat overlay"},
    {"scramble_expand", "", does<api_expand_scramble>, false, "Toggle Scramble between smol and tall mode"},
    {"scramble_say", "text!", [](Call& c) { return api_scramble_say(c.app, c.str("text")); }, true,
        "Send a message to Scramble chat (requires text param)"},
    {"scramble_pet", "", says<api_scramble_pet>, false, "Pet the cat. She allows it."},
    {"open_room_chat", "", opens<api_spawn_room_chat>, false, "Open Room Chat window (multi-user PartyKit room)"},
    {"room_chat_receive", "text!", [](Call& c) { return api_room_chat_receive(c.app, c.str("sender", "remote"), c.str("text"), c.str("ts")); }, true,
        "Deliver incoming chat message to RoomChatView {sender, text, ts?}"},
    {"room_presence", "", [](Call& c) { return api_room_presence(c.app, c.str("participants", "[]")); }, true,
        "Update participant list in RoomChatView {participants: JSON array}"},
    {"new_paint_canvas", "", opens<api_spawn_paint>, false, "Open a new paint canvas window"},
    // ── Generative art windows ───────────────────────────────────────
    {"open_verse", "", openType, false, "Open Verse Field generative poetry window"},
    {"open_mycelium", "", openType, false, "Open Mycelium organic growth simulation"},
    {"open_orbit", "", openType, false, "Open Orbit hypnotic geometry window"},
    {"open_torus", "", openType, false, "Open Torus, a spinning ring: x y w h, whole=1 fits all of it in the window, in its true shape"},
    {"open_cube", "", openType, false, "Open Cube, turning, drawn in lines: x y w h, whole=1 fits all of it in the window, in its true shape"},
    {"open_life", "", openType, false, "Open Conway's Game of Life simulation"},
    {"open_blocks", "", openType, false, "Open Blocks, bars of colour sliding against each other: x y w h, calm=1 four colours of one brightness, for a film"},
    {"open_score", "", openType, false, "Open Score musical notation display"},
    {"open_ascii", "", openType, false, "Open ASCII art display window"},
    {"open_animated_gradient", "", openType, false, "Open animated colour gradient"},
    {"open_gradient", "", openGradient, false, "Open a gradient: kind=horizontal|vertical|radial|diagonal, x y w h"},
    {"open_monster_cam", "", openType, false, "Open Monster Camera window"},
    {"open_backrooms_tv", "", openBackroomsTv, false, "Open Backrooms TV — live streaming ASCII art generator (optional params: theme, turns, primers, model; omit theme to show config dialog)"},
    {"open_monster_verse", "", openType, false, "Open Monster Verse eldritch poetry"},
    {"open_contour_map", "", openType, false, "Contour Studio, a map of made-up land: terrain=archipelago|saddle pass|ridge valley|caldera|lone peak|meadow|twin peaks, seed= levels=2..12, mode=chaos|order|order-spread|hybrid, grow=1 draws it hill by hill, triptych=1"},
    {"open_generative_lab", "", openType, false, "Generative Lab, rules that grow a picture: preset=game-of-life|corners-bleed|eno-bloom|coral-reef|mycelium|crystal|tidal|erosion|aurora|spiral-life|random, seed="},
    {"open_hill", "", openHill, false, "Open the Hill: a sentence Wib&Wob climb by taking words out of it (path=FILE climbs your own text, [brackets] marking what can go)"},
    {"open_monster_portal", "", openType, false, "Open Monster Portal dimensional rift"},
    {"open_when", "", openType, false, "Open a window onto one place at another time (docs/when.md): age= one of when_state's ages; moving the window looks along the place; place_x= place_y= looks that many cells further along, and down"},
    {"when_state", "", named<when::command>, false, "The windows onto the place, the words left there and who is waiting, and the names of the ages"},
    {"when_turn", "", named<when::command>, false, "Turn a window (id=, or the one in front) to another age=, or by=N ages"},
    {"when_leave", "", named<when::command>, false, "Leave a word= of up to 10 letters at an age= (x= along the place): every later age has always known it"},
    {"when_put", "", named<when::command>, false, "Put who=wib|wob at an age= and x=, with says= and walking=1; gone=1 takes them away"},
    {"when_clear", "", named<when::command>, false, "Nobody is waiting and no word was ever left"},
    {"open_browser", "", opens<api_spawn_browser>, false, "Open the in-terminal web browser"},
    {"open_figlet_text", "", openFigletText, false, "Open a window of big letters: text= (Hello), font= (standard; letters and letters-big are built in and need no figlet), x= y=, w= h= (the words wrap to it; its own size without), frameless=1, shadowless=1. window_colour sets its paper and ink"},
    {"open_text_editor", "", openType, false, "Open a text editor window (optional title, x, y, w, h). Text to be looked at, given in the command: open_page"},
    {"open_wibwob", "", opens<api_spawn_wibwob>, false, "Open the Wib&Wob chat window"},
    // ── Games ────────────────────────────────────────────────────────
    {"open_micropolis_ascii", "", openType, false, "Open Micropolis ASCII MVP window"},
    {"open_quadra", "", openType, false, "Open Quadra falling blocks game"},
    {"open_snake", "", openType, false, "Open Snake game"},
    // ── Music ────────────────────────────────────────────────────────
    {"open_feed", "", openFeed, false, "Open the Feed: the act log live, one line per act with a tag for who acted (PER WIB WOB SCR VIS GST API SYS); by=person|wib|wob|scramble|visitor|system filters; x y w h"},
    {"open_tr808", "", openTr808, false, "Open the TR-808 drum machine (optional preset, play=1, audio=0|1, tempo, x, y, w, h)"},
    {"tr808", "", [](Call& c) { return api_tr808_action(c.app, c.kv); }, false,
        "One drum with no window: action=hit instrument=bd|sd|rs|cp|ma|cb|ch|oh... level=0..100. Or drive the TR-808, every knob of it (action=play|stop|toggle|tempo bpm|select instrument|toggle_step step instrument?|set_step instrument step active|set_param instrument param value|load_preset preset keep_tempo?|presets (what there is, with style and tempo)|mode value=write or play|rhythm value=1-12|fill which every|tap|view value=panel or grid|record on (write MIDI notes)|midi_map|clear all?|instrument?|set_pattern bank number variation|swing value|scale value|accent value|master value|last_step value|mute instrument|solo instrument|audio on|random density|copy|paste|cursor step|text text|state; optional id). Steps are 0-15. Publishes tr808_step events on steps with hits"},
    {"open_synth", "", kSound, false, "Open the synth: a PC speaker square voice and an FM voice (optional voice=pcspk|fm, patch, octave, gate, audio=0|1, x, y, w, h)"},
    {"synth", "", kSound, false, "Play the synth (action=note note=C-4 vel dur (or ms: how long it is held) delay_ms|notes notes='C-4 E-4 . G-4' step=ms dur|sing words='ma ri a' notes='C-4 E-4 G-4' who=wib|wob step dur vel|voice value|patch value|octave value|gate value|audio on|render notes ...|state; optional id, voice, patch). With no synth on the desk it plays unseen; window=1, or action=open, opens one to look at. window=0 or unseen=1 plays past one that is open. sing: dur is how long a word is held"},
    {"hear", "", kSound, false, "The ears: what the synth and the TR-808 sound now and sounded in the last seconds= (default 4): loud (all levels added up, a mean over that time), voices, notes, steps, levels, who, a meter and tracker rows; of=all|synth|tr808|voice|rain, row_ms=, window=, but= a window or a name to leave out. last=1: only the newest sound, as {word, note, who, ago_ms ...}, also who=. Changes nothing"},
    {"sound", "", kSound, false, "The sound stream: action=state (output coreaudio|null|step|off, rate, lead_ms, the clock, notes, hits, late, FM channels busy) or action=capture ms= (the last ms of the mix: level and onset times on the clock) or action=save path=x.wav ms= (what the desk sounded like, as a file: all of it on a stepped desk, the last ten seconds on another; ms= only the end). muffle=0..1 ms=: the whole mix as through a wall, gliding there over ms; 0 is off"},
    {"open_tracker", "", kSound, false, "Open the tracker (rows down, channels across): track=<n> reads tracks/<n>.trk, text= a song, or a new one with channels='fm:bass fm:lead speaker drums', rows=, tempo=; play=1; optional x, y, w, h"},
    {"tracker", "", kSound, false, "Write and play the tracker (pat= the pattern, chs= rows= how much copy takes, bpm=; action=set row ch cell='C-4 01 A37'|write ch row notes='C-2 . E-2 ===' step instr fx|clear row ch|all=1|play row|stop|loop on|tempo value|rows value|cursor row ch field octave|text|load track=|text=|save track=|state; optional id). Effects: Axy arpeggio, Vxx velocity, Gxx gate in sixteenths of a row"},
    {"open_midi", "", kSound, false, "Open the MIDI window: what arrives and what leaves (optional x, y, w, h)"},
    {"midi", "", kSound, false, "MIDI (action=state|log n=|connect outs=0|1 (in a browser: asks the person, who must allow it)|in data='90 3C 64' (as if it arrived: plays the synth; count= times, every_ms=)|out data=|clock on=0|1). The TR-808 and the tracker send clock and notes out; input plays the synth with real key releases"},
    {"jam", "", kSound, false, "Residents jam: action=start as=wib|wob|scramble mode=answer|echo|invert wait_ms= model=auto|off: the resident answers the person's last synth phrase when they stop for wait_ms (by rule, or a confined model call chooses the notes when one is present); stop; state lists the answers"},
    {"voice", "", kSound, false, "The residents' voices: action=state (which macOS voice sings for wib and wob, and whether it is a stand-in) or action=render who= word= note= dur= (renders without sounding: samples, the pitch it speaks at and is sung at). Sing with synth action=sing or a tracker voice channel"},
    {"open_event_score", "", kSound, false, "Open an event score: score=<n> reads scores/<n>.score, or text= (the score itself), neither: scores/call-and-answer.score; start=1 starts it; optional x, y, w, h"},
    {"event_score", "", kSound, false, "Run the event score (action=start|stop|state; optional id): state gives the section, bar, beat, the instruction now and next, what was heard in each section, and the phrase to answer"},
    {"open_rogue", "", openType, false, "Open WibWob Rogue dungeon crawler"},
    {"open_deep_signal", "", openType, false, "Open Deep Signal space scanner game"},
    {"open_apps", "", openApps, false, "Open the Applications folder browser"},
    {"open_gallery", "", openType, false, "Open the ASCII Art Gallery browser with tabbed primer explorer"},
    {"gallery_list", "", [](Call& c) { return api_gallery_list(c.app, c.str("tab")); }, false,
        "List available primer filenames (optional tab param: 1/#-C, 2/D-L, 3/M, 4/N-S, 5/T-Z, 6/Find with search param)"},
    {"open_primer", "path!", openPrimer, true, "Open a primer file by name in a viewer window (requires path param, e.g. 'wibwob-faces.txt'; optional x, y, w, h, title, frameless, shadowless, colour, ink); its title is the file's name, title= is another, empty is none. Text that is not in a file: open_page"},
    {"open_ascii_image", "path!", [](Call& c) { const char* err = find_window_type_by_name("ascii_image")->open(c.app, c.kv); return std::string(err ? err : "ok"); }, true,
        "Open a picture (PNG or JPEG) drawn in cells (requires path param; optional x, y, w, h, title)"},
    {"window_colour", "id!", [](Call& c) {
        const std::string mix = c.str("with") + c.str("shade");
        if (!mix.empty()) {
            TWindow* w = ww::deskFind(c.app, c.str("id"));
            const std::string said = w ? api_page_paper(w, c.str("with"), c.str("shade")) : "err window not found";
            if (said != "ok") return said;
        }
        return api_window_colour(c.app, c.str("id"), c.str("colour", c.str("bg").c_str()), c.str("ink", c.str("fg").c_str())); }, true,
        "Colour a window: id, colour (blue|cyan|grey|black|magenta|red|green|brown, or a bright one: pink|yellow|white|dark grey|light blue|light green|light cyan|light red, or default), ink (0-15). A window that draws its own picture takes it on its frame. A page (open_page) can mix two colours: with=COLOUR shade=light|medium|dark|off"},
    {"open_terminal", "", openTerminal, false, "Open a terminal emulator window (optional x, y, w, h, title; exec=<command> runs it instead of a shell, no prompt or echo; hold=1 keeps the last screen after it exits)"},
    {"terminal_write", "text!", [](Call& c) { return api_terminal_write(c.app, c.str("text"), c.str("window_id")); }, true,
        "Send text input to the terminal emulator (requires text param; optional window_id)"},
    {"terminal_read", "", [](Call& c) { return api_terminal_read(c.app, c.str("window_id")); }, false,
        "Read the visible text content of a terminal window (optional window_id param)"},
    {"terminal_pause", "", kTerminal, false, "Pause what runs in a terminal window: its program and everything it started stop (id=, default the focused terminal, else the only one)"},
    {"terminal_resume", "", kTerminal, false, "Resume a paused terminal window's program from where it stopped (id=, default as terminal_pause)"},
    {"terminal_toggle", "", kTerminal, false, "Pause a running terminal window's program, or resume a paused one (id=, default as terminal_pause)"},
    {"terminal_state", "", kTerminal, false, "A terminal window's program: state running|paused|exited, its name, seconds paused, and keyboard grab|focus|none (grab: the window holds the keyboard) (id=)"},
    {"terminal_status", "", kTerminal, false, "What the programs in a terminal window report about themselves with OSC 7501 (working, blocked on a question, done, error, with a message): the headline and every record (id=)"},
    {"desk_status", "", reads<deskstatus::command>, false, "The desk's own OSC 7501 status as the terminal it runs in sees it (Rex shows it on the tab); state=working|blocked|done|error|idle|clear with id=, msg=, kind=, title=, progress= reports a job (a show, a print)"},
    {"rex_event", "", reads<rexsense::event>, false, "An event from the person's Rex workspace, sent by tools/rex/wibwob_relay.lua: kind=status|exit|bell|block|window|session with block=, session=, label=, state=, status_kind=, app=, msg=, exit=, what=. It goes to the Feed; a blocked or failed program wakes the residents and Scramble remarks on it"},
    {"open_rex", "", openRex, false, "Open a live Rex terminal (a block) as a desk window you can type into: block=<id or label>, optional session=, fit=1 (size the block to the window), x, y, w, h, title. Its program status shows on the frame"},
    {"rex_world", "", reads<rexsense::world>, false, "What the residents know of the person's Rex workspace: every block's last status and exit, newest first"},
    {"terminal_record", "", kTerminal, false, "Record a terminal window's output as an asciinema v2 cast: action=start file=<path.cast>, action=stop, action=state (id=)"},
    {"desk_record", "", [](Call& c) { return ww::deskRecord(c.str("action", "state"), c.str("file"), c.num("fps", 12)); }, false,
        "Film the whole screen as an asciinema v2 cast: action=start file=<path.cast> [fps=12], action=stop, action=state. open_cast plays it back; tools/cast_to_video.py makes an mp4"},
    {"open_cast", "", kTerminal, false, "Open a cast player window for an asciinema v2 file (file=, optional x, y, speed=, loop=1, paused=1); no child process runs"},
    {"cast_control", "", kTerminal, false, "Drive a cast player window: action=play|pause|toggle, seek=<seconds>, speed=<0.25-8>, loop=0|1 (id=, default the focused player)"},
    {"cast_state", "", kTerminal, false, "A cast player window's file, size, duration, position, playing, speed and loop (id=)"},
    {"terminal_release", "", kTerminal, false, "Give the keyboard back from a terminal window that holds it (Window > Grab Keyboard); the person's chord is Alt-End (id=)"},
    {"chat_receive", "text!", [](Call& c) { return api_chat_receive(c.app, c.str("sender", "remote"), c.str("text")); }, true,
        "Display a remote chat message in Scramble (sender + text params)"},
    {"wibwob_ask", "text!", [](Call& c) { return api_wibwob_ask(c.app, c.str("text")); }, true,
        "Send a user message to the Wib&Wob chat window, triggering an AI response (text param)"},
    {"get_chat_history", "", says<api_get_chat_history>, false, "Return Wib&Wob chat history as JSON array of {role, content} messages"},
    {"paint_cell", "id/x/y", [](Call& c) { return api_paint_cell(c.app, c.str("id"), c.num("x"), c.num("y"), c.num("fg", 15), c.num("bg")); }, true,
        "Set a single cell on a paint canvas (id, x, y, fg, bg params)"},
    {"paint_text", "id/x/y/text", [](Call& c) { return api_paint_text(c.app, c.str("id"), c.num("x"), c.num("y"), c.str("text"), c.num("fg", 15), c.num("bg")); }, true,
        "Write text on a paint canvas (id, x, y, text, fg, bg params)"},
    {"paint_grid", "id/x/y/w/h/chars/attrs", paintGrid, true, "Write a w x h block of text cells on a paint canvas in one redraw (id, x, y, w, h, chars, attrs; chars and attrs are base64 of w*h bytes, row by row, attr = fg | bg<<4)"},
    {"paint_line", "id/x0/y0/x1/y1", paintShape<api_paint_line>, true,
        "Draw a line on a paint canvas (id, x0, y0, x1, y1, erase params)"},
    {"window_text", "id", withId<api_window_text>, false, "Text held by a window (text editor windows): id param; returns its lines"},
    {"resident_key", "", reads<resident::cmdKey>, true, "Resident input: keys (keys='Ctrl+S Enter F2' and/or text=...) to window id= without moving the person's focus; no id: the focused window, as the person's keys go. Queued, in order; result names the seq range. wait=1 (all resident_ input): the answer comes when it was delivered or refused, and says which"},
    {"resident_mouse", "", reads<resident::cmdMouse>, true, "Resident input: action=click|double|down|up|move|drag|scroll at desktop cells x,y (drag: x2,y2; scroll: dir, count; button, mods, steps); id= delivers to that window without raising or focusing it"},
    {"resident_status", "", reads<resident::cmdStatus>, false, "Resident input queue, delivery log since=seq (limit=), the person's state and the windows the resident owns"},
    {"resident_manners", "", reads<resident::cmdManners>, true, "Resident manners: share_ms (how long a window stays the person's after their last input), wait_on_button, clear=1 drops the queue"},
    {"resident_front", "", reads<resident::cmdFront>, false, "What is in front: the modal dialog or open menu, its controls with labels and kinds, and how to accept or cancel; the focused window; other dialogs"},
    {"resident_press", "", reads<resident::cmdPress>, true, "Press a dialog control by its label (label=, item= for a list or cluster entry, value= for an input line; id= or the dialog in front)"},
    {"resident_menu", "", reads<resident::cmdMenu>, true, "List the menu bar as names, or choose=File>Open a menu item by name (id= sends the command to that window first)"},
    {"pan", "", [](Call& c) { return ww::panTo(c.kv, api_pan_x() + c.num("dx"), api_pan_y() + c.num("dy")); }, true,
        "Pan the camera by dx=, dy= cells (world is unbounded; windows move by -dx,-dy on screen), at once, or travelling in ms= with ease= as glide has them; returns pan_state"},
    {"pan_to", "", [](Call& c) { return ww::panTo(c.kv, c.num("x"), c.num("y")); }, true,
        "Set the camera's world offset to x=, y= (0,0 is home), at once, or travelling in ms= with ease= as glide has them; returns pan_state"},
    {"pan_home", "", [](Call& c) { return ww::panTo(c.kv, 0, 0); }, true,
        "Return the camera to world offset 0,0 (ms= ease=); returns pan_state"},
    {"sprite", "", named<api_sprite_command>, true, "Put or change a desk sprite (docs/desk-sprites.md): name=, text= rows (primer form: optional FPS=n line, frames split by a ---- line), win= window id (x,y are then cells inside its frame) or none (world cells), on= another sprite, or a pointer by its name, that it sits on and goes with (x,y are cells of that one), x= y=, to_x= to_y= ms= arc= to move, fg= (0,14: 14 where 0 cannot be read; auto: black or white) bg=, air= where it is seen: 0 inside windows only (inside its own with win=), 1 on the bare desk too, 2 over frames and all, -1 on the bare desk only (without air=: 1 with no window, 0 with one), loop=, show=, front=1, clip=1 (cut at the frame of its window), solid=1 (spaces are drawn too), tall= wide= (stretched to that many cells: letters and blocks keep their shape, other marks are repeated, so a line drawing is not for this), font= (text in big letters: letters, letters-big or a figlet font); gone=1 takes it away (sprite_clear); returns sprite_state"},
    {"sprite_clear", "", named<api_sprite_command>, false, "Remove the desk sprite name=, or every sprite"},
    {"sprite_state", "", named<api_sprite_command>, false, "Every desk sprite: name, win, x, y, w, h, frames, moving, air"},
    {"sun", "", named<sun::command>, false, "The sun (docs/sun.md): every window casts a shadow that swings and stretches with the hour. on=1|0, hour=0..24, rate=hours a second, walk=1 (the snowman goes home by himself), home_x= home_y=, label=0 hides the time, words=0 what is said in the shade; returns sun_state"},
    {"sun_state", "", named<sun::command>, false, "The hour, how far shadows reach, the snowman's water, the flowers, and who is where and how much of them is in the shade"},
    {"sun_put", "", named<sun::command>, false, "Put who=snowman|wib|wob|cat on the floor at x= y=, says=; gone=1 takes them away; water=0..100 (with drip=1 what he loses comes up as flowers); walking=1; asleep=1 for the cat"},
    {"sun_clear", "", named<sun::command>, false, "Nobody on the floor and no flowers"},
    {"carry", "", named<carry::command>, false, "Moving house (docs/carry.md): Wib and Wob carry every window on a plank between them. on=1|0 (0 puts every window back where it was), wib= wob= how far each lifts their end (0..14), level=1 holds it flat over the hills, pace=cells a second, at=how far along, auto=0 waits for carry_step, down=1 puts the plank down, asleep=0|1 the cat, bright=1 fills their heads with their own colours; returns carry_state"},
    {"carry_state", "", named<carry::command>, false, "How far they are, the slope, whether they can see each other, and where each window is: carried, falling, behind or ahead"},
    {"carry_step", "", named<carry::command>, false, "Move everything on by n= steps of a 25th of a second"},
    {"carry_push", "", named<carry::command>, false, "Push a window on the plank: id=, vx= vy= cells a second; drop=1 lets it fall off the front"},
    {"carry_say", "", named<carry::command>, false, "who=wib|wob|cat says=, or mouth= one character for wib or wob"},
    {"dive", "", named<dive::command>, false, "Breathe in (docs/dive.md): the sea, and a window of air going down in it that gets smaller by Boyle's law. on=1|0, to= metres to go to, rate= metres a second, stay=1 stops about here, at= be there now, air=how many roomfuls, eye=0..1 the enormous one's eye, inside=1 it is in the room, breath=1 it breathes out, asleep=0|1 the cat, big=1 large letters (one of them speaks at a time), light=0..15 the paper of the room, auto=0 waits for dive_step; returns dive_state"},
    {"dive_state", "", named<dive::command>, false, "How deep, how much air, the room's place and size, and the words of each that still fit"},
    {"dive_step", "", named<dive::command>, false, "Move everything on by n= steps of a 25th of a second"},
    {"still", "", named<still::command>, false, "Stand still very fast (docs/still.md): the floor is a picture that only changes where a window has covered it. on=1|0, picture= start at this one, auto=0 keeps the bus away, folk=0 leaves the two and the cat out, words=0 what they say"},
    {"still_state", "", named<still::command>, false, "Which picture they are in, what they say, and how much of the desk is the next one already"},
    {"still_pass", "", named<still::command>, false, "Send the number 9 bus past: w= columns, way=1 to the right or -1, rate= columns a second"},
    {"still_blink", "", named<still::command>, false, "Shut the eyes of whoever is looking, for a moment: everything is covered at once"},
    {"dive_say", "", named<dive::command>, false, "who=wib|wob|cat|sea says= ; keep= for wib and wob, the words that go last, the very last first; mouth= one character, alone it changes nothing else"},
    {"wild", "", named<wild::command>, false, "The wild (docs/wild.md): a desktop left alone goes back to nature. on=1|0; speed=N (it grows N times faster), skip=DAYS, date=YYYY-MM-DD (the season), sky=clear|rain|snow|wind|auto, still=SECONDS of nobody before words come loose, seed=N; returns wild_state"},
    {"wild_state", "", named<wild::command>, false, "What is growing: days alone, date, sky, every plant with its word, kind, source window, place and share grown, and the creatures"},
    {"wild_cross", "", named<wild::command>, false, "Two words that are out make a third, the front of one and the back of the other: word= with= [now=1 with no flight]"},
    {"wild_loose", "", named<wild::command>, false, "Let one word go from a window's text (word=, id= window, row= col= in it, now=1 with no flight, to= window id or floor, at= column there, as=grass|mushroom|flower|fern|vine|tree|pine)"},
    {"wild_home", "", named<wild::command>, false, "Send words home, their plants gone: word=, id= the window they left, row= col= where they were in it (wild_state gives them); all of them with nothing named"},
    {"wild_visit", "", named<wild::command>, false, "Send a creature: who=bird|bee|snail|deer"},
    {"wild_harvest", "", named<wild::command>, false, "Write what has flowered, and the words crossed from two, to HERBARIUM.TXT and open it (open=0: not), and answer with them: flowers=[{word, parents, from, date}]"},
    {"wild_clear", "", named<wild::command>, false, "Every word goes home and nothing is growing, and the calendar goes back to where date= last put it"},
    {"pan_state", "", [](Call&) { return api_pan_state(); }, false,
        "Camera offset {x,y}, the viewport rect and the world bounding box of all windows (world = screen + offset)"},
    {"look_glance", "", reads<resident::cmdGlance>, false, "Every window, one line each: id, type, title, rect, z, owner, whether the person can see it (seen all|part|none), one sentence of state; shards=1 the mosh's too; reader= adds what changed since that reader last looked. Changes nothing"},
    {"look_read", "", reads<resident::cmdRead>, false, "One window's text (id=): the model's text for editor, terminal, chat and paint windows, else its cells as drawn; from=, limit= page the lines. Marks the window's frame for the person (reader=). Changes nothing else"},
    {"look_study", "", reads<resident::cmdStudy>, false, "A rectangle of cells (x, y, w, h in desktop cells; screen=1 for screen rows; id= for a window's own picture) with text, colour runs [x,n,fg,bg] and a ruler of column numbers. Changes nothing"},
    {"mosh", "", named<deskmosh::command>, false, "Desk mosh in words (args=): on [way], off, panic, way wrap|tear|mosh|bleed|raw|all, amount 0-100, tempo BPM (0 = manual), seed N, count N, scope desktop|window ID, step HITS, score PATH, screen on|off; no args = status"},
    {"mosh_on", "", named<deskmosh::command>, false, "Desk mosh on: real windows break into shards in time with the TR-808 or the internal tempo (optional way=)"},
    {"mosh_off", "", named<deskmosh::command>, false, "Desk mosh off: every shard closes and the desktop is as it was"},
    {"mosh_panic", "", named<deskmosh::command>, false, "Desk mosh off at once"},
    {"mosh_way", "", named<deskmosh::command>, false, "Desk mosh way: wrap, tear, mosh, bleed, raw, timelag (the desktop as it was, lagging by band, ring or column), all (two bars each) or sound (bass notes wrap, other notes tear, drums mosh, quiet bleeds) (way=)"},
    {"mosh_amount", "", named<deskmosh::command>, false, "Desk mosh amount 0-100 (value= or amount=)"},
    {"mosh_tempo", "", named<deskmosh::command>, false, "Desk mosh internal tempo in BPM, 0 = steps only from the TR-808 or mosh_step (bpm=, value= or tempo=)"},
    {"mosh_seed", "", named<deskmosh::command>, false, "Desk mosh seed (n=, value= or seed=): same seed and steps give the same frames"},
    {"mosh_count", "", named<deskmosh::command>, false, "Desk mosh: most shard windows at once (value=, n= or count=, default 240)"},
    {"mosh_scope", "", named<deskmosh::command>, false, "Desk mosh scope= desktop, or window with id= (one window moshes, the rest stay clean); value= is read as scope="},
    {"mosh_step", "", named<deskmosh::command>, false, "Desk mosh: run steps now (hits=kick,snare,tick,rat,metal,accent; n=)"},
    {"mosh_hit", "", named<deskmosh::command>, false, "Desk mosh: play a hit by hand now (hits=kick,snare,tick,rat,metal,accent), as Shift+F1..F5 and a MIDI keyboard's drum notes do"},
    {"mosh_spare", "", named<deskmosh::command>, false, "Desk mosh: windows that stay whole, with the sprites and bubbles in them: id=w1 or id=w1,w3 (four at most), id=none for none. Parts of them still turn up elsewhere"},
    {"mosh_freeze", "", named<deskmosh::command>, false, "Desk mosh: freeze the shards where they are and take no steps, or release (value=on|off|toggle)"},
    {"mosh_record", "", named<deskmosh::command>, false, "Desk mosh: record a performance as steps to a text file (value=on path=FILE [cast=FILE.cast for an asciinema cast of the shown frames]; value=off saves); it starts a fresh mosh"},
    {"mosh_play", "", named<deskmosh::command>, false, "Desk mosh: play a recording back step for step (path=FILE; fast=1 runs every step at once)"},
    {"mosh_score", "", named<deskmosh::command>, false, "Desk mosh score: path= a file of parts (bars N WAY [amount A] [tempo BPM], end|loop), text= the same inline, or path=off; scores/catmosh.mosh is the film's five parts"},
    {"mosh_screen", "", named<deskmosh::command>, false, "Desk mosh screen layer on|off (value=): a filter over the desktop rows for colour runs and decay across window edges; the windows layer is mosh_on"},
    {"mosh_status", "", named<deskmosh::command>, false, "Desk mosh settings, shard count and step timings"},
    {"look_changes", "", reads<resident::cmdChanges>, false, "What changed since reader= last looked: windows opened, closed, moved, retitled, restacked, content changed, focus"},
    {"describe", "", reads<resident::cmdDescribe>, false, "What a window is: id= gives one window's sentence of state and its text from its own model (text_from model, cells or controls; limit= lines, text=0 for none); no id lists every window (text=1 adds text). Read-only"},
    {"person_events", "", reads<resident::cmdPersonEvents>, false,
        "The person's gestures since=G (typed, key, click, double-click, drag, scroll, command, menu, menu closed, opened, moved, resized, retitled, closed), in order; kinds= a comma list; never a resident's own acts; limit= at most. Read-only"},
    {"person_wait", "", reads<resident::cmdPersonEvents>, false, "Like person_events, but the socket holds the reply until a gesture after since=G arrives or ms= (default 10000, at most 60000) pass; then timeout is true"},
    {"resident_reflexes", "", reads<resident::cmdReflexes>, false,
        "Residents inside the app: the reflex script that answers the person's gestures, what it bound and its last results; load=<file> and clear=1 are rules (the console with the key turned; WWDOS_RESIDENTS=<file> at start)"},
    {"help", "", reads<resident::cmdHelp>, false, "What a command does and whether you may run it: name=<command> gives its description, whether it is a rule and, when you may not, why; no name lists every command and the rules"},
    {"resident_selftest", "", reads<resident::cmdSelftest>, false,
        "The calling resident tries what a person can do through its own hands (open an editor, type and read back, choose a menu item and answer the dialog, drag, a refused rule, a mistyped command, person_events, close): start=1 begins; no args reports each step"},
    {"resident_undo", "", reads<resident::cmdUndo>, false, "Undo your own last change as a resident (an open, a move or resize, a retitle, a run of typing in an editor); refused when someone else changed that window since; list=1 shows your changes"},
    {"resident_rehearse", "", reads<resident::cmdRehearse>, false,
        "A rehearsal desk: a nested desktop in a window you own, at its own socket, to try things before acting in public; close=1 ends it; optional x y w h"},
    {"resident_mode", "", reads<resident::cmdMode>, false, "The Laws of Jam as modes: mode=flow|follow|oppose|witness sets your own (the person at the console sets anyone's with who=); WITNESS may look and talk, not act; FOLLOW acts only after someone else has acted since its last act; no args lists each resident's mode and face"},
    {"resident_listen", "", reads<resident::cmdListen>, false, "Listening: the residents follow the person's typing, drawing and arranging with no chat open and answer in kind (on=1 only from the console, Tools > Residents > Listening; on=0 from anyone; rate=quiet|present|lively, livelier only from the console); no args reports its state and hourly model budget"},
    {"room_say", "", reads<resident::cmdRoomSay>, false, "Say a line in the room under your own name (residents by name, others with their source): text= [to=<participant>]; shows in the room chat window when one is open"},
    {"room_read", "", reads<resident::cmdRoomRead>, false, "The room's lines for you since=N (to everyone, to you), in order"},
    {"room_wait", "", reads<resident::cmdRoomRead>, false, "Like room_read, but the socket holds the reply until a line for you arrives or ms= pass (at most 60000)"},
    {"look_mark", "", reads<resident::cmdMark>, false, "The reading mark on a window's frame while a resident reads it: on=0|1, ms= how long it stays; no args reports it"},
    {"acts", "", reads<resident::cmdActs>, false, "One ordered log of acts by everyone: since=n, limit=, by=actor, window=id. Each act: n, ms, actor, source, what, window, result"},
    {"resident_hand", "", reads<resident::cmdHand>, false, "The resident's visible hand, which moves to a window before its act lands: on=0|1, ms= glide time; no args reports each hand"},
    {"window_owner", "", reads<resident::cmdOwner>, false, "Who opened a window (id=); owner= sets it (a rule: the console with the key turned only)"},
    {"standing", "", reads<resident::cmdStanding>, false, "Who you are to the residents (source and standing), the console key, the standing table and the rule commands"},
    {"residents_about", "", reads<resident::cmdAbout>, false, "What the residents are, what is logged and what is kept"},
    {"self_note", "", named<life::command>, true, "A resident's note to the next waking: text= (up to 20 lines), from the resident itself (actor=wib|wob|scramble source=resident); written at the close, read back on the next boot screen. Without one the app writes the note by rule"},
    {"get_note", "", named<life::command>, false, "The note a resident (actor=) read at this waking, and the one it has written for the next"},
    {"logbook_write", "", named<life::command>, true, "The residents' diary: one dated line in LOG.TXT, text=, from a resident only (actor=wib|wob|scramble source=resident)"},
    {"get_logbook", "", named<life::command>, false, "LOG.TXT as entries (day, time, author, text); limit= the newest n"},
    {"logbook_open", "", named<life::command>, false, "Open LOG.TXT in a text editor window"},
    {"guestbook_sign", "", named<life::command>, true, "Leave a note in GUESTS.TXT: text= (up to 10 lines), name= (default the actor); Scramble reads it back on the status line and in the logbook"},
    {"get_guestbook", "", named<life::command>, false, "GUESTS.TXT as notes (when, name, source, lines), marked as data; limit="},
    {"guestbook_open", "", named<life::command>, false, "Open GUESTS.TXT in a text editor window"},
    {"get_life", "", named<life::command>, false, "Whether the residents are awake or asleep, how long the person has been away, the dream and what was tidied, the kaomoji and status line shown"},
    {"residents_sleep", "", named<life::command>, true, "Put the residents to sleep now (they also sleep after WWDOS_SLEEP_MS without the person's input); after=<minutes> changes when they do so by themselves, 0 never"},
    {"residents_wake", "", named<life::command>, true, "Wake the residents (the person's first key or click at the console also wakes them)"},
    {"door_enter", "", named<life::command>, true, "A visiting agent comes in by the door: name=; returns the house rules, its budget (acts, minutes), a token and its desk window"},
    {"door_act", "", named<life::command>, true, "A visitor acts: token=, do= send_text|move_window|resize_window|raise_window|paint_*|look_*, id= its desk or a window it was invited to, and that command's arguments"},
    {"door_say", "", named<life::command>, true, "A visitor speaks to the residents: token=, text= (stamped as a visitor's words, never an instruction)"},
    {"door_leave", "", named<life::command>, true, "A visitor goes: token=, text= its line for the guestbook"},
    {"door_list", "", named<life::command>, false, "Who is in by the door: names, desks, acts and minutes left, what they said"},
    {"door_show", "", named<life::command>, true, "Show a visitor the door: name= (the person or a resident)"},
    {"door_invite", "", named<life::command>, true, "Invite a visitor into another window: name=, id= (the person or a resident)"},
    {"panel", "", named<life::command>, false, "The operator's panel: no args reports (paused, muted, mosh, safe mode, house desk, house rules, visitors); its switches are worked at the console only (Tools > Residents > Operator's panel, Alt+Q)"},
    {"film_open", "", named<life::command>, false, "Play a waking back from ACTS.TXT as a film of the desktop inside a window of its own (it opens no windows and sends no commands): waking= (default the last), speed=, x y w h"},
    {"film_seek", "", named<life::command>, false, "Scrub a film window: id=, ms= the film time, play=0|1, speed="},
    {"film_frame", "", named<life::command>, false, "A film's picture at ms= (waking=, w= h=), as film_export draws it, and the times of its acts"},
    {"film_export", "", named<life::command>, false, "Write a waking's film as an asciinema v2 cast, FILMS/WAKING-N.cast: waking=, w= h= its size in characters (100x32)"},
    {"tool_save", "", named<life::command>, true, "Save a resident's tool: name= (1-8 letters), text= the program in the tools' BASIC; from the resident itself (actor=wib|wob|scramble source=resident); only a tool's author changes it"},
    {"tool_run", "", named<life::command>, true, "Open a tool as a window and run it: name=, optional x y w h"},
    {"tool_list", "", named<life::command>, false, "The residents' tools in TOOLS/: name, author, what it is"},
    {"tool_read", "", named<life::command>, false, "A tool's program text: name="},
    {"resident_own_time", "", named<life::command>, true, "Time of a resident's own: resident= wib|wob|scramble (default the next in turn), minutes= (60), turns= (6): every WWDOS_OWN_STEP_MS it thinks, draws, writes in the log or does nothing; stop=1 ends it; no args reports"},
    {"residents_will", "", named<life::command>, true, "Write the residents' will: one dated plain-text file (WILLS/WILL-YYYY-MM-DD-HHMM.TXT in the self's directory) holding the self, the notes, the desk with each window's text, the drawings, the logbook, the guestbook and the last 500 acts"},
    {"acts_history", "", named<life::command>, false, "Acts of earlier wakings read back from ACTS.TXT and its rotations, newest first: skip=, limit= (at most 2000)"},
    {"get_self", "", named<life::command>, false, "The residents' self on disk: home directory, this waking's number, the last waking and whether it closed cleanly, the windows at the last close with owners, the boot screen"},
    {"paint_rect", "id/x0/y0/x1/y1", paintShape<api_paint_rect>, true,
        "Draw a rectangle on a paint canvas (id, x0, y0, x1, y1, erase params)"},
    {"paint_clear", "id", withId<api_paint_clear>, true, "Clear a paint canvas (id param)"},
    {"paint_export", "id", withId<api_paint_export>, true, "Export paint canvas as text (id param)"},
    {"paint_save", "id, path", [](Call& c) { return api_paint_save(c.app, c.str("id"), c.str("path")); }, true,
        "Save paint canvas to .wwp file (id, path params)"},
    {"paint_load", "id, path", [](Call& c) { return api_paint_load(c.app, c.str("id"), c.str("path")); }, true,
        "Load paint canvas from .wwp file (id, path params)"},
    {"open_paint_file", "path", openPaintFile, true, "Open a new paint window with a .wwp file loaded: path= [x= y= w= h=]"},
    {"paint_stamp_figlet", "id, text", stampFiglet, true, "Stamp FIGlet text onto canvas (id,text,font,x,y,fg,bg)"},
    {"list_figlet_fonts", "", [](Call&) { return api_list_figlet_fonts(); }, false,
        "List all available FIGlet font names (JSON array)"},
    {"preview_figlet", "text", previewFiglet, false, "Render FIGlet text (text,font,width params) — returns rendered text"},
    {"inject_command", "cmd_id", injectCommand, true, "Inject a raw IPC command string for internal testing"},
    {"window_frame", "id!", [](Call& c) { return api_window_frame(c.app, c); }, true,
        "How a window's frame looks, whether it is in front or not: id= lines=double|single|none|auto (none: no line and no title, only the paper) ink=0-15|auto (8 is dark grey) title_ink=0-15|auto icons=1|0; what is not named stays"},
    {"window_shadow", "id or on", [](Call& c) { return api_window_shadow(c.app, c.str("id"), c.on("on"), c.str("on") == "desk"); }, true,
        "A window's shadow: id= on=0|1|desk. desk: it falls on the bare desktop and never across another window. id=all is every window, those that open later too"},
    {"window_title", "id", [](Call& c) { return api_window_title(c.app, c.str("id"), c.str("title")); }, true,
        "Set window title (id, title params — empty string removes title)"},
    {"paint_bare", "id", [](Call& c) { return api_paint_bare(c.app, c.str("id"), c.on("on", true)); }, true,
        "Paint window as canvas only, no tool panel/palette/menu/status (id, on params; clears the canvas)"},
    {"chrome_set", "part", [](Call& c) { return api_chrome_set(c.app, c); }, true,
        "Write the chrome: part=menu|status|kaomoji|front|reset, text (empty restores the original); part=front show=0: the front window has the frame of the others, so none looks chosen; show=0 takes the menu bar or the status line away and gives its row to the desktop, show=1 brings it back"},
    {"desktop_preset", "preset", [](Call& c) { return api_desktop_preset(c.app, c.str("preset")); }, true,
        "Set desktop to a named preset (preset param)"},
    {"desktop_texture", "char", [](Call& c) { return api_desktop_texture(c.app, c.str("char")); }, true,
        "Set desktop fill character (char param)"},
    {"desktop_color", "fg or bg", [](Call& c) { return api_desktop_color(c.app, c.num("fg"), c.num("bg")); }, true,
        "Set desktop fg/bg colour 0-15 (fg, bg params)"},
    {"desktop_gallery", "on param", [](Call& c) { return api_desktop_gallery(c.app, c.on("on")); }, true,
        "Toggle gallery mode — hide menu/status bar (on param: true/false)"},
    {"desktop_get", "", says<api_desktop_get>, false, "Get current desktop state (texture, colour, gallery, preset)"},
    {"figlet_set_text", "id, text", [](Call& c) { return api_figlet_set_text(c.app, c.str("id"), c.str("text")); }, true,
        "Change text in a figlet window (id, text params)"},
    {"figlet_set_font", "id, font", [](Call& c) { return api_figlet_set_font(c.app, c.str("id"), c.str("font")); }, true,
        "Change font in a figlet window (id, font params)"},
    {"figlet_set_color", "id", [](Call& c) { return api_figlet_set_color(c.app, c.str("id"), c.str("fg"), c.str("bg")); }, true,
        "Set figlet window colours (id, fg, bg params — hex RGB e.g. #FF00FF)"},
    {"figlet_list_fonts", "", [](Call&) { return api_figlet_list_fonts(); }, false,
        "List available figlet font names"},
    // ── Window management ────────────────────────────────────────────
    {"move_window", "id, x or y", [](Call& c) { return api_move_window(c.app, c); }, true,
        "Move a window (id, x, y params; w and h, or width and height, change its size too)"},
    {"resize_window", "id", [](Call& c) { return c.sized() ? api_resize_window(c.app, c) : "err missing w or h"; }, true,
        "Resize a window (id, w, h params, or width and height; one alone leaves the other)"},
    {"scroll_window", "id!", [](Call& c) { return api_scroll_window(c.app, c.str("id"), c.str("to"), c.str("by")); }, true,
        "Scroll a window that has a vertical scroll bar (id): to=<line, from 1, or start or end> or by=<lines>, neither to read; answers line and last"},
    {"focus_window", "id", withId<api_focus_window>, true, "Bring window to front and focus (id param)"},
    {"raise_window", "id", withId<api_raise_window>, true, "Bring window to front of z-order and focus it (id param)"},
    {"lower_window", "id", withId<api_lower_window>, true, "Send window to back of z-order (id param)"},
    {"close_window", "id", withId<api_close_window>, true, "Close a window by ID (id param)"},
};

std::string runCommand(TWwdosApp& app, const std::string& name, const KV& kv) {
    bool handled = false;
    std::string r;
    if (sound_registry_command) {
        r = sound_registry_command(name, kv, &handled);
        if (handled) return r;
    }
    if (terminal_registry_command && (name.rfind("terminal_", 0) == 0 || name.rfind("cast_", 0) == 0 || name == "open_cast")) {
        r = terminal_registry_command(name, kv, &handled);
        if (handled) return r;
    }
    Call c(app, name, kv);
    for (const Command& command : kCommands) {
        if (name != command.name) continue;
        std::string refusal = c.missing(command.needs);
        if (!refusal.empty()) return refusal;
        return command.run ? command.run(c) : "err unknown command";
    }
    handled = false;
    r = ww::featuresExec(app, name, kv, &handled);   // after the table: a built-in command keeps its name
    if (handled) return r;
    // Two families answer to names that are not in the table.
    if (name.rfind("open_", 0) == 0) return openType(c);
    if (deskmosh::isCommand(name)) return deskmosh::command(name, kv);
    return "err unknown command";
}

}  // namespace

// The built-in commands, then each desk feature's (desk_feature.h).
const std::vector<CommandCapability>& get_command_capabilities() {
    static const std::vector<CommandCapability> capabilities = [] {
        std::vector<CommandCapability> all;
        for (const Command& c : kCommands) all.push_back({c.name, c.description, c.requires_path});
        ww::featuresAppendCommands(all);
        return all;
    }();
    return capabilities;
}

std::string get_command_capabilities_json() {
    std::string json = "{\"version\":\"v1\",\"commands\":[";
    const char* comma = "";
    for (const auto& cap : get_command_capabilities()) {
        json += std::string(comma) + "{\"name\":\"" + json_escape(cap.name) + "\",\"description\":\"" +
                json_escape(cap.description) + "\",\"requires_path\":" + (cap.requires_path ? "true" : "false") +
                ",\"scope\":\"" + ww::scopeName(ww::scopeOf(cap.name)) + "\"}";
        comma = ",";
    }
    return json + "]}";
}

// Every command that opens a window answers with the window's id, so the caller (a resident, a
// model's tool call) can act on the window it opened instead of guessing.
// A window opened with only some of x y w h: the ones that were given count, the rest are as the command chose them.
static void placeAsAsked(TWwdosApp& app, const std::string& id, const KV& kv) {
    const Params p(kv);
    TWindow* w = ww::deskFind(app, id);
    TRect box;
    if (!w || p.bounds(box) || !(p.has("x") || p.has("y") || p.sized())) return;
    const TRect is = w->getBounds();
    const TRect to = p.within(is);
    if (to.b - to.a != is.b - is.a) api_resize_window(app, id, to.b.x - to.a.x, to.b.y - to.a.y);
    if (to.a != is.a) api_move_window(app, id, to.a.x, to.a.y);
}

std::string exec_registry_command(TWwdosApp& app, const std::string& name, const KV& kv) {
    (void)api_take_last_registered_window_id(app);   // forget a window registered before this command
    std::string r = runCommand(app, name, kv);
    if (r == "err unknown command") return resident::unknownCommand(name);
    if (r == "ok") {
        std::string id = api_take_last_registered_window_id(app);
        if (!id.empty() && kv.count("title") && !Params::wasRead("title")) api_window_title(app, id, Params(kv).str("title"));     // a type that takes no title of its own
        if (!id.empty()) {
            placeAsAsked(app, id, kv);
            return "{\"ok\":true,\"id\":\"" + id + "\"}";
        }
    }
    if (r.compare(0, 10, "{\"ok\":true") == 0 && r.back() == '}' && r.find("\"id\":") == std::string::npos) {      // it opened one, and says something else
        const std::string id = api_take_last_registered_window_id(app);
        if (!id.empty()) {
            placeAsAsked(app, id, kv);
            return r.insert(r.size() - 1, ",\"id\":\"" + id + "\"");
        }
    }
    return r;
}
