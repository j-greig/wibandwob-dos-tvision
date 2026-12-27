// What got in somebody's way, counted. Kept in WWDOS_HOME/MOANS, one a line: how often, when last, what kind, about, words.
//
//   moan words= [about=]      say so
//   moans                     the ones that come most often first
//
// The desk adds its own: a command it refused, and a word it was given and did not read.
#include "moan.h"

#include "command_params.h"
#include "command_registry.h"
#include "core/json_utils.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "resident_life.h"
#include "shelf.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <sstream>

namespace {

using KV = std::map<std::string, std::string>;
struct Moan { int times; long long last; std::string kind, about, words; };
const size_t kMost = 300;

std::vector<Moan> g_all;
bool g_read = false, g_changed = false;
double g_wrote = 0;

std::string file() { return life::home() + "/MOANS"; }
std::string oneLine(std::string s, size_t most) {
    for (char& c : s) if ((unsigned char) c < 0x20) c = ' ';
    if (s.size() > most) { s.resize(most); while (!s.empty() && ((unsigned char) s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty() && (unsigned char) s.back() >= 0xC0) s.pop_back(); }
    return s;
}

void readAll() {
    if (g_read) return;
    g_read = true;
    std::ifstream in(file());
    for (std::string line; std::getline(in, line) && g_all.size() < kMost;) {
        std::istringstream cols(line);
        std::string times, last;
        Moan m;
        if (std::getline(cols, times, '\t') && std::getline(cols, last, '\t') && std::getline(cols, m.kind, '\t') && std::getline(cols, m.about, '\t') && std::getline(cols, m.words)) {
            m.times = std::atoi(times.c_str());
            m.last = std::atoll(last.c_str());
            g_all.push_back(m);
        }
    }
}
void writeAll() {
    if (!g_changed) return;
    std::string s;
    for (const auto& m : g_all) s += std::to_string(m.times) + "\t" + std::to_string(m.last) + "\t" + m.kind + "\t" + m.about + "\t" + m.words + "\n";
    ww::writeWhole(file(), s);
    g_changed = false;
    g_wrote = ww::deskMillis();
}

void count(const std::string& kind, const std::string& about, const std::string& words) {
    readAll();
    g_changed = true;
    const long long now = (long long) std::time(nullptr);       // a record that is kept: not the desk's own clock
    for (auto& m : g_all) if (m.kind == kind && m.about == about && m.words == words) { ++m.times; m.last = now; return; }
    if (g_all.size() >= kMost)                  // the rarest, then the oldest, makes room
        g_all.erase(std::min_element(g_all.begin(), g_all.end(), [](const Moan& a, const Moan& b) { return a.times != b.times ? a.times < b.times : a.last < b.last; }));
    g_all.push_back({1, now, kind, about, words});
}

bool plain(const std::string& key) {            // a name, and not a piece of somebody's text
    return !key.empty() && key.size() <= 16 && std::all_of(key.begin(), key.end(), [](unsigned char c) { return std::islower(c) || std::isdigit(c) || c == '_'; });
}
bool known(const std::string& name, std::string& says) {
    for (const auto& c : get_command_capabilities()) if (name == c.name) { says = c.description; return true; }
    return false;
}

std::string exec(TWwdosApp&, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "moan") {
        if (p.str("words").empty()) return "err missing words";
        count("said", oneLine(p.str("about", "-"), 40), oneLine(p.str("words"), 400));
        return "ok";
    }
    if (name != "moans") { *handled = false; return ""; }
    readAll();
    std::vector<Moan> all = g_all;
    std::stable_sort(all.begin(), all.end(), [](const Moan& a, const Moan& b) { return a.times > b.times; });
    std::string s = "{\"moans\":[";
    for (const auto& m : all) {
        if (s.back() != '[') s += ",";
        s += "{\"times\":" + std::to_string(m.times) + ",\"kind\":" + json_quote(m.kind) + ",\"about\":" + json_quote(m.about) + ",\"words\":" + json_quote(m.words) + "}";
    }
    return s + "]}";
}

// Whether a description names this word as one to give: `days=` or `days`, but not the days in `skip=days`, nor in `holidays`.
bool names(const std::string& says, const std::string& word) {
    const auto letter = [](char c) { return std::isalnum((unsigned char) c) || c == '_'; };
    for (size_t at = 0; (at = says.find(word, at)) != std::string::npos; at += word.size()) {
        const char before = at ? says[at - 1] : ' ', after = at + word.size() < says.size() ? says[at + word.size()] : ' ';
        if (!letter(before) && before != '=' && !letter(after)) return true;
    }
    return false;
}

}  // namespace

namespace ww {

std::string moanAbout(const std::string& name, const KV& kv, const std::string& answer) {
    std::string says;
    const bool is = known(name, says);
    if (name == "moan" || name == "moans") return "";
    if (answer.compare(0, 3, "err") == 0 || answer.compare(0, 8, "{\"error\"") == 0) {
        std::string why = answer.substr(0, answer.find('\n'));
        for (const auto& v : kv) {              // what they wrote is theirs
            if (v.second.size() < 2) continue;
            for (size_t at; (at = why.find(v.second)) != std::string::npos;) why.replace(at, v.second.size(), "*");
        }
        // The name of a command nobody has is kept only when it looks like one: that is the wish for it.
        count("refused", is || plain(name) || name.compare(0, 5, "open_") == 0 ? oneLine(name, 40) : "?", oneLine(why, 200));
        return "";
    }
    std::string unread;
    for (const auto& v : kv) if (plain(v.first) && Params::noNumber(v.first)) {
        count("not a number", oneLine(name, 40), v.first + "=");
        unread += (unread.empty() ? "" : ",") + v.first + "= is not a number";
    }
    // A word it did not read through Params, and that is not in what it says of itself.
    const bool made = name == "create_window";
    if (!is && !made) return unread;
    if (made && kv.count("type")) { std::string more; if (known("open_" + kv.at("type"), more)) says += " " + more; }
    for (const auto& v : kv) {
        if (!plain(v.first) || Params::wasRead(v.first)) continue;
        if (v.first == "actor" || v.first == "source" || v.first == "may" || v.first == "id" || v.first == "name" || v.first == "heard_from" || v.first == "midi") continue;      // the last two the desk adds itself
        if (names(says, v.first)) continue;      // it is in what the command says of itself
        count("not read", oneLine(name, 40), v.first + "=");
        unread += (unread.empty() ? "" : ",") + v.first;
    }
    return unread;
}

}  // namespace ww

WW_DESK_FEATURE(moan) {
    f.commands = {
        {"moan", "Say what got in your way on this desk: words=, about= the command or window. What is moaned about most is mended first", false},
        {"moans", "What got in people's way, most often first: what they said, what the desk refused, and words a command was given and did not read", false},
    };
    f.exec = exec;
    f.says = [](const std::string& name, const KV&) { return name == "moan" ? name : std::string(); };
    f.tick = [](TWwdosApp&) { if (g_changed && ww::deskMillis() - g_wrote > 5000) writeAll(); };
    f.stop = [](TWwdosApp&) { writeAll(); };
}
