#include "wild.h"
#include "sun.h"
#include "carry.h"
#include "dive.h"
#include "still.h"
#include "when_window.h"
#include "command_registry.h"
#include "window_type_registry.h"

#include "api_ipc.h"
#include "backrooms_tv_view.h"
#include "core/json_utils.h"
#include "core/base64_util.h"
#include "figlet_utils.h"
#include "resident_input.h"
#include "resident_senses.h"
#include "desk_mosh.h"
#include "screen_text.h"
#include "desk_status.h"
#include "rex_sense.h"
#include "resident_life.h"
#include "resident_hands.h"
#include "resident_teach.h"
#include "resident_listen.h"
#include "resident_room.h"

extern std::string api_window_text(TWwdosApp& app, const std::string& id);
// The machine's sound (app/sound/sound_host.cpp). Weak, so tests that link the
// registry without the sound files still link; there it is null.
std::string sound_registry_command(const std::string& name, const std::map<std::string, std::string>& kv,
                                   bool* handled) __attribute__((weak));
// Terminal transport (app/terminal_transport.cpp): weak for the same reason.
std::string terminal_registry_command(const std::string& name, const std::map<std::string, std::string>& kv,
                                      bool* handled) __attribute__((weak));

#include <cstdint>
#include <sys/stat.h>

#include <sstream>

// TRect for window bounds
#define Uses_TRect
#define Uses_TPoint
#define Uses_TEvent
#define Uses_TProgram
#include <tvision/tv.h>

extern void api_cascade(TWwdosApp& app);
extern std::string api_pan(int dx, int dy);
extern std::string api_pan_to(int x, int y);
extern std::string api_pan_state();
extern std::string api_sprite_command(const std::string& name, const std::map<std::string, std::string>& kv);
extern void api_toggle_scramble(TWwdosApp& app);
extern void api_expand_scramble(TWwdosApp& app);
extern std::string api_scramble_say(TWwdosApp& app, const std::string& text);
extern std::string api_scramble_pet(TWwdosApp& app);
extern void api_spawn_room_chat(TWwdosApp& app, const TRect* bounds);
extern std::string api_room_chat_receive(TWwdosApp& app, const std::string& sender, const std::string& text, const std::string& ts);
extern std::string api_room_presence(TWwdosApp& app, const std::string& participants_json);
extern std::string api_chat_receive(TWwdosApp& app, const std::string& sender, const std::string& text);
extern std::string api_wibwob_ask(TWwdosApp& app, const std::string& text);
extern std::string api_get_chat_history(TWwdosApp& app);
extern void api_tile(TWwdosApp& app);
extern void api_close_all(TWwdosApp& app);
extern void api_save_workspace(TWwdosApp& app);
extern bool api_open_workspace_path(TWwdosApp& app, const std::string& path);
extern void api_screenshot(TWwdosApp& app);
extern void api_set_pattern_mode(TWwdosApp& app, const std::string& mode);
extern std::string api_set_theme_mode(TWwdosApp& app, const std::string& mode);
extern std::string api_set_theme_variant(TWwdosApp& app, const std::string& variant);
extern std::string api_set_theme_variant_sweep(TWwdosApp& app, const std::string& variant, int sweepMs);
extern std::string api_reset_theme(TWwdosApp& app);
extern std::string api_window_shadow(TWwdosApp& app, const std::string& id, bool on);
extern std::string api_window_title(TWwdosApp& app, const std::string& id, const std::string& title);
extern std::string api_window_colour(TWwdosApp& app, const std::string& id, const std::string& colour, const std::string& ink);
extern std::string api_spawn_terminal_exec(TWwdosApp& app, const TRect* bounds, const std::string& exec, const std::string& title, bool hold);
extern std::string api_take_last_registered_window_id(TWwdosApp& app);
extern std::string api_paint_bare(TWwdosApp& app, const std::string& id, bool on);
extern std::string api_chrome_set(TWwdosApp& app, const std::string& which, const std::string& text);
extern std::string api_desktop_preset(TWwdosApp& app, const std::string& preset);
extern std::string api_desktop_texture(TWwdosApp& app, const std::string& ch);
extern std::string api_desktop_color(TWwdosApp& app, int fg, int bg);
extern std::string api_desktop_gallery(TWwdosApp& app, bool on);
extern std::string api_desktop_get(TWwdosApp& app);
extern std::string api_figlet_set_text(TWwdosApp& app, const std::string& id, const std::string& text);
extern std::string api_figlet_set_font(TWwdosApp& app, const std::string& id, const std::string& font);
extern std::string api_figlet_set_color(TWwdosApp& app, const std::string& id, const std::string& fg, const std::string& bg);
extern std::string api_figlet_list_fonts();
extern void api_open_animation_path(TWwdosApp& app, const std::string& path, const TRect* bounds, bool frameless, bool shadowless, const std::string& title);
extern void api_spawn_paint(TWwdosApp& app, const TRect* bounds);
extern void api_spawn_feed(TWwdosApp& app, const TRect* bounds, const std::string& by);
extern void api_spawn_tr808(TWwdosApp& app, const TRect* bounds, const std::map<std::string, std::string>& kv);
extern std::string api_tr808_action(TWwdosApp& app, const std::map<std::string, std::string>& kv);
extern void api_open_animation_path(TWwdosApp& app, const std::string& path);
// Generative art windows — previously only reachable via create_window
extern void api_spawn_gradient(TWwdosApp& app, const std::string& kind, const TRect* bounds);
extern void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds);
extern void api_spawn_backrooms_tv(TWwdosApp& app, const TRect* bounds, const BackroomsChannel* ch);
extern void api_spawn_browser(TWwdosApp& app, const TRect* bounds);
extern void api_spawn_figlet_text(TWwdosApp& app, const TRect* bounds,
    const std::string& text, const std::string& font, bool frameless, bool shadowless);
extern void api_spawn_figlet_text_at(TWwdosApp& app,
    const std::string& text, const std::string& font, int x, int y,
    bool frameless, bool shadowless);
extern void api_spawn_text_editor(TWwdosApp& app, const TRect* bounds, const std::string& title);
extern void api_spawn_wibwob(TWwdosApp& app, const TRect* bounds);
extern std::string api_gallery_list(TWwdosApp& app, const std::string& tab);
extern void api_spawn_terminal(TWwdosApp& app, const TRect* bounds);
extern std::string api_terminal_write(TWwdosApp& app, const std::string& text, const std::string& window_id);
extern std::string api_terminal_read(TWwdosApp& app, const std::string& window_id);

// Paint canvas wrappers (defined in wwdos_app.cpp, avoid tvision dependency)
extern std::string api_paint_cell(TWwdosApp& app, const std::string& id, int x, int y, uint8_t fg, uint8_t bg);
extern std::string api_paint_text(TWwdosApp& app, const std::string& id, int x, int y, const std::string& text, uint8_t fg, uint8_t bg);
extern std::string api_paint_line(TWwdosApp& app, const std::string& id, int x0, int y0, int x1, int y1, bool erase);
extern std::string api_paint_grid(TWwdosApp& app, const std::string& id, int x, int y, int w, int h,
                                  const std::string& chars, const std::string& attrs);
extern std::string api_paint_rect(TWwdosApp& app, const std::string& id, int x0, int y0, int x1, int y1, bool erase);
extern std::string api_paint_clear(TWwdosApp& app, const std::string& id);
extern std::string api_paint_export(TWwdosApp& app, const std::string& id);
extern std::string api_paint_save(TWwdosApp& app, const std::string& id, const std::string& path);
extern std::string api_paint_load(TWwdosApp& app, const std::string& id, const std::string& path);
extern void api_spawn_paint_with_file(TWwdosApp& app, const std::string& path);
extern std::string api_paint_stamp_figlet(TWwdosApp& app, const std::string& id,
    const std::string& text, const std::string& font,
    int x, int y, uint8_t fg, uint8_t bg);
extern std::string api_list_figlet_fonts();
extern std::string api_preview_figlet(const std::string& text, const std::string& font, int width);
extern std::string api_scroll_window(TWwdosApp& app, const std::string& id, const std::string& to, const std::string& by);
extern std::string api_move_window(TWwdosApp& app, const std::string& id, int x, int y);
extern std::string api_resize_window(TWwdosApp& app, const std::string& id, int width, int height);
extern std::string api_focus_window(TWwdosApp& app, const std::string& id);
extern std::string api_raise_window(TWwdosApp& app, const std::string& id);
extern std::string api_lower_window(TWwdosApp& app, const std::string& id);
extern std::string api_close_window(TWwdosApp& app, const std::string& id);

const std::vector<CommandCapability>& get_command_capabilities() {
    static const std::vector<CommandCapability> capabilities = {
        {"cascade", "Cascade all windows on desktop", false},
        {"tile", "Tile all windows on desktop", false},
        {"close_all", "Close all windows", false},
        {"save_workspace", "Save current workspace", false},
        {"open_workspace", "Open workspace from a path", true},
        {"screenshot", "Capture screen to a text snapshot", false},
        {"pattern_mode", "Set pattern mode: continuous or tiled", false},
        {"set_theme_mode", "Set theme mode: light or dark", true},
        {"set_theme_variant", "Set theme variant: monochrome, dark_pastel or ega (optional sweep_ms: the new colours roll down the screen over that time)", true},
        {"reset_theme", "Reset theme to default (monochrome + light)", false},
        {"open_scramble", "Toggle Scramble cat overlay", false},
        {"scramble_expand", "Toggle Scramble between smol and tall mode", false},
        {"scramble_say", "Send a message to Scramble chat (requires text param)", true},
        {"scramble_pet", "Pet the cat. She allows it.", false},
        {"open_room_chat", "Open Room Chat window (multi-user PartyKit room)", false},
        {"room_chat_receive", "Deliver incoming chat message to RoomChatView {sender, text, ts?}", true},
        {"room_presence", "Update participant list in RoomChatView {participants: JSON array}", true},
        {"new_paint_canvas", "Open a new paint canvas window", false},
        // ── Generative art windows ───────────────────────────────────────
        {"open_verse", "Open Verse Field generative poetry window", false},
        {"open_mycelium", "Open Mycelium organic growth simulation", false},
        {"open_orbit", "Open Orbit hypnotic geometry window", false},
        {"open_torus", "Open Torus spinning 3D shape", false},
        {"open_cube", "Open Cube rotating 3D wireframe", false},
        {"open_life", "Open Conway's Game of Life simulation", false},
        {"open_blocks", "Open Blocks abstract pattern generator", false},
        {"open_score", "Open Score musical notation display", false},
        {"open_ascii", "Open ASCII art display window", false},
        {"open_animated_gradient", "Open animated colour gradient", false},
        {"open_gradient", "Open static gradient window", false},
        {"open_monster_cam", "Open Monster Camera window", false},
        {"open_backrooms_tv", "Open Backrooms TV — live streaming ASCII art generator (optional params: theme, turns, primers, model; omit theme to show config dialog)", false},
        {"open_monster_verse", "Open Monster Verse eldritch poetry", false},
        {"open_when", "Open a window onto one place at another time (docs/when.md): age= one of when_state's ages; moving the window looks along the place", false},
        {"when_state", "The windows onto the place, the words left there and who is waiting, and the names of the ages", false},
        {"when_turn", "Turn a window (id=, or the one in front) to another age=, or by=N ages", false},
        {"when_leave", "Leave a word= of up to 10 letters at an age= (x= along the place): every later age has always known it", false},
        {"when_put", "Put who=wib|wob at an age= and x=, with says= and walking=1; gone=1 takes them away", false},
        {"when_clear", "Nobody is waiting and no word was ever left", false},
        {"open_hill", "Open the Hill: a sentence Wib&Wob climb by taking words out of it (path=FILE climbs your own text, [brackets] marking what can go)", false},
        {"open_monster_portal", "Open Monster Portal dimensional rift", false},
        {"open_browser", "Open the in-terminal web browser", false},
        {"open_figlet_text", "Open a FIGlet text window (optional text, font params; defaults to 'Hello' in 'standard')", false},
        {"open_text_editor", "Open a text editor window (optional title param)", false},
        {"open_wibwob", "Open the Wib&Wob chat window", false},
        // ── Games ────────────────────────────────────────────────────────
        {"open_micropolis_ascii", "Open Micropolis ASCII MVP window", false},
        {"open_quadra", "Open Quadra falling blocks game", false},
        {"open_snake", "Open Snake game", false},
        // ── Music ────────────────────────────────────────────────────────
        {"open_feed", "Open the Feed: the act log live, one line per act with a tag for who acted (PER WIB WOB SCR VIS GST API SYS); by=person|wib|wob|scramble|visitor|system filters; x y w h", false},
        {"open_tr808", "Open the TR-808 drum machine (optional preset, play=1, audio=0|1, tempo, x, y, w, h)", false},
        {"tr808", "Drive the TR-808 (action=play|stop|toggle|tempo bpm|select instrument|toggle_step step instrument?|set_step instrument step active|set_param instrument param value|load_preset preset|clear all?|instrument?|set_pattern bank number variation|swing value|scale value|accent value|master value|last_step value|mute instrument|solo instrument|audio on|random density|copy|paste|cursor step|text text|state; optional id). Steps are 0-15. Publishes tr808_step events on steps with hits", false},
        {"open_synth", "Open the synth: a PC speaker square voice and an FM voice (optional voice=pcspk|fm, patch, octave, gate, audio=0|1, x, y, w, h)", false},
        {"synth", "Play the synth (action=note note=C-4 vel dur|notes notes='C-4 E-4 . G-4' step=ms dur|sing words='ma ri a' notes='C-4 E-4 G-4' who=wib|wob step dur|voice value|patch value|octave value|gate value|audio on|render notes ...|state; optional id, voice, patch). Opens a window for note, notes and open", false},
        {"hear", "The ears: what the synth and the TR-808 sound now and sounded in the last seconds= (default 4): voices, notes, steps, levels, who, a meter and tracker rows; of=all|synth|tr808, row_ms=, window=. Changes nothing", false},
        {"sound", "The sound stream: action=state (output coreaudio|null|off, rate, lead_ms, the clock, notes, hits, late, FM channels busy) or action=capture ms= (the last ms of the mix: level and onset times on the clock). Changes nothing", false},
        {"open_tracker", "Open the tracker (rows down, channels across): track=<n> reads tracks/<n>.trk, text= a song, or a new one with channels='fm:bass fm:lead speaker drums', rows=, tempo=; play=1; optional x, y, w, h", false},
        {"tracker", "Write and play the tracker (action=set row ch cell='C-4 01 A37'|write ch row notes='C-2 . E-2 ===' step instr fx|clear row ch|all=1|play row|stop|loop on|tempo value|rows value|cursor row ch field octave|text|load track=|text=|save track=|state; optional id). Effects: Axy arpeggio, Vxx velocity, Gxx gate in sixteenths of a row", false},
        {"open_midi", "Open the MIDI window: what arrives and what leaves (optional x, y, w, h)", false},
        {"midi", "MIDI (action=state|log n=|in data='90 3C 64' (as if it arrived: plays the synth)|out data=|clock on=0|1). The TR-808 and the tracker send clock and notes out; input plays the synth with real key releases", false},
        {"jam", "Residents jam: action=start as=wib|wob|scramble mode=answer|echo|invert wait_ms= model=auto|off: the resident answers the person's last synth phrase when they stop for wait_ms (by rule, or a confined model call chooses the notes when one is present); stop; state lists the answers", false},
        {"voice", "The residents' voices: action=state (which macOS voice sings for wib and wob, and whether it is a stand-in) or action=render who= word= note= dur= (renders without sounding: samples, the pitch it speaks at and is sung at). Sing with synth action=sing or a tracker voice channel", false},
        {"open_event_score", "Open an event score: score=<n> reads scores/<n>.score, or text= (the score itself), neither: scores/call-and-answer.score; start=1 starts it; optional x, y, w, h", false},
        {"event_score", "Run the event score (action=start|stop|state; optional id): state gives the section, bar, beat, the instruction now and next, what was heard in each section, and the phrase to answer", false},
        {"open_rogue", "Open WibWob Rogue dungeon crawler", false},
        {"open_deep_signal", "Open Deep Signal space scanner game", false},
        {"open_apps", "Open the Applications folder browser", false},
        {"open_gallery", "Open the ASCII Art Gallery browser with tabbed primer explorer", false},
        {"gallery_list", "List available primer filenames (optional tab param: 1/#-C, 2/D-L, 3/M, 4/N-S, 5/T-Z, 6/Find with search param)", false},
        {"open_primer", "Open a primer file by name in a viewer window (requires path param, e.g. 'wibwob-faces.txt'; optional x, y, w, h, title, frameless, shadowless, colour, ink)", true},
        {"window_colour", "Colour a window: id, colour (blue|cyan|grey|black|magenta|red|green|brown|default), ink (0-15)", true},
        {"open_terminal", "Open a terminal emulator window (optional x, y, w, h, title; exec=<command> runs it instead of a shell, no prompt or echo; hold=1 keeps the last screen after it exits)", false},
        {"terminal_write", "Send text input to the terminal emulator (requires text param; optional window_id)", true},
        {"terminal_read", "Read the visible text content of a terminal window (optional window_id param)", false},
        {"terminal_pause", "Pause what runs in a terminal window: its program and everything it started stop (id=, default the focused terminal, else the only one)", false},
        {"terminal_resume", "Resume a paused terminal window's program from where it stopped (id=, default as terminal_pause)", false},
        {"terminal_toggle", "Pause a running terminal window's program, or resume a paused one (id=, default as terminal_pause)", false},
        {"terminal_state", "A terminal window's program: state running|paused|exited, its name, seconds paused, and keyboard grab|focus|none (grab: the window holds the keyboard) (id=)", false},
        {"terminal_status", "What the programs in a terminal window report about themselves with OSC 7501 (working, blocked on a question, done, error, with a message): the headline and every record (id=)", false},
        {"desk_status", "The desk's own OSC 7501 status as the terminal it runs in sees it (Rex shows it on the tab); state=working|blocked|done|error|idle|clear with id=, msg=, kind=, title=, progress= reports a job (a show, a print)", false},
        {"rex_event", "An event from the person's Rex workspace, sent by tools/rex/wibwob_relay.lua: kind=status|exit|bell|block|window|session with block=, session=, label=, state=, status_kind=, app=, msg=, exit=, what=. It goes to the Feed; a blocked or failed program wakes the residents and Scramble remarks on it", false},
        {"open_rex", "Open a live Rex terminal (a block) as a desk window you can type into: block=<id or label>, optional session=, fit=1 (size the block to the window), x, y, w, h, title. Its program status shows on the frame", false},
        {"rex_world", "What the residents know of the person's Rex workspace: every block's last status and exit, newest first", false},
        {"terminal_record", "Record a terminal window's output as an asciinema v2 cast: action=start file=<path.cast>, action=stop, action=state (id=)", false},
        {"desk_record", "Film the whole screen as an asciinema v2 cast: action=start file=<path.cast> [fps=12], action=stop, action=state. open_cast plays it back; tools/cast_to_video.py makes an mp4", false},
        {"open_cast", "Open a cast player window for an asciinema v2 file (file=, optional x, y, speed=, loop=1, paused=1); no child process runs", false},
        {"cast_control", "Drive a cast player window: action=play|pause|toggle, seek=<seconds>, speed=<0.25-8>, loop=0|1 (id=, default the focused player)", false},
        {"cast_state", "A cast player window's file, size, duration, position, playing, speed and loop (id=)", false},
        {"terminal_release", "Give the keyboard back from a terminal window that holds it (Window > Grab Keyboard); the person's chord is Alt-End (id=)", false},
        {"chat_receive", "Display a remote chat message in Scramble (sender + text params)", true},
        {"wibwob_ask", "Send a user message to the Wib&Wob chat window, triggering an AI response (text param)", true},
        {"get_chat_history", "Return Wib&Wob chat history as JSON array of {role, content} messages", false},
        {"paint_cell", "Set a single cell on a paint canvas (id, x, y, fg, bg params)", true},
        {"paint_text", "Write text on a paint canvas (id, x, y, text, fg, bg params)", true},
        {"paint_grid", "Write a w x h block of text cells on a paint canvas in one redraw (id, x, y, w, h, chars, attrs; chars and attrs are base64 of w*h bytes, row by row, attr = fg | bg<<4)", true},
        {"paint_line", "Draw a line on a paint canvas (id, x0, y0, x1, y1, erase params)", true},
        {"window_text", "Text held by a window (text editor windows): id param; returns its lines", false},
        {"resident_key", "Resident input: keys (keys='Ctrl+S Enter F2' and/or text=...) to window id= without moving the person's focus; no id: the focused window, as the person's keys go. Queued, in order; result names the seq range", true},
        {"resident_mouse", "Resident input: action=click|double|down|up|move|drag|scroll at desktop cells x,y (drag: x2,y2; scroll: dir, count; button, mods); id= delivers to that window without raising or focusing it", true},
        {"resident_status", "Resident input queue, delivery log since=seq, the person's state and the windows the resident owns", false},
        {"resident_manners", "Resident manners: share_ms (how long a window stays the person's after their last input), wait_on_button, clear=1 drops the queue", true},
        {"resident_front", "What is in front: the modal dialog or open menu, its controls with labels and kinds, and how to accept or cancel; the focused window; other dialogs", false},
        {"resident_press", "Press a dialog control by its label (label=, item= for a list or cluster entry, value= for an input line; id= or the dialog in front)", true},
        {"resident_menu", "List the menu bar as names, or choose=File>Open a menu item by name (id= sends the command to that window first)", true},
        {"pan", "Pan the camera by dx=, dy= cells (world is unbounded; windows move by -dx,-dy on screen); returns pan_state", true},
        {"pan_to", "Set the camera's world offset to x=, y= (0,0 is home); returns pan_state", true},
        {"pan_home", "Return the camera to world offset 0,0; returns pan_state", true},
        {"sprite", "Put or change a desk sprite (docs/desk-sprites.md): name=, text= rows (primer form: optional FPS=n line, frames split by a ---- line), win= window id (x,y are then cells inside its frame) or none (world cells), x= y=, to_x= to_y= ms= arc= to move, fg= bg=, air=0|1|2, loop=, show=, front=1, solid=1 (spaces are drawn too); returns sprite_state", true},
        {"sprite_clear", "Remove the desk sprite name=, or every sprite", false},
        {"sun", "The sun (docs/sun.md): every window casts a shadow that swings and stretches with the hour. on=1|0, hour=0..24, rate=hours a second, walk=1 (the snowman goes home by himself), home_x= home_y=, label=0 hides the time; returns sun_state", false},
        {"sun_state", "The hour, how far shadows reach, the snowman's water, the flowers, and who is where and how much of them is in the shade", false},
        {"sun_put", "Put who=snowman|wib|wob|cat on the floor at x= y=, says=; gone=1 takes them away; water=0..100 (with drip=1 what he loses comes up as flowers); walking=1; asleep=1 for the cat", false},
        {"sun_clear", "Nobody on the floor and no flowers", false},
        {"carry", "Moving house (docs/carry.md): Wib and Wob carry every window on a plank between them. on=1|0 (0 puts every window back where it was), wib= wob= how far each lifts their end (0..14), pace=cells a second, at=how far along, auto=0 waits for carry_step, down=1 puts the plank down, asleep=0|1 the cat; returns carry_state", false},
        {"carry_state", "How far they are, the slope, whether they can see each other, and where each window is: carried, falling, behind or ahead", false},
        {"carry_step", "Move everything on by n= steps of a 25th of a second", false},
        {"carry_push", "Push a window on the plank: id=, vx= vy= cells a second; drop=1 lets it fall off the front", false},
        {"carry_say", "who=wib|wob|cat says=", false},
        {"dive", "Breathe in (docs/dive.md): the sea, and a window of air going down in it that gets smaller by Boyle's law. on=1|0, to= metres to go to, rate= metres a second, stay=1 stops about here, at= be there now, air=how many roomfuls, eye=0..1 the enormous one's eye, inside=1 it is in the room, breath=1 it breathes out, asleep=0|1 the cat, auto=0 waits for dive_step; returns dive_state", false},
        {"dive_state", "How deep, how much air, the room's place and size, and the words of each that still fit", false},
        {"dive_step", "Move everything on by n= steps of a 25th of a second", false},
        {"still", "Stand still very fast (docs/still.md): the floor is a picture that only changes where a window has covered it. on=1|0, picture= start at this one, auto=0 keeps the bus away", false},
        {"still_state", "Which picture they are in, what they say, and how much of the desk is the next one already", false},
        {"still_pass", "Send the number 9 bus past: w= columns, way=1 to the right or -1, rate= columns a second", false},
        {"still_blink", "Shut the eyes of whoever is looking, for a moment: everything is covered at once", false},
        {"dive_say", "who=wib|wob|cat|sea says= ; keep= for wib and wob, the words that go last, the very last first", false},
        {"wild", "The wild (docs/wild.md): a desktop left alone goes back to nature. on=1|0; speed=N (days pass N times faster), skip=DAYS, date=YYYY-MM-DD (the season), sky=clear|rain|snow|wind|auto, still=SECONDS of nobody before words come loose, seed=N; returns wild_state", false},
        {"wild_state", "What is growing: days alone, date, sky, every plant with its word, kind, source window, place and share grown, and the creatures", false},
        {"wild_loose", "Let one word go from a window's text (word=, id= window, row= col= in it, now=1 with no flight, to= window id or floor, at= column there, as=grass|mushroom|flower|fern|vine|tree|pine)", false},
        {"wild_home", "Send words home, their plants gone: word=, id= the window they left, row= col= where they were in it (wild_state gives them); all of them with nothing named", false},
        {"wild_visit", "Send a creature: who=bird|bee|snail|deer", false},
        {"wild_harvest", "Write what has flowered, and the words crossed from two, to HERBARIUM.TXT and open it", false},
        {"wild_clear", "Every word goes home and nothing is growing", false},
        {"sprite_state", "Every desk sprite: name, win, x, y, w, h, frames, moving, air", false},
        {"pan_state", "Camera offset {x,y}, the viewport rect and the world bounding box of all windows (world = screen + offset)", false},
        {"look_glance", "Every window, one line each: id, type, title, rect, z, owner, whether the person can see it (seen all|part|none), one sentence of state; reader= adds what changed since that reader last looked. Changes nothing", false},
        {"look_read", "One window's text (id=): the model's text for editor, terminal, chat and paint windows, else its cells as drawn; from=, limit= page the lines. Marks the window's frame for the person (reader=). Changes nothing else", false},
        {"look_study", "A rectangle of cells (x, y, w, h in desktop cells; screen=1 for screen rows; id= for a window's own picture) with text, colour runs [x,n,fg,bg] and a ruler of column numbers. Changes nothing", false},
        {"mosh", "Desk mosh in words (args=): on [way], off, panic, way wrap|tear|mosh|bleed|raw|all, amount 0-100, tempo BPM (0 = manual), seed N, count N, scope desktop|window ID, step HITS, score PATH, screen on|off; no args = status", false},
        {"mosh_on", "Desk mosh on: real windows break into shards in time with the TR-808 or the internal tempo (optional way=)", false},
        {"mosh_off", "Desk mosh off: every shard closes and the desktop is as it was", false},
        {"mosh_panic", "Desk mosh off at once", false},
        {"mosh_way", "Desk mosh way: wrap, tear, mosh, bleed, raw, timelag (the desktop as it was, lagging by band, ring or column), all (two bars each) or sound (bass notes wrap, other notes tear, drums mosh, quiet bleeds) (way=)", false},
        {"mosh_amount", "Desk mosh amount 0-100 (value=)", false},
        {"mosh_tempo", "Desk mosh internal tempo in BPM, 0 = steps only from the TR-808 or mosh_step (bpm=)", false},
        {"mosh_seed", "Desk mosh seed (n=): same seed and steps give the same frames", false},
        {"mosh_count", "Desk mosh: most shard windows at once (value=, default 240)", false},
        {"mosh_scope", "Desk mosh scope: desktop, or window with id= (one window moshes, the rest stay clean)", false},
        {"mosh_step", "Desk mosh: run steps now (hits=kick,snare,tick,rat,metal,accent; n=)", false},
        {"mosh_hit", "Desk mosh: play a hit by hand now (hits=kick,snare,tick,rat,metal,accent), as Shift+F1..F5 and a MIDI keyboard's drum notes do", false},
        {"mosh_freeze", "Desk mosh: freeze the shards where they are and take no steps, or release (value=on|off|toggle)", false},
        {"mosh_record", "Desk mosh: record a performance as steps to a text file (value=on path=FILE [cast=FILE.cast for an asciinema cast of the shown frames]; value=off saves); it starts a fresh mosh", false},
        {"mosh_play", "Desk mosh: play a recording back step for step (path=FILE; fast=1 runs every step at once)", false},
        {"mosh_score", "Desk mosh score: path= a file of parts (bars N WAY [amount A] [tempo BPM], end|loop), text= the same inline, or path=off; scores/catmosh.mosh is the film's five parts", false},
        {"mosh_screen", "Desk mosh screen layer on|off (value=): a filter over the desktop rows for colour runs and decay across window edges; the windows layer is mosh_on", false},
        {"mosh_status", "Desk mosh settings, shard count and step timings", false},
        {"look_changes", "What changed since reader= last looked: windows opened, closed, moved, retitled, restacked, content changed, focus", false},
        {"describe", "What a window is: id= gives one window's sentence of state and its text from its own model (text_from model, cells or controls; limit= lines, text=0 for none); no id lists every window (text=1 adds text). Read-only", false},
        {"person_events", "The person's gestures since=G (typed, key, click, double-click, drag, scroll, command, menu, menu closed, opened, moved, resized, retitled, closed), in order; kinds= a comma list; never a resident's own acts. Read-only", false},
        {"person_wait", "Like person_events, but the socket holds the reply until a gesture after since=G arrives or ms= (default 10000, at most 60000) pass; then timeout is true", false},
        {"resident_reflexes", "Residents inside the app: the reflex script that answers the person's gestures, what it bound and its last results; load=<file> and clear=1 are rules (the console with the key turned; WWDOS_RESIDENTS=<file> at start)", false},
        {"help", "What a command does and whether you may run it: name=<command> gives its description, whether it is a rule and, when you may not, why; no name lists every command and the rules", false},
        {"resident_selftest", "The calling resident tries what a person can do through its own hands (open an editor, type and read back, choose a menu item and answer the dialog, drag, a refused rule, a mistyped command, person_events, close): start=1 begins; no args reports each step", false},
        {"resident_undo", "Undo your own last change as a resident (an open, a move or resize, a retitle, a run of typing in an editor); refused when someone else changed that window since; list=1 shows your changes", false},
        {"resident_rehearse", "A rehearsal desk: a nested desktop in a window you own, at its own socket, to try things before acting in public; close=1 ends it; optional x y w h", false},
        {"resident_mode", "The Laws of Jam as modes: mode=flow|follow|oppose|witness sets your own (the person at the console sets anyone's with who=); WITNESS may look and talk, not act; FOLLOW acts only after someone else has acted since its last act; no args lists each resident's mode and face", false},
        {"resident_listen", "Listening: the residents follow the person's typing, drawing and arranging with no chat open and answer in kind (on=1 only from the console, Tools > Residents > Listening; on=0 from anyone; rate=quiet|present|lively, livelier only from the console); no args reports its state and hourly model budget", false},
        {"room_say", "Say a line in the room under your own name (residents by name, others with their source): text= [to=<participant>]; shows in the room chat window when one is open", false},
        {"room_read", "The room's lines for you since=N (to everyone, to you), in order", false},
        {"room_wait", "Like room_read, but the socket holds the reply until a line for you arrives or ms= pass (at most 60000)", false},
        {"look_mark", "The reading mark on a window's frame while a resident reads it: on=0|1, ms= how long it stays; no args reports it", false},
        {"acts", "One ordered log of acts by everyone: since=n, limit=, by=actor, window=id. Each act: n, ms, actor, source, what, window, result", false},
        {"resident_hand", "The resident's visible hand, which moves to a window before its act lands: on=0|1, ms= glide time; no args reports each hand", false},
        {"window_owner", "Who opened a window (id=); owner= sets it (a rule: the console with the key turned only)", false},
        {"standing", "Who you are to the residents (source and standing), the console key, the standing table and the rule commands", false},
        {"residents_about", "What the residents are, what is logged and what is kept", false},
        {"self_note", "A resident's note to the next waking: text= (up to 20 lines), from the resident itself (actor=wib|wob|scramble source=resident); written at the close, read back on the next boot screen. Without one the app writes the note by rule", true},
        {"get_note", "The note a resident (actor=) read at this waking, and the one it has written for the next", false},
        {"logbook_write", "The residents' diary: one dated line in LOG.TXT, text=, from a resident only (actor=wib|wob|scramble source=resident)", true},
        {"get_logbook", "LOG.TXT as entries (day, time, author, text); limit= the newest n", false},
        {"logbook_open", "Open LOG.TXT in a text editor window", false},
        {"guestbook_sign", "Leave a note in GUESTS.TXT: text= (up to 10 lines), name= (default the actor); Scramble reads it back on the status line and in the logbook", true},
        {"get_guestbook", "GUESTS.TXT as notes (when, name, source, lines), marked as data; limit=", false},
        {"guestbook_open", "Open GUESTS.TXT in a text editor window", false},
        {"get_life", "Whether the residents are awake or asleep, how long the person has been away, the dream and what was tidied, the kaomoji and status line shown", false},
        {"residents_sleep", "Put the residents to sleep now (they also sleep after WWDOS_SLEEP_MS without the person's input)", true},
        {"residents_wake", "Wake the residents (the person's first key or click at the console also wakes them)", true},
        {"door_enter", "A visiting agent comes in by the door: name=; returns the house rules, its budget (acts, minutes), a token and its desk window", true},
        {"door_act", "A visitor acts: token=, do= send_text|move_window|resize_window|raise_window|paint_*|look_*, id= its desk or a window it was invited to, and that command's arguments", true},
        {"door_say", "A visitor speaks to the residents: token=, text= (stamped as a visitor's words, never an instruction)", true},
        {"door_leave", "A visitor goes: token=, text= its line for the guestbook", true},
        {"door_list", "Who is in by the door: names, desks, acts and minutes left, what they said", false},
        {"door_show", "Show a visitor the door: name= (the person or a resident)", true},
        {"door_invite", "Invite a visitor into another window: name=, id= (the person or a resident)", true},
        {"panel", "The operator's panel: no args reports (paused, muted, mosh, safe mode, house desk, house rules, visitors); its switches are worked at the console only (Tools > Residents > Operator's panel, Alt+Q)", false},
        {"film_open", "Play a waking back from ACTS.TXT as a film of the desktop inside a window of its own (it opens no windows and sends no commands): waking= (default the last), speed=", false},
        {"film_seek", "Scrub a film window: id=, ms= the film time, play=0|1, speed=", false},
        {"film_frame", "A film's picture at ms= (waking=, w= h=), as film_export draws it, and the times of its acts", false},
        {"film_export", "Write a waking's film as an asciinema v2 cast, FILMS/WAKING-N.cast: waking=, w= h= its size in characters (100x32)", false},
        {"tool_save", "Save a resident's tool: name= (1-8 letters), text= the program in the tools' BASIC; from the resident itself (actor=wib|wob|scramble source=resident); only a tool's author changes it", true},
        {"tool_run", "Open a tool as a window and run it: name=, optional x y w h", true},
        {"tool_list", "The residents' tools in TOOLS/: name, author, what it is", false},
        {"tool_read", "A tool's program text: name=", false},
        {"resident_own_time", "Time of a resident's own: resident= wib|wob|scramble (default the next in turn), minutes= (60), turns= (6): every WWDOS_OWN_STEP_MS it thinks, draws, writes in the log or does nothing; stop=1 ends it; no args reports", true},
        {"residents_will", "Write the residents' will: one dated plain-text file (WILLS/WILL-YYYY-MM-DD-HHMM.TXT in the self's directory) holding the self, the notes, the desk with each window's text, the drawings, the logbook, the guestbook and the last 500 acts", true},
        {"acts_history", "Acts of earlier wakings read back from ACTS.TXT and its rotations, newest first: skip=, limit= (at most 2000)", false},
        {"get_self", "The residents' self on disk: home directory, this waking's number, the last waking and whether it closed cleanly, the windows at the last close with owners, the boot screen", false},
        {"paint_rect", "Draw a rectangle on a paint canvas (id, x0, y0, x1, y1, erase params)", true},
        {"paint_clear", "Clear a paint canvas (id param)", true},
        {"paint_export", "Export paint canvas as text (id param)", true},
        {"paint_save", "Save paint canvas to .wwp file (id, path params)", true},
        {"paint_load", "Load paint canvas from .wwp file (id, path params)", true},
        {"open_paint_file", "Open a new paint window with a .wwp file loaded (path param)", true},
        {"paint_stamp_figlet", "Stamp FIGlet text onto canvas (id,text,font,x,y,fg,bg)", true},
        {"list_figlet_fonts", "List all available FIGlet font names (JSON array)", false},
        {"preview_figlet", "Render FIGlet text (text,font,width params) — returns rendered text", false},
        {"inject_command", "Inject a raw IPC command string for internal testing", true},
        {"window_shadow", "Toggle window shadow (id, on params)", true},
        {"window_title", "Set window title (id, title params — empty string removes title)", true},
        {"paint_bare", "Paint window as canvas only, no tool panel/palette/menu/status (id, on params; clears the canvas)", true},
        {"chrome_set", "Write the chrome: part=menu|status|kaomoji|reset, text (empty restores the original)", true},
        {"desktop_preset", "Set desktop to a named preset (preset param)", true},
        {"desktop_texture", "Set desktop fill character (char param)", true},
        {"desktop_color", "Set desktop fg/bg colour 0-15 (fg, bg params)", true},
        {"desktop_gallery", "Toggle gallery mode — hide menu/status bar (on param: true/false)", true},
        {"desktop_get", "Get current desktop state (texture, colour, gallery, preset)", false},
        {"figlet_set_text", "Change text in a figlet window (id, text params)", true},
        {"figlet_set_font", "Change font in a figlet window (id, font params)", true},
        {"figlet_set_color", "Set figlet window colours (id, fg, bg params — hex RGB e.g. #FF00FF)", true},
        {"figlet_list_fonts", "List available figlet font names", false},
        // ── Window management ────────────────────────────────────────────
        {"move_window", "Move a window (id, x, y params)", true},
        {"resize_window", "Resize a window (id, w, h params)", true},
        {"scroll_window", "Scroll a window that has a vertical scroll bar (id): to=<line, from 1> or by=<lines>, neither to read; answers line and last", true},
        {"focus_window", "Bring window to front and focus (id param)", true},
        {"raise_window", "Bring window to front of z-order and focus it (id param)", true},
        {"lower_window", "Send window to back of z-order (id param)", true},
        {"close_window", "Close a window by ID (id param)", true},
    };
    return capabilities;
}

std::string get_command_capabilities_json() {
    std::ostringstream os;
    os << "{\"version\":\"v1\",\"commands\":[";
    const auto& caps = get_command_capabilities();
    for (size_t i = 0; i < caps.size(); ++i) {
        const auto& cap = caps[i];
        if (i > 0)
            os << ",";
        os << "{"
           << "\"name\":\"" << json_escape(cap.name) << "\","
           << "\"description\":\"" << json_escape(cap.description) << "\","
           << "\"requires_path\":" << (cap.requires_path ? "true" : "false")
           << "}";
    }
    os << "]}";
    return os.str();
}

static std::string exec_registry_command_inner(
    TWwdosApp& app,
    const std::string& name,
    const std::map<std::string, std::string>& kv);

// Every command that opens a window answers with the window's id, so the caller (a resident, a
// model's tool call) can act on the window it opened instead of guessing.
std::string exec_registry_command(
    TWwdosApp& app,
    const std::string& name,
    const std::map<std::string, std::string>& kv) {
    (void)api_take_last_registered_window_id(app);   // forget a window registered before this command
    std::string r = exec_registry_command_inner(app, name, kv);
    if (r == "err unknown command") return resident::unknownCommand(name);
    if (r == "ok") {
        std::string id = api_take_last_registered_window_id(app);
        if (!id.empty()) return "{\"ok\":true,\"id\":\"" + id + "\"}";
    }
    return r;
}

static std::string exec_registry_command_inner(
    TWwdosApp& app,
    const std::string& name,
    const std::map<std::string, std::string>& kv) {
    if (sound_registry_command) {
        bool handled = false;
        std::string r = sound_registry_command(name, kv, &handled);
        if (handled) return r;
    }
    if (terminal_registry_command && (name.rfind("terminal_", 0) == 0 || name.rfind("cast_", 0) == 0 || name == "open_cast")) {
        bool handled = false;
        std::string r = terminal_registry_command(name, kv, &handled);
        if (handled) return r;
    }
    if (name == "cascade") {
        api_cascade(app);
        return "ok";
    }
    if (name == "tile") {
        api_tile(app);
        return "ok";
    }
    if (name == "close_all") {
        api_close_all(app);
        return "ok";
    }
    if (name == "save_workspace") {
        api_save_workspace(app);
        return "ok";
    }
    if (name == "open_workspace") {
        auto it = kv.find("path");
        if (it == kv.end() || it->second.empty())
            return "err missing path";
        return api_open_workspace_path(app, it->second) ? "ok" : "err open workspace failed";
    }
    if (name == "desk_record") {
        auto get = [&](const char* k, const char* d) { auto it = kv.find(k); return it == kv.end() ? std::string(d) : it->second; };
        return ww::deskRecord(get("action", "state"), get("file", ""), std::atoi(get("fps", "12").c_str()));
    }
    if (name == "screenshot") {
        api_screenshot(app);
        return "ok";
    }
    if (name == "pattern_mode") {
        auto it = kv.find("mode");
        std::string mode = (it == kv.end() || it->second.empty()) ? "continuous" : it->second;
        api_set_pattern_mode(app, mode);
        return "ok";
    }
    if (name == "set_theme_mode") {
        auto it = kv.find("mode");
        if (it == kv.end() || it->second.empty())
            return "err missing mode";
        return api_set_theme_mode(app, it->second);
    }
    if (name == "set_theme_variant") {
        auto it = kv.find("variant");
        if (it == kv.end() || it->second.empty())
            return "err missing variant";
        auto si = kv.find("sweep_ms");
        int sweep = si != kv.end() ? std::atoi(si->second.c_str()) : 0;
        return api_set_theme_variant_sweep(app, it->second, sweep);
    }
    if (name == "reset_theme") {
        return api_reset_theme(app);
    }
    if (name == "open_scramble") {
        api_toggle_scramble(app);
        return "ok";
    }
    if (name == "scramble_expand") {
        api_expand_scramble(app);
        return "ok";
    }
    if (name == "scramble_say") {
        auto it = kv.find("text");
        if (it == kv.end() || it->second.empty())
            return "err missing text";
        return api_scramble_say(app, it->second);
    }
    if (name == "scramble_pet") {
        return api_scramble_pet(app);
    }
    if (name == "open_room_chat") {
        api_spawn_room_chat(app, nullptr);
        return "ok";
    }
    if (name == "room_chat_receive") {
        auto sender = kv.count("sender") ? kv.at("sender") : std::string("remote");
        auto text = kv.count("text") ? kv.at("text") : std::string("");
        auto ts = kv.count("ts") ? kv.at("ts") : std::string("");
        if (text.empty())
            return "err missing text";
        return api_room_chat_receive(app, sender, text, ts);
    }
    if (name == "room_presence") {
        auto participants = kv.count("participants") ? kv.at("participants") : std::string("[]");
        return api_room_presence(app, participants);
    }
    if (name == "new_paint_canvas") {
        api_spawn_paint(app, nullptr);
        return "ok";
    }
    if (name == "open_feed") {
        TRect r;
        const TRect* b = nullptr;
        if (kv.count("x") && kv.count("y") && kv.count("w") && kv.count("h")) {
            int x = std::atoi(kv.at("x").c_str()), y = std::atoi(kv.at("y").c_str());
            r = TRect(x, y, x + std::atoi(kv.at("w").c_str()), y + std::atoi(kv.at("h").c_str()));
            b = &r;
        }
        api_spawn_feed(app, b, kv.count("by") ? kv.at("by") : "");
        std::string id = api_take_last_registered_window_id(app);
        return id.empty() ? "ok" : "{\"ok\":true,\"id\":\"" + id + "\"}";
    }
    if (name == "open_tr808") {
        TRect r;
        const TRect* b = nullptr;
        if (kv.count("x") && kv.count("y") && kv.count("w") && kv.count("h")) {
            int x = std::atoi(kv.at("x").c_str()), y = std::atoi(kv.at("y").c_str());
            r = TRect(x, y, x + std::atoi(kv.at("w").c_str()), y + std::atoi(kv.at("h").c_str()));
            b = &r;
        }
        api_spawn_tr808(app, b, kv);
        std::string id = api_take_last_registered_window_id(app);
        return id.empty() ? "ok" : "{\"ok\":true,\"id\":\"" + id + "\"}";
    }
    if (name == "tr808") {
        return api_tr808_action(app, kv);
    }
    // open_<type> for every window that needs only its bounds (window_type_registry.cpp).
    if (name.compare(0, 5, "open_") == 0) {
        const WindowTypeSpec* spec = find_window_type_by_name(name == "open_apps" ? "app_launcher" : name.substr(5));
        if (spec && spec->create) {
            // A type with arguments of its own gets them; the rest open at their own size.
            const char* err = spec->open(app, spec->spawn ? kv : std::map<std::string, std::string>{});
            return err ? err : "ok";
        }
    }
    if (name == "open_gradient") {
        auto it = kv.find("kind");
        std::string kind = (it != kv.end()) ? it->second : "";
        api_spawn_gradient(app, kind, nullptr);
        return "ok";
    }
    if (name == "open_backrooms_tv") {
        // Parse optional channel params from kv
        auto theme_it = kv.find("theme");
        auto turns_it = kv.find("turns");
        auto primers_it = kv.find("primers");
        auto model_it = kv.find("model");
        if (theme_it != kv.end()) {
            BackroomsChannel ch;
            ch.theme = theme_it->second;
            if (turns_it != kv.end()) ch.turns = std::atoi(turns_it->second.c_str());
            if (primers_it != kv.end()) ch.primers = primers_it->second;
            if (model_it != kv.end()) ch.model = model_it->second;
            if (ch.turns < 1) ch.turns = 1;
            api_spawn_backrooms_tv(app, nullptr, &ch);
        } else {
            // No theme — show dialog (menu path)
            api_spawn_backrooms_tv(app, nullptr);
        }
        return "ok";
    }
    if (name == "open_browser") {
        api_spawn_browser(app, nullptr);
        return "ok";
    }
    if (name == "open_figlet_text") {
        auto ti = kv.find("text");
        auto fi = kv.find("font");
        std::string text = (ti != kv.end()) ? ti->second : "Hello";
        std::string font = (fi != kv.end()) ? fi->second : "standard";
        bool shadowless = kv.count("shadow") && kv.at("shadow") == "false";
        if (kv.count("x") && kv.count("y")) {
            int x = std::atoi(kv.at("x").c_str());
            int y = std::atoi(kv.at("y").c_str());
            api_spawn_figlet_text_at(app, text, font, x, y, false, shadowless);
        } else {
            api_spawn_figlet_text(app, nullptr, text, font, false, shadowless);
        }
        return "ok";
    }
    if (name == "open_text_editor") {
        auto ti = kv.find("title");
        std::string title = (ti != kv.end()) ? ti->second : "Untitled";
        api_spawn_text_editor(app, nullptr, title);
        return "ok";
    }
    if (name == "open_wibwob") {
        api_spawn_wibwob(app, nullptr);
        return "ok";
    }
    if (name == "gallery_list") {
        auto it = kv.find("tab");
        std::string tab = (it != kv.end()) ? it->second : "";
        return api_gallery_list(app, tab);
    }
    if (name == "open_primer") {
        auto it = kv.find("path");
        if (it == kv.end() || it->second.empty())
            return "err missing path";
        // Resolve relative names against primer directory
        std::string path = it->second;
        if (path.find('/') == std::string::npos && path.find('\\') == std::string::npos) {
            // Bare filename — prepend primer dir
            extern std::string findPrimerDir();  // defined in wwdos_app.cpp
            path = findPrimerDir() + "/" + path;
        }
        // Validate file exists
        struct stat st;
        if (stat(path.c_str(), &st) != 0)
            return "err file not found: " + path;
        // Display mode flags
        auto fi = kv.find("frameless");
        auto si = kv.find("shadowless");
        auto ti = kv.find("title");
        bool frameless  = (fi != kv.end() && (fi->second == "1" || fi->second == "true"));
        bool shadowless = (si != kv.end() && (si->second == "1" || si->second == "true"));
        std::string title = (ti != kv.end()) ? ti->second : "";

        // Optional explicit placement: x, y (top-left), w, h (outer incl. frame)
        auto xi = kv.find("x"), yi = kv.find("y");
        auto wi = kv.find("w"), hi = kv.find("h");
        (void)api_take_last_registered_window_id(app);
        if (xi != kv.end() && yi != kv.end() && wi != kv.end() && hi != kv.end()) {
            int x = std::atoi(xi->second.c_str());
            int y = std::atoi(yi->second.c_str());
            int w = std::atoi(wi->second.c_str());
            int h = std::atoi(hi->second.c_str());
            TRect bounds(x, y, x + w, y + h);
            api_open_animation_path(app, path, &bounds, frameless, shadowless, title);
        } else {
            api_open_animation_path(app, path, nullptr, frameless, shadowless, title);
        }
        std::string newId = api_take_last_registered_window_id(app);
        // Optional colour (blue|cyan|grey|black|magenta|red|green|brown) and ink (0-15).
        auto ci = kv.find("colour"), ii = kv.find("ink");
        if ((ci != kv.end() && !ci->second.empty()) || (ii != kv.end() && !ii->second.empty())) {
            if (!newId.empty()) {
                std::string r = api_window_colour(app, newId, ci != kv.end() ? ci->second : "",
                                                  ii != kv.end() ? ii->second : "");
                if (r.rfind("err", 0) == 0) return r;
            }
        }
        // want_id=1: answer with the new window's id (batch callers name windows by it).
        auto wi2 = kv.find("want_id");
        if (wi2 != kv.end() && wi2->second == "1")
            return "{\"ok\":true,\"id\":\"" + newId + "\"}";
        return "ok";
    }
    if (name == "window_colour") {
        auto it = kv.find("id");
        if (it == kv.end() || it->second.empty())
            return "err missing id";
        auto ci = kv.find("colour"), ii = kv.find("ink");
        return api_window_colour(app, it->second, ci != kv.end() ? ci->second : "",
                                 ii != kv.end() ? ii->second : "");
    }
    if (name == "open_terminal") {
        auto ei = kv.find("exec"), ti = kv.find("title"), hi2 = kv.find("hold");
        auto xi = kv.find("x"), yi = kv.find("y"), wi = kv.find("w"), hi = kv.find("h");
        bool hasBounds = xi != kv.end() && yi != kv.end() && wi != kv.end() && hi != kv.end();
        bool extended = hasBounds || (ei != kv.end() && !ei->second.empty())
                     || (ti != kv.end() && !ti->second.empty());
        if (!extended) {
            api_spawn_terminal(app, nullptr);
            return "ok";
        }
        TRect bounds;
        if (hasBounds) {
            int x = std::atoi(xi->second.c_str()), y = std::atoi(yi->second.c_str());
            bounds = TRect(x, y, x + std::atoi(wi->second.c_str()), y + std::atoi(hi->second.c_str()));
        }
        bool hold = hi2 != kv.end() && (hi2->second == "1" || hi2->second == "true");
        return api_spawn_terminal_exec(app, hasBounds ? &bounds : nullptr,
                                       ei != kv.end() ? ei->second : "",
                                       ti != kv.end() ? ti->second : "", hold);
    }
    if (name == "open_rex") {
        // A live Rex terminal as a desk window: a terminal running tools/rex/rex_mirror.py (docs/rex.md).
        auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
        std::string block = get("block"), session = get("session");
        if (block.empty()) return "err open_rex needs block=<id or label> (rex block ls)";
        auto q = [](const std::string& v) {   // one shell word
            std::string o = "'";
            for (char c : v) { if (c == '\'') o += "'\\''"; else o += c; }
            return o + "'";
        };
        std::string exec = "python3 tools/rex/rex_mirror.py " + q(block);
        if (!session.empty()) exec += " -s " + q(session);
        if (get("fit") == "1") exec += " --fit";
        int x = kv.count("x") ? std::atoi(get("x").c_str()) : 2, y = kv.count("y") ? std::atoi(get("y").c_str()) : 1;
        int w = kv.count("w") ? std::atoi(get("w").c_str()) : 82, h = kv.count("h") ? std::atoi(get("h").c_str()) : 26;
        TRect bounds(x, y, x + w, y + h);
        std::string title = get("title");
        if (title.empty()) title = "Rex: " + block + (session.empty() ? std::string() : " in " + session);
        return api_spawn_terminal_exec(app, &bounds, exec, title, true);
    }
    if (name == "terminal_write") {
        auto it = kv.find("text");
        if (it == kv.end() || it->second.empty())
            return "err missing text";
        auto wid = kv.find("window_id");
        std::string window_id = (wid != kv.end()) ? wid->second : "";
        return api_terminal_write(app, it->second, window_id);
    }
    if (name == "terminal_read") {
        auto wid = kv.find("window_id");
        std::string window_id = (wid != kv.end()) ? wid->second : "";
        return api_terminal_read(app, window_id);
    }
    if (name == "chat_receive") {
        auto itSender = kv.find("sender");
        auto itText = kv.find("text");
        if (itText == kv.end() || itText->second.empty())
            return "err missing text";
        std::string sender = (itSender != kv.end()) ? itSender->second : "remote";
        return api_chat_receive(app, sender, itText->second);
    }
    if (name == "get_chat_history") {
        return api_get_chat_history(app);
    }
    if (name == "wibwob_ask") {
        auto itText = kv.find("text");
        if (itText == kv.end() || itText->second.empty())
            return "err missing text";
        return api_wibwob_ask(app, itText->second);
    }
    if (name == "paint_cell") {
        auto id_it = kv.find("id");
        auto x_it = kv.find("x"); auto y_it = kv.find("y");
        if (id_it == kv.end() || x_it == kv.end() || y_it == kv.end())
            return "err missing id/x/y";
        auto fg_it = kv.find("fg"); auto bg_it = kv.find("bg");
        uint8_t fg = fg_it != kv.end() ? std::atoi(fg_it->second.c_str()) : 15;
        uint8_t bg = bg_it != kv.end() ? std::atoi(bg_it->second.c_str()) : 0;
        return api_paint_cell(app, id_it->second, std::atoi(x_it->second.c_str()), std::atoi(y_it->second.c_str()), fg, bg);
    }
    if (name == "paint_text") {
        auto id_it = kv.find("id");
        auto x_it = kv.find("x"); auto y_it = kv.find("y");
        auto text_it = kv.find("text");
        if (id_it == kv.end() || x_it == kv.end() || y_it == kv.end() || text_it == kv.end())
            return "err missing id/x/y/text";
        auto fg_it = kv.find("fg"); auto bg_it = kv.find("bg");
        uint8_t fg = fg_it != kv.end() ? std::atoi(fg_it->second.c_str()) : 15;
        uint8_t bg = bg_it != kv.end() ? std::atoi(bg_it->second.c_str()) : 0;
        return api_paint_text(app, id_it->second, std::atoi(x_it->second.c_str()), std::atoi(y_it->second.c_str()), text_it->second, fg, bg);
    }
    if (name == "paint_grid") {
        auto id_it = kv.find("id");
        auto x_it = kv.find("x"); auto y_it = kv.find("y");
        auto w_it = kv.find("w"); auto h_it = kv.find("h");
        auto c_it = kv.find("chars"); auto a_it = kv.find("attrs");
        if (id_it == kv.end() || x_it == kv.end() || y_it == kv.end() || w_it == kv.end() || h_it == kv.end()
            || c_it == kv.end() || a_it == kv.end())
            return "err missing id/x/y/w/h/chars/attrs";
        auto unb64 = [](const std::string& v) {
            return ww::base64Decode(v.rfind("base64:", 0) == 0 ? v.substr(7) : v);
        };
        return api_paint_grid(app, id_it->second, std::atoi(x_it->second.c_str()), std::atoi(y_it->second.c_str()),
                              std::atoi(w_it->second.c_str()), std::atoi(h_it->second.c_str()),
                              unb64(c_it->second), unb64(a_it->second));
    }
    if (name == "paint_line") {
        auto id_it = kv.find("id");
        auto x0_it = kv.find("x0"); auto y0_it = kv.find("y0");
        auto x1_it = kv.find("x1"); auto y1_it = kv.find("y1");
        if (id_it == kv.end() || x0_it == kv.end() || y0_it == kv.end() || x1_it == kv.end() || y1_it == kv.end())
            return "err missing id/x0/y0/x1/y1";
        auto erase_it = kv.find("erase");
        bool erase = (erase_it != kv.end() && erase_it->second == "1");
        return api_paint_line(app, id_it->second, std::atoi(x0_it->second.c_str()), std::atoi(y0_it->second.c_str()), std::atoi(x1_it->second.c_str()), std::atoi(y1_it->second.c_str()), erase);
    }
    if (name == "paint_rect") {
        auto id_it = kv.find("id");
        auto x0_it = kv.find("x0"); auto y0_it = kv.find("y0");
        auto x1_it = kv.find("x1"); auto y1_it = kv.find("y1");
        if (id_it == kv.end() || x0_it == kv.end() || y0_it == kv.end() || x1_it == kv.end() || y1_it == kv.end())
            return "err missing id/x0/y0/x1/y1";
        auto erase_it = kv.find("erase");
        bool erase = (erase_it != kv.end() && erase_it->second == "1");
        return api_paint_rect(app, id_it->second, std::atoi(x0_it->second.c_str()), std::atoi(y0_it->second.c_str()), std::atoi(x1_it->second.c_str()), std::atoi(y1_it->second.c_str()), erase);
    }
    if (name == "paint_clear") {
        auto id_it = kv.find("id");
        if (id_it == kv.end()) return "err missing id";
        return api_paint_clear(app, id_it->second);
    }
    if (name == "paint_export") {
        auto id_it = kv.find("id");
        if (id_it == kv.end()) return "err missing id";
        return api_paint_export(app, id_it->second);
    }
    if (name == "paint_save") {
        auto id_it = kv.find("id");
        auto path_it = kv.find("path");
        if (id_it == kv.end()) return "err missing id";
        if (path_it == kv.end()) return "err missing path";
        return api_paint_save(app, id_it->second, path_it->second);
    }
    if (name == "paint_load") {
        auto id_it = kv.find("id");
        auto path_it = kv.find("path");
        if (id_it == kv.end()) return "err missing id";
        if (path_it == kv.end()) return "err missing path";
        return api_paint_load(app, id_it->second, path_it->second);
    }
    if (name == "open_paint_file") {
        auto path_it = kv.find("path");
        if (path_it == kv.end()) return "err missing path";
        api_spawn_paint_with_file(app, path_it->second);
        return "ok";
    }
    if (name == "paint_stamp_figlet") {
        auto id_it = kv.find("id");
        auto text_it = kv.find("text");
        if (id_it == kv.end()) return "err missing id";
        if (text_it == kv.end()) return "err missing text";
        std::string font = kv.count("font") ? kv.at("font") : "standard";
        int x = kv.count("x") ? std::atoi(kv.at("x").c_str()) : 0;
        int y = kv.count("y") ? std::atoi(kv.at("y").c_str()) : 0;
        uint8_t fg = kv.count("fg") ? (uint8_t)std::atoi(kv.at("fg").c_str()) : 15;
        uint8_t bg = kv.count("bg") ? (uint8_t)std::atoi(kv.at("bg").c_str()) : 0;
        return api_paint_stamp_figlet(app, id_it->second, text_it->second, font, x, y, fg, bg);
    }
    if (name == "list_figlet_fonts") {
        return api_list_figlet_fonts();
    }
    if (name == "preview_figlet") {
        auto text_it = kv.find("text");
        if (text_it == kv.end()) return "err missing text";
        std::string font = kv.count("font") ? kv.at("font") : "standard";
        int width = kv.count("width") ? std::atoi(kv.at("width").c_str()) : 80;
        bool info = kv.count("info") && kv.at("info") == "true";
        std::string rendered = api_preview_figlet(text_it->second, font, width);
        if (!info) return rendered;
        // Return JSON with render metadata
        int totalLines = 0, maxW = 0;
        size_t pos = 0;
        while (pos < rendered.size()) {
            size_t nl = rendered.find('\n', pos);
            if (nl == std::string::npos) nl = rendered.size();
            int len = static_cast<int>(nl - pos);
            if (len > maxW) maxW = len;
            ++totalLines;
            pos = nl + 1;
        }
        int fh = figlet::fontHeight(font);
        int rows = (fh > 0 && totalLines > 0) ? (totalLines / fh) : 1;
        bool wrapped = rows > 1;
        std::ostringstream os;
        os << "{\"text\":\"" << text_it->second << "\""
           << ",\"font\":\"" << font << "\""
           << ",\"font_height\":" << fh
           << ",\"total_lines\":" << totalLines
           << ",\"max_width\":" << maxW
           << ",\"rows\":" << rows
           << ",\"wrapped\":" << (wrapped ? "true" : "false")
           << ",\"window_width\":" << (maxW + 6)
           << ",\"window_height\":" << ((fh > 0 ? fh : totalLines) + 3)
           << "}";
        return os.str();
    }
    if (sun::isCommand(name)) return sun::command(name, kv);
    if (carry::isCommand(name)) return carry::command(name, kv);
    if (dive::isCommand(name)) return dive::command(name, kv);
    if (still::isCommand(name)) return still::command(name, kv);
    if (wild::isCommand(name)) return wild::command(name, kv);
    if (when::isCommand(name)) return when::command(name, kv);
    if (name == "sprite" || name == "sprite_clear" || name == "sprite_state") return api_sprite_command(name, kv);
    if (name == "pan" || name == "pan_to" || name == "pan_home" || name == "pan_state") {
        auto num = [&](const char* k, int def) { auto it = kv.find(k); return it == kv.end() ? def : std::atoi(it->second.c_str()); };
        if (name == "pan") return api_pan(num("dx", 0), num("dy", 0));
        if (name == "pan_to") return api_pan_to(num("x", 0), num("y", 0));
        if (name == "pan_home") return api_pan_to(0, 0);
        return api_pan_state();
    }
    if (name == "window_text") {
        auto id_it = kv.find("id");
        if (id_it == kv.end()) return "err missing id";
        return api_window_text(app, id_it->second);
    }
    if (name.rfind("look_", 0) == 0) {
        if (name == "look_glance") return resident::cmdGlance(kv);
        if (name == "look_read") return resident::cmdRead(kv);
        if (name == "look_study") return resident::cmdStudy(kv);
        if (name == "look_changes") return resident::cmdChanges(kv);
        if (name == "look_mark") return resident::cmdMark(kv);
    }
    if (deskmosh::isCommand(name)) return deskmosh::command(name, kv);
    if (name == "desk_status") return deskstatus::command(kv);
    if (name == "rex_event") return rexsense::event(kv);
    if (name == "rex_world") return rexsense::world(kv);
    if (name == "describe") return resident::cmdDescribe(kv);
    if (name == "help") return resident::cmdHelp(kv);
    if (name == "resident_undo") return resident::cmdUndo(kv);
    if (name == "resident_mode") return resident::cmdMode(kv);
    if (name == "resident_listen") return resident::cmdListen(kv);
    if (name == "room_say") return resident::cmdRoomSay(kv);
    if (name == "room_read" || name == "room_wait") return resident::cmdRoomRead(kv);
    if (name == "resident_rehearse") return resident::cmdRehearse(kv);
    if (name == "resident_selftest") return resident::cmdSelftest(kv);
    if (name == "resident_reflexes") return resident::cmdReflexes(kv);
    if (name == "person_events" || name == "person_wait") return resident::cmdPersonEvents(kv);
    if (name == "acts") return resident::cmdActs(kv);
    if (life::owns(name)) return life::command(name, kv);
    if (name == "standing") return resident::cmdStanding(kv);
    if (name == "residents_about") return resident::cmdAbout(kv);
    if (name == "window_owner") return resident::cmdOwner(kv);
    if (name == "resident_hand") return resident::cmdHand(kv);
    if (name.rfind("resident_", 0) == 0) {
        if (name == "resident_key") return resident::cmdKey(kv);
        if (name == "resident_mouse") return resident::cmdMouse(kv);
        if (name == "resident_status") return resident::cmdStatus(kv);
        if (name == "resident_manners") return resident::cmdManners(kv);
        if (name == "resident_front") return resident::cmdFront(kv);
        if (name == "resident_press") return resident::cmdPress(kv);
        if (name == "resident_menu") return resident::cmdMenu(kv);
    }
    if (name == "inject_command") {
        auto id_it = kv.find("cmd_id");
        if (id_it == kv.end()) return "err missing cmd_id";
        int cmdId = std::atoi(id_it->second.c_str());
        TEvent ev = {};
        ev.what = evCommand;
        ev.message.command = (ushort)cmdId;
        ev.message.infoPtr = nullptr;
        TProgram::application->putEvent(ev);
        return "ok injected " + std::to_string(cmdId);
    }
    if (name == "window_shadow") {
        auto id_it = kv.find("id");
        auto on_it = kv.find("on");
        if (id_it == kv.end() || on_it == kv.end()) return "err missing id or on";
        bool on = (on_it->second == "true" || on_it->second == "1");
        return api_window_shadow(app, id_it->second, on);
    }
    if (name == "paint_bare") {
        auto id_it = kv.find("id");
        if (id_it == kv.end()) return "err missing id";
        auto on_it = kv.find("on");
        bool on = on_it == kv.end() || on_it->second == "1" || on_it->second == "true";
        return api_paint_bare(app, id_it->second, on);
    }
    if (name == "chrome_set") {
        auto p_it = kv.find("part");
        auto t_it = kv.find("text");
        if (p_it == kv.end()) return "err missing part";
        return api_chrome_set(app, p_it->second, t_it != kv.end() ? t_it->second : "");
    }
    if (name == "window_title") {
        auto id_it = kv.find("id");
        auto title_it = kv.find("title");
        if (id_it == kv.end()) return "err missing id";
        std::string title = (title_it != kv.end()) ? title_it->second : "";
        return api_window_title(app, id_it->second, title);
    }
    if (name == "desktop_preset") {
        auto it = kv.find("preset");
        if (it == kv.end()) return "err missing preset";
        return api_desktop_preset(app, it->second);
    }
    if (name == "desktop_texture") {
        auto it = kv.find("char");
        if (it == kv.end()) return "err missing char";
        return api_desktop_texture(app, it->second);
    }
    if (name == "desktop_color") {
        auto fg_it = kv.find("fg");
        auto bg_it = kv.find("bg");
        if (fg_it == kv.end() || bg_it == kv.end()) return "err missing fg or bg";
        return api_desktop_color(app, std::stoi(fg_it->second), std::stoi(bg_it->second));
    }
    if (name == "desktop_gallery") {
        auto it = kv.find("on");
        if (it == kv.end()) return "err missing on param";
        bool on = (it->second == "true" || it->second == "1");
        return api_desktop_gallery(app, on);
    }
    if (name == "desktop_get") {
        return api_desktop_get(app);
    }
    if (name == "figlet_set_text") {
        auto id_it = kv.find("id");
        auto text_it = kv.find("text");
        if (id_it == kv.end()) return "err missing id";
        if (text_it == kv.end()) return "err missing text";
        return api_figlet_set_text(app, id_it->second, text_it->second);
    }
    if (name == "figlet_set_font") {
        auto id_it = kv.find("id");
        auto font_it = kv.find("font");
        if (id_it == kv.end()) return "err missing id";
        if (font_it == kv.end()) return "err missing font";
        return api_figlet_set_font(app, id_it->second, font_it->second);
    }
    if (name == "figlet_set_color") {
        auto id_it = kv.find("id");
        auto fg_it = kv.find("fg");
        auto bg_it = kv.find("bg");
        if (id_it == kv.end()) return "err missing id";
        return api_figlet_set_color(app, id_it->second,
            (fg_it != kv.end()) ? fg_it->second : "",
            (bg_it != kv.end()) ? bg_it->second : "");
    }
    if (name == "figlet_list_fonts") {
        return api_figlet_list_fonts();
    }
    // ── Window management ────────────────────────────────────────────
    if (name == "move_window") {
        auto id = kv.find("id");
        auto xi = kv.find("x");
        auto yi = kv.find("y");
        if (id == kv.end()) return "err missing id";
        if (xi == kv.end() || yi == kv.end()) return "err missing x or y";
        return api_move_window(app, id->second, std::stoi(xi->second), std::stoi(yi->second));
    }
    if (name == "scroll_window") {
        auto value = [&](const char* key) { auto it = kv.find(key); return it == kv.end() ? std::string() : it->second; };
        if (value("id").empty()) return "err missing id";
        return api_scroll_window(app, value("id"), value("to"), value("by"));
    }
    if (name == "resize_window") {
        auto id = kv.find("id");
        auto wi = kv.find("w");
        auto hi = kv.find("h");
        if (id == kv.end()) return "err missing id";
        if (wi == kv.end() || hi == kv.end()) return "err missing w or h";
        return api_resize_window(app, id->second, std::stoi(wi->second), std::stoi(hi->second));
    }
    if (name == "focus_window") {
        auto id = kv.find("id");
        if (id == kv.end()) return "err missing id";
        return api_focus_window(app, id->second);
    }
    if (name == "raise_window") {
        auto it = kv.find("id");
        if (it == kv.end()) return "err missing id";
        return api_raise_window(app, it->second);
    }
    if (name == "lower_window") {
        auto it = kv.find("id");
        if (it == kv.end()) return "err missing id";
        return api_lower_window(app, it->second);
    }
    if (name == "close_window") {
        auto id = kv.find("id");
        if (id == kv.end()) return "err missing id";
        return api_close_window(app, id->second);
    }
    return "err unknown command";
}
