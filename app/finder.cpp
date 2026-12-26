#include "finder.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>

#include "command_params.h"
#include "command_registry.h"
#include "core/file_text.h"
#include "core/json_utils.h"
#include "describe.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "resident_life.h"
#include "shelf.h"
#include "tape.h"
#include "window_type_registry.h"

namespace finder {
namespace {

using KV = std::map<std::string, std::string>;

const size_t kMostText = 200000;             // letters of one thing that are read
const long long kBigTape = 40ll << 20;       // a longer tape is known by its name alone
const char* const kAway = "ARCHIVE";

std::string q(const std::string& s) { return "\"" + json_escape(s) + "\""; }

// ---------------------------------------------------------------- reading files, once until they change

struct Kept { long long changed = 0, bytes = 0; std::string text; };
std::unordered_map<std::string, Kept> g_files;

const std::string& textOf(const std::string& path, std::string (*of)(const std::string&), long long* when) {
    static const std::string none;
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return none;
    Kept& k = g_files[path];
    if (when) *when = (long long)st.st_mtime;
    if (k.changed == (long long)st.st_mtime && k.bytes == (long long)st.st_size) return k.text;
    k.changed = (long long)st.st_mtime;
    k.bytes = (long long)st.st_size;
    k.text = of(path).substr(0, kMostText);
    return k.text;
}
std::string whole(const std::string& path) { std::string t; readFileText(path, t); return t; }
// A tape's commands and marks: the lines of the screen are most of the file and are passed over.
std::string tapeWords(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || st.st_size > kBigTape) return "";
    std::ifstream in(path);
    std::string out;
    for (std::string line; std::getline(in, line) && out.size() < kMostText;) {
        const size_t k = line.find('"');
        if (k == std::string::npos || k > 24 || (line[k + 1] != 'c' && line[k + 1] != 'm')) continue;
        const size_t b = line.find('"', k + 3);
        if (b == std::string::npos) continue;
        const std::string what = json_read_string(line, b);
        out += (line[k + 1] == 'm' ? what : json_string_field(what, "by") + " " + json_string_field(what, "name") + " " + json_string_field(what, "title") + json_string_field(what, "text")) + "\n";
    }
    return out;
}
// A saved desk: the words in it, not its numbers.
std::string deskWords(const std::string& path) {
    const std::string all = whole(path);
    std::string out;
    for (const char* key : {"title", "type", "text", "path", "called", "kept"})
        for (size_t p = 0; (p = json_find_value(all, key, p)) != std::string::npos; ++p) if (all[p] == '"') out += json_read_string(all, p) + "\n";
    return out;
}
std::vector<std::string> filesIn(const std::string& dir, std::initializer_list<const char*> endings) {
    std::vector<std::string> out;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            for (const char* end : endings) { const std::string t = end; if (n[0] != '.' && n.size() > t.size() && n.compare(n.size() - t.size(), t.size(), t) == 0) { out.push_back(n); break; } }
        }
        closedir(d);
    }
    std::sort(out.begin(), out.end());
    return out;
}
std::string encoded(const std::string& s) {
    std::string out;
    for (unsigned char c : s) { char b[4]; if (std::isalnum(c) || std::strchr("-_./", c)) out += (char)c; else { std::snprintf(b, sizeof b, "%%%02X", c); out += b; } }
    return out;
}

// ---------------------------------------------------------------- everything there is

std::vector<Doc> g_docs;

void add(Doc d) { d.key = d.kind + ":" + d.key; g_docs.push_back(std::move(d)); }
void addFile(const char* kind, const std::string& path, const std::string& title, std::string (*of)(const std::string&), const std::string& open, bool shared = false) {
    Doc d;
    d.kind = kind; d.key = path; d.title = title; d.open = open; d.shared = shared;
    d.text = textOf(path, of, &d.when);
    if (d.when) add(d);
}

void gather(TWwdosApp& app) {
    g_docs.clear();
    const std::string home = life::home();
    for (TWindow* w : ww::deskWindows()) {
        Doc d;
        const std::string id = ww::deskIdOf(app, w);
        std::string state, cls;
        std::vector<std::string> text;
        bool model = false;
        if (id.empty()) continue;
        ww::describeWindow(w, state, text, model, cls);
        const char* title = w->getTitle(0);
        std::string type;
        for (const auto& s : all_window_type_specs()) if (s.is(w)) { type = s.type; break; }
        if (type == "find") continue;
        d.kind = "window"; d.key = id; d.shared = true;
        d.title = title && *title ? title : type;
        d.text = type + "\n" + state + "\n";
        for (const auto& l : text) { d.text += l + "\n"; if (d.text.size() > kMostText) break; }
        d.when = (long long)std::time(nullptr);
        d.open = "focus_window id=" + id;
        add(d);
    }
    // The desk's own shelves, and what tidy put away from them.
    for (const bool away : {false, true}) {
        const std::string root = away ? home + "/" + kAway : home;
        for (const auto& n : filesIn(root + "/APPS", {".app"})) {
            const std::string name = n.substr(0, n.size() - 4), path = root + "/APPS/" + n;
            Doc d;
            d.kind = "app"; d.key = name; d.away = away;
            d.text = textOf(path, whole, &d.when);
            long long used = 0;
            d.text += "\n" + textOf(root + "/APPS/" + name + ".kept", whole, &used);
            d.when = std::max(d.when, used);
            const size_t e = d.text.find('\n');
            d.title = d.text.compare(0, 4, "app ") == 0 ? d.text.substr(4, e - 4) : name;
            d.open = "open_app called=" + name;
            add(d);
        }
        for (const auto& n : filesIn(root + "/TAPES", {".cast"})) {
            const std::string name = n.substr(0, n.size() - 5);
            Doc d;
            d.kind = "tape"; d.key = name; d.title = name; d.away = away;
            d.text = textOf(root + "/TAPES/" + n, tapeWords, &d.when);
            d.open = "open_tape called=" + name;
            add(d);
        }
    }
    for (const char* who : {"WIB", "WOB", "SCRAMBLE"})
        for (const auto& n : filesIn(home + "/" + who, {".TXT"})) addFile("note", home + "/" + who + "/" + n, std::string(who) + "'s " + n, whole, "open_text_view path=" + encoded(home + "/" + who + "/" + n));
    for (const char* n : {"GUESTS.TXT", "HOUSE.TXT", "HERBARIUM.TXT", "GARDEN.TXT", "LOG.TXT", "CHANGELOG.TXT"}) addFile("note", home + "/" + n, n, whole, "open_text_view path=" + encoded(home + "/" + n));
    for (const auto& n : filesIn(home + "/LEFT", {".txt", ".TXT"})) addFile("left", home + "/LEFT/" + n, n, whole, "open_text_view path=" + encoded(home + "/LEFT/" + n));
    for (const auto& n : filesIn("workspaces", {".json"})) addFile("desk", "workspaces/" + n, n.substr(0, n.size() - 5), deskWords, "open_workspace path=" + encoded("workspaces/" + n));
    for (const auto& n : filesIn("logs", {".log"})) if (n.compare(0, 5, "chat_") == 0) addFile("chat", "logs/" + n, n.substr(0, 18), whole, "open_text_view path=" + encoded("logs/" + n));
    for (const auto& n : filesIn("exports", {".txt", ".md"})) addFile("file", "exports/" + n, n, whole, "open_text_view path=" + encoded("exports/" + n));
    if (const char* dirs = std::getenv("WWDOS_FIND")) {
        std::istringstream in(dirs);
        for (std::string dir; std::getline(in, dir, ':');) if (!dir.empty()) for (const auto& n : filesIn(dir, {".txt", ".md", ".TXT"})) addFile("file", dir + "/" + n, n, whole, "open_text_view path=" + encoded(dir + "/" + n));
    }
    // The board, newest 200.
    const std::string posts = ww::deskRun(app, "board_read", {{"last", "200"}});
    for (size_t p = posts.find("\"posts\":["); p != std::string::npos && (p = posts.find("{\"", p)) != std::string::npos;) {
        const size_t next = posts.find("},{\"", p);
        const std::string one = posts.substr(p, next == std::string::npos ? next : next - p + 1);
        Doc d;
        d.kind = "post"; d.key = json_string_field(one, "id"); d.shared = true;
        d.title = json_string_field(one, "topic") + ", " + json_string_field(one, "by");
        d.text = json_string_field(one, "text");
        const size_t at = json_find_value(one, "at");
        d.when = at == std::string::npos ? 0 : std::atoll(one.c_str() + at) / 1000;
        d.open = "open_board topic=" + encoded(json_string_field(one, "topic"));
        if (!d.key.empty()) add(d);
        p = next == std::string::npos ? next : next + 2;
    }
    // What the desk can do.
    for (const auto& i : ww::featureMenuItems()) {
        Doc d;
        d.kind = "type"; d.key = i.line; d.shared = true; d.open = i.line;
        for (const char* c = i.label; *c; ++c) if (*c != '~') d.title += *c;
        const std::string name = d.open.substr(0, d.open.find(' '));
        for (const auto& c : get_command_capabilities()) if (name == c.name) d.text = c.description;
        add(d);
    }
    for (const auto& t : all_window_type_specs()) {
        if (!t.spawnable()) continue;
        Doc d;
        d.kind = "type"; d.key = t.type; d.shared = true; d.title = t.type;
        std::replace(d.title.begin(), d.title.end(), '_', ' ');
        d.open = "open_" + std::string(t.type);
        for (const auto& c : get_command_capabilities()) if (d.open == c.name) d.text = c.description;
        add(d);
    }
    for (const auto& c : get_command_capabilities()) {
        Doc d;
        d.kind = "command"; d.key = c.name; d.title = c.name; d.text = c.description; d.shared = true;
        if (d.key.compare(0, 5, "open_") != 0) add(d);
    }
}

// ---------------------------------------------------------------- what was opened, and how often

struct Use { int n = 0; long long last = 0; };
std::map<std::string, Use> g_used;
bool g_usedRead = false;
const ww::Shelf g_shelf("FIND", ".txt");

std::map<std::string, Use>& uses() {
    if (g_usedRead) return g_used;
    g_usedRead = true;
    std::string text;
    g_shelf.read("used", text);
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        std::istringstream f(line);
        Use u;
        std::string key;
        if (f >> u.n >> u.last && std::getline(f >> std::ws, key)) g_used[key] = u;
    }
    return g_used;
}

// However it was opened: from here, by a command, from a menu.
void heard(const std::string& name, const KV& kv, const resident::Who&, const std::string& resp) {
    if (resp.compare(0, 3, "err") == 0) return;
    const Params p(kv);
    if (name == "open_app" && p.has("called")) used("app:" + ww::slug(p.str("called")));
    else if (name == "open_tape" && p.has("called")) used("tape:" + ww::slug(p.str("called")));
    else if (name == "open_workspace") used("desk:" + p.str("path"));
    else if (name == "open_text_view" && p.has("path")) for (const char* k : {"note:", "left:", "chat:", "file:"}) for (const auto& d : g_docs) if (d.key == k + p.str("path")) used(d.key);
}

// ---------------------------------------------------------------- words

const std::set<std::string>& small() {
    static const std::set<std::string> s = {"a", "an", "the", "is", "are", "was", "were", "be", "i", "me", "my", "we", "it", "its", "that", "this", "those", "these", "of", "in", "on", "at", "to", "for", "from", "with",
        "and", "or", "do", "did", "does", "how", "what", "where", "when", "which", "who", "can", "you", "your", "have", "had", "has", "about", "find", "show", "open", "get", "there", "some", "any", "please", "all", "say", "said", "make", "s"};
    return s;
}
const struct { const char* word; const char* kind; } kKinds[] = {
    {"app", "app"}, {"apps", "app"}, {"tape", "tape"}, {"tapes", "tape"}, {"recording", "tape"}, {"recordings", "tape"}, {"post", "post"}, {"posts", "post"}, {"board", "post"}, {"note", "note"}, {"notes", "note"},
    {"window", "window"}, {"windows", "window"}, {"chat", "chat"}, {"chats", "chat"}, {"conversation", "chat"}, {"layout", "desk"}, {"workspace", "desk"}, {"workspaces", "desk"}, {"file", "file"}, {"files", "file"},
    {"document", "file"}, {"documents", "file"}, {"command", "command"}, {"commands", "command"}};

std::vector<std::string> wordsOf(const std::string& text) {
    std::vector<std::string> out(1);
    for (unsigned char c : text) {
        if (std::isalnum(c) || c >= 0x80) out.back() += (char)std::tolower(c);
        else if (!out.back().empty()) out.emplace_back();
    }
    if (out.back().empty()) out.pop_back();
    return out;
}

// How many letters are put in, left out, changed or swapped; more than most is most + 1.
int apart(const std::string& a, const std::string& b, int most) {
    if (std::abs((int)a.size() - (int)b.size()) > most) return most + 1;
    std::vector<int> two, one(b.size() + 1), now(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) one[j] = (int)j;
    for (size_t i = 1; i <= a.size(); ++i) {
        now[0] = (int)i;
        for (size_t j = 1; j <= b.size(); ++j) {
            now[j] = std::min({one[j] + 1, now[j - 1] + 1, one[j - 1] + (a[i - 1] != b[j - 1])});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) now[j] = std::min(now[j], two[j - 2] + 1);
        }
        two = one; one = now;
    }
    return one[b.size()];
}

long long midnight(long long now, int daysAgo) {
    std::time_t t = (std::time_t)now;
    std::tm tm = *std::localtime(&t);
    tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
    tm.tm_mday -= daysAgo;
    tm.tm_isdst = -1;
    return (long long)std::mktime(&tm);
}

struct Read { std::vector<std::string> title, text; };
std::unordered_map<std::string, std::pair<size_t, Read>> g_read;   // a document's stems, until its text changes

const Read& readDoc(const Doc& d) {
    const size_t h = std::hash<std::string>()(d.title + "\n" + d.text);
    auto& r = g_read[d.key];
    if (r.first != h || r.second.title.empty()) { r.first = h; r.second.title = stems(d.title); r.second.text = stems(d.text); }
    return r.second;
}

}  // namespace

std::string stem(const std::string& word) {
    std::string w = word;
    auto ends = [&w](const char* e) { const std::string t = e; return w.size() > t.size() + 2 && w.compare(w.size() - t.size(), t.size(), t) == 0; };
    auto cut = [&w](size_t n) { w.erase(w.size() - n); };
    if (ends("ies")) { cut(3); w += 'y'; }
    else if (ends("s") && !ends("ss") && !ends("us")) cut(1);
    if (ends("ing")) { cut(3); if (w.size() > 3 && w[w.size() - 1] == w[w.size() - 2]) cut(1); }
    else if (ends("ed")) { cut(2); if (w.size() > 3 && w[w.size() - 1] == w[w.size() - 2]) cut(1); }
    if (w.size() > 3 && w.back() == 'e') cut(1);
    return w;
}
std::vector<std::string> stems(const std::string& text) {
    std::vector<std::string> out;
    for (const auto& w : wordsOf(text)) if (!small().count(w)) out.push_back(stem(w));
    return out;
}

Question read(const std::string& asked, long long now) {
    Question a;
    std::vector<std::string> w = wordsOf(asked);
    static const char* const days[] = {"sunday", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday"};
    std::time_t t = (std::time_t)now;
    const int today = std::localtime(&t)->tm_wday;
    auto span = [&](long long from, long long to) { a.from = from; a.to = to; };
    for (size_t i = 0; i < w.size(); ++i) {
        const std::string next = i + 1 < w.size() ? w[i + 1] : "";
        bool taken = true, two = false;
        if (w[i] == "today") span(midnight(now, 0), now + 60);
        else if (w[i] == "yesterday") span(midnight(now, 1), midnight(now, 0));
        else if (w[i] == "tonight" || (w[i] == "this" && (next == "morning" || next == "evening" || next == "afternoon"))) { span(midnight(now, 0), now + 60); two = w[i] == "this"; }
        else if (w[i] == "last" && next == "night") { span(midnight(now, 1) + 17 * 3600, midnight(now, 0) + 6 * 3600); two = true; }
        else if ((w[i] == "last" || w[i] == "this") && next == "week") { span(midnight(now, 7), now + 60); two = true; }
        else if ((w[i] == "last" || w[i] == "this") && next == "month") { span(midnight(now, 31), now + 60); two = true; }
        else if (w[i] == "recent" || w[i] == "recently" || w[i] == "latest" || w[i] == "newest") span(midnight(now, 7), now + 60);
        else {
            taken = false;
            for (int d = 0; d < 7; ++d) if (w[i] == days[d]) { const int ago = (today - d + 7) % 7; span(midnight(now, ago), std::min(now + 60, midnight(now, ago - 1))); taken = true; }
            for (const auto& k : kKinds) if (!taken && w[i] == k.word) { a.kind = k.kind; taken = true; }
        }
        if (two) ++i;
        if (!taken && !small().count(w[i])) a.words.push_back(stem(w[i]));
    }
    return a;
}

std::vector<Hit> find(TWwdosApp& app, const std::string& asked, size_t most, bool sharedOnly) {
    gather(app);
    const long long now = (long long)std::time(nullptr);
    const Question ask = read(asked, now);
    const bool any = !ask.words.empty();
    // How many documents have each word, and what is near a word nobody has.
    std::vector<const Doc*> docs;
    for (const auto& d : g_docs) if (!sharedOnly || d.shared) docs.push_back(&d);
    std::unordered_map<std::string, int> in;
    double letters = 1;
    for (const Doc* d : docs) {
        const Read& r = readDoc(*d);
        std::set<std::string> seen(r.text.begin(), r.text.end());
        seen.insert(r.title.begin(), r.title.end());
        for (const auto& w : seen) ++in[w];
        letters += (double)r.text.size();
    }
    const double mean = letters / std::max<size_t>(1, docs.size());
    std::vector<std::map<std::string, double>> want;          // for each word asked, the words that will do and how well
    for (size_t i = 0; i < ask.words.size(); ++i) {
        const std::string& w = ask.words[i];
        std::map<std::string, double> will;
        if (in.count(w)) will[w] = 1;
        const int slips = w.size() >= 8 ? 2 : w.size() >= 4 ? 1 : 0;
        for (const auto& v : in) {
            if (v.first == w) continue;
            if (w.size() >= 3 && v.first.compare(0, w.size(), w) == 0) will[v.first] = i + 1 == ask.words.size() ? (in.count(w) ? 0.35 : 0.8) : 0.35;   // the last one may not be finished
            else if (!in.count(w) && slips && apart(w, v.first, slips) <= slips) will[v.first] = 0.6;
        }
        want.push_back(will);
    }
    std::vector<Hit> hits;
    for (const Doc* d : docs) {
        const Read& r = readDoc(*d);
        double score = 0;
        int found = 0;
        std::set<std::string> matched;
        for (const auto& will : want) {
            double best = 0;
            for (const auto& w : will) {
                const double n = (double)std::count(r.text.begin(), r.text.end(), w.first), title = (double)std::count(r.title.begin(), r.title.end(), w.first);
                if (n + title == 0) continue;
                const double tf = n + 3 * title, idf = std::log(1 + (docs.size() - in[w.first] + 0.5) / (in[w.first] + 0.5));
                const double s = w.second * idf * tf * 2.2 / (tf + 1.2 * (0.4 + 0.6 * r.text.size() / mean));
                if (s > best) best = s;
                matched.insert(w.first);
            }
            if (best > 0) ++found;
            score += best;
        }
        if (any && !found) continue;
        const bool lore = d->kind == "type" || d->kind == "command";
        if (!any) { if (lore || (ask.kind.empty() && !ask.from && !d->when)) continue; score = 1; }
        else score *= std::pow((double)found / want.size(), 1.5);
        if (!ask.kind.empty()) score *= d->kind == ask.kind ? 2.5 : 0.25;
        if (ask.from) { if (!d->when) continue; score *= d->when >= ask.from && d->when < ask.to && d->kind != "window" ? 1.5 : 0.1; }
        const auto u = uses().find(d->key);
        const long long touched = std::max(d->when, u == uses().end() ? 0 : u->second.last);
        if (touched) score *= 1 + 0.4 * std::exp(-(double)(now - touched) / (14 * 86400.0));
        if (u != uses().end()) score *= 1 + 0.25 * std::log(1.0 + u->second.n) * std::exp(-(double)(now - u->second.last) / (60 * 86400.0));
        if (d->kind == "command") score *= 0.3;
        if (d->kind == "type") score *= 0.8;
        if (d->away) score *= 0.7;
        if (!any && ask.kind.empty() && !ask.from) score = (double)touched;   // nothing asked: the newest first
        // The line that has the most of it.
        std::string line;
        double best = 0;
        std::istringstream lines(d->text);
        for (std::string l; std::getline(lines, l);) {
            double n = 0;
            for (const auto& s : stems(l)) if (matched.count(s)) n += 1.0 / in[s];
            if (n > best) { best = n; line = l; }
        }
        if (line.empty()) { std::istringstream first(d->text); while (std::getline(first, line) && line.find_first_not_of(" \t\r") == std::string::npos) {} }
        hits.push_back({d, score, ww::clipText(line, 160)});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    if (any && !hits.empty()) while (hits.size() > 3 && hits.back().score < hits.front().score * 0.08) hits.pop_back();
    if (hits.size() > most) hits.resize(most);
    return hits;
}

void used(const std::string& key) {
    Use& u = uses()[key];
    ++u.n;
    u.last = (long long)std::time(nullptr);
    std::string text;
    for (const auto& i : g_used) text += std::to_string(i.second.n) + " " + std::to_string(i.second.last) + " " + i.first + "\n";
    g_shelf.write("used", text);
}

// ---------------------------------------------------------------- tidying

namespace {

struct Move { std::string folder, file; };

bool rename_(const std::string& from, const std::string& to) { struct stat st; return stat(to.c_str(), &st) != 0 && std::rename(from.c_str(), to.c_str()) == 0; }

// What nobody has touched or opened for so many days. Files of one name go together.
std::vector<Move> old(int days) {
    std::vector<Move> out;
    const long long before = (long long)std::time(nullptr) - days * 86400ll;
    const std::string home = life::home();
    for (const char* folder : {"APPS", "TAPES", "FORKS"}) {
        std::map<std::string, std::pair<long long, std::vector<std::string>>> by;
        for (const auto& n : filesIn(home + "/" + folder, {".app", ".kept", ".let", ".cast", ".txt", ".json"})) {
            struct stat st;
            if (stat((home + "/" + folder + "/" + n).c_str(), &st) != 0) continue;
            auto& g = by[n.substr(0, n.find('.'))];
            g.first = std::max(g.first, (long long)st.st_mtime);
            g.second.push_back(n);
        }
        const std::string kind = std::string(folder) == "APPS" ? "app:" : std::string(folder) == "TAPES" ? "tape:" : "";
        for (const auto& g : by) {
            const auto u = uses().find(kind + g.first);
            if (std::max(g.second.first, u == uses().end() ? 0 : u->second.last) >= before) continue;
            for (const auto& f : g.second.second) out.push_back({folder, f});
        }
    }
    return out;
}

bool move(const Move& m, bool away) {
    const std::string home = life::home(), here = home + "/" + m.folder + "/", there = home + "/" + kAway + "/" + m.folder + "/";
    for (const std::string& d : {home + "/" + kAway, home + "/" + kAway + "/" + m.folder, home + "/" + m.folder}) mkdir(d.c_str(), 0755);
    return away ? rename_(here + m.file, there + m.file) : rename_(there + m.file, here + m.file);
}

std::string tidy(const Params& p) {
    const std::string action = p.str("action", "plan");
    const int days = std::max(1, p.num("days", 60));
    std::string text;
    std::vector<Move> moves;
    if (action == "back") {
        if (!g_shelf.read("tidied", text)) return "err nothing was put away";
        std::istringstream in(text);
        for (Move m; in >> m.folder >> m.file;) if (move(m, false)) moves.push_back(m);
        g_shelf.write("tidied", "");
    } else if (action == "do" || action == "plan") {
        moves = old(days);
        if (action == "do") {
            moves.erase(std::remove_if(moves.begin(), moves.end(), [](const Move& m) { return !move(m, true); }), moves.end());
            for (const auto& m : moves) text += m.folder + " " + m.file + "\n";
            if (!moves.empty()) g_shelf.write("tidied", text);
        }
    } else return "err action is plan (what it would put away), do or back";
    std::string out = "{\"action\":" + q(action) + ",\"days\":" + std::to_string(days) + ",\"files\":[";
    const char* comma = "";
    for (const auto& m : moves) { out += comma + q(m.folder + "/" + m.file); comma = ","; }
    return out + "]}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    const Params p(kv);
    if (name == "tidy") return tidy(p);
    if (name != "find") { *handled = false; return ""; }
    const std::string where = p.str("where", "all");
    if (where != "all" && where != "open") return "err where is all, or open (what anybody on the desk may read)";
    const auto hits = find(app, p.str("text"), (size_t)std::max(1, std::min(50, p.num("limit", 10))), where == "open");
    std::string out = "{\"asked\":" + q(p.str("text")) + ",\"found\":[";
    const char* comma = "";
    for (const auto& h : hits) {
        char score[24];
        std::snprintf(score, sizeof score, "%.3f", h.score);
        out += comma + ("{\"kind\":" + q(h.doc->kind)) + ",\"title\":" + q(h.doc->title) + ",\"line\":" + q(h.line) + ",\"when\":" + std::to_string(h.doc->when) + ",\"open\":" + q(h.doc->open) +
               (h.doc->away ? ",\"away\":true" : "") + ",\"score\":" + score + "}";
        comma = ",";
    }
    return out + "]}";
}

void start(TWwdosApp&) { resident::onCommandRan(heard); }

}  // namespace

std::string open(TWwdosApp& app, const Doc& d, const resident::Who& who) {
    const std::string key = d.key;
    if (d.open.empty()) return "err this one is a command: type it with what it needs";
    if (d.away)                               // it comes back to its shelf first
        for (const auto& n : filesIn(life::home() + "/" + kAway + "/" + (d.kind == "app" ? "APPS" : "TAPES"), {".app", ".kept", ".let", ".cast", ".txt"}))
            if (n.substr(0, n.find('.')) == d.key.substr(d.key.find(':') + 1)) move({d.kind == "app" ? "APPS" : "TAPES", n}, false);
    std::istringstream in(d.open);
    std::string name;
    KV kv;
    in >> name;
    for (std::string w; in >> w;) {
        const size_t eq = w.find('=');
        std::string v;
        for (size_t i = eq + 1; eq != std::string::npos && i < w.size(); ++i) if (w[i] == '%' && i + 2 < w.size()) { v += (char)std::strtol(w.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else v += w[i];
        if (eq != std::string::npos) kv[w.substr(0, eq)] = v;
    }
    const std::string r = ww::deskRunAs(app, name, kv, who);
    if (r.compare(0, 3, "err") != 0 && d.kind != "app" && d.kind != "tape" && d.kind != "desk" && d.kind != "window") used(key);   // heard() counted the others
    return r;
}

}  // namespace finder

WW_DESK_FEATURE(finder) {
    using namespace finder;
    f.commands = {
        {"find", "Find something in plain words: text=\"the list with the snail\" [limit=10 where=all|open]. Windows, apps and what is in them, tapes, posts, notes, saved desks, chats and what the desk can do; a word for a kind (app, tape, post, note) or a time (yesterday, last week) counts. open is the command that opens each one", false},
        {"tidy", "Put away apps, tapes and forks nobody used for days= (60): action=plan says which, do moves them to WWDOS_HOME/ARCHIVE, back brings the last ones back. Nothing is deleted, and find still finds them", false},
    };
    f.exec = exec;
    f.start = start;
}
