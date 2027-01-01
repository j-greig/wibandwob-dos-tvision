#include "command_scope.h"
#include "desk_feature.h"

#include <sstream>

namespace ww {
namespace {

struct Named { Scope scope; const char* name; const char* says; };
const Named kNamed[] = {
    {Scope::Look, "look", "read the desk: windows, text, the board, what happened"},
    {Scope::Note, "note", "leave words: a post on the board, a line in the guestbook"},
    {Scope::Desk, "desk", "open, move, fill and close windows; weather, figures and themes"},
    {Scope::Sound, "sound", "be heard: speech, the drum machine, the synth"},
    {Scope::Out, "out", "reach past the desk: programs, files, the network, a model, other desks, the rules"},
};

// Names of a scope; a name that ends in * is the start of many. The first line that fits decides, so `out` comes first.
struct Row { Scope scope; const char* names; };
const Row kRows[] = {
    {Scope::Out, "open_windows open_terminal open_rex open_backrooms_tv open_browser open_cast open_paint_file open_wibwob open_room_chat open_workspace "
                 "get_chat_history person_events get_note open_notebook open_find open_text_view open_frame_player open_ascii_image open_colour_film open_apps open_midi"},
    {Scope::Look, "get_* look_* list_* *_state describe help acts acts_history standing residents_about window_text window_types preview_figlet "
                  "gallery_list figlet_list_fonts desktop_get board_read things warm_spot hear sound voice layout_check came_back person_events "
                  "moans land_words land_check door_list screen_list terminal_status mosh_status ask_plan desk_ahead"},
    {Scope::Note, "board_post guestbook_sign leave moan"},
    {Scope::Sound, "say tr808 tb303 ms20 band synth tracker event_score open_event_score"},
    {Scope::Desk, "open_* cascade tile close_window move_window resize_window move_many focus_window raise_window lower_window scroll_window "
                  "page_set window_title window_colour window_shadow window_frame create_window new_paint_canvas send_text send_figlet paint_* figlet_set_* "
                  "pattern_mode set_theme_mode set_theme_variant reset_theme dream desktop_preset desktop_texture desktop_color desktop_gallery "
                  "pan pan_to pan_home sprite sprite_clear sun sun_* carry carry_* dive dive_* still still_* downstairs downstairs_* removals removals_* wild wild_* when_* weather garden "
                  "desk_undo desk_redo roll roll_front glide glass land_* pour_more pour_edit thing_make thing_open thing_mend thing_drop film_play warm_window scramble_pet scramble_call scramble_home new_app app_*"},
};
// What the rows above would let through and should not: a file by its path, or everybody's windows at once.
const char* const kNotSo = "paint_save paint_load paint_export wild_harvest app_send app_import app_export close_all";

bool fits(const char* names, const std::string& command) {
    std::istringstream in(names);
    for (std::string n; in >> n;) {
        if (n == command) return true;
        if (n.back() == '*' && command.compare(0, n.size() - 1, n, 0, n.size() - 1) == 0) return true;
        if (n[0] == '*' && command.size() >= n.size() - 1 && command.compare(command.size() - (n.size() - 1), std::string::npos, n, 1, std::string::npos) == 0) return true;
    }
    return false;
}

}  // namespace

const char* scopeName(Scope s) { return kNamed[(int)s].name; }
const char* scopeSays(Scope s) { return kNamed[(int)s].says; }
bool scopeNamed(const std::string& name, Scope& out) {
    for (const auto& n : kNamed) if (name == n.name) { out = n.scope; return true; }
    return false;
}

Scope scopeOf(const std::string& command, const std::map<std::string, std::string>& kv) {
    auto str = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    if (command == "exec_command") return str("name") == "exec_command" ? Scope::Out : scopeOf(str("name"), kv);
    if (command == "glide" && kv.count("line")) {   // it runs that line, so it is allowed what the line is
        std::string name;
        const auto words = ww::commandWords(kv.at("line"), name);
        return name == "glide" ? Scope::Out : scopeOf(name, words);
    }
    if (command == "desk_ahead" && kv.count("ask")) {            // it asks that again and again: only what looks and changes nothing
        std::string name;
        const auto words = ww::commandWords(kv.at("ask"), name);
        if (name == "desk_ahead" || scopeOf(name, words) != Scope::Look) return Scope::Out;
    }
    if ((command == "later" || command == "desk_ahead") && kv.count("line")) {   // the same, some time later or on a copy
        std::string name;
        const auto words = ww::commandWords(kv.at("line"), name);
        if (name == "later" || name == "desk_ahead" || !str("file").empty()) return Scope::Out;
        return scopeOf(name, words);
    }
    if (command == "find") return str("where") == "open" ? Scope::Look : Scope::Out;   // the rest of it is the person's own papers
    if (command == "create_window") return str("type").empty() ? Scope::Desk : scopeOf("open_" + str("type"), kv);
    if (command == "sound" && str("action") == "save") return Scope::Out;
    if (fits(kNotSo, command)) return Scope::Out;
    // A file is named by its path in many commands; one that is only a name stays in the desk's own shelves.
    for (const char* k : {"path", "file"}) if (str(k).find('/') != std::string::npos || str(k).find("..") != std::string::npos) return Scope::Out;
    for (const Row& r : kRows) if (fits(r.names, command)) return r.scope;
    return Scope::Out;
}

std::string refusal(const std::string& command, std::map<std::string, std::string>& kv) {
    auto may = kv.find("may");
    if (may == kv.end()) return "";
    const Scopes scopes(may->second);
    kv.erase(may);
    if (command == "find") kv["where"] = "open";              // what anybody at the desk may read, whatever was asked for
    const Scope s = command == "batch" ? Scope::Out : scopeOf(command, kv);
    if (scopes.has(s)) return "";
    return "err may: " + command + " is " + scopeName(s) + (s == Scope::Out ? ", which no pass allows" : ", and this pass allows " + scopes.words());
}

Scopes::Scopes(const std::string& words) {
    std::string w;
    for (char c : words + " ") {
        if (c != ' ' && c != ',') { w += c; continue; }
        Scope s;
        if (scopeNamed(w, s)) bits |= 1u << (int)s;
        w.clear();
    }
}
std::string Scopes::words() const {
    std::string out;
    for (const auto& n : kNamed) if (has(n.scope)) out += (out.empty() ? "" : " ") + std::string(n.name);
    return out;
}

}  // namespace ww
