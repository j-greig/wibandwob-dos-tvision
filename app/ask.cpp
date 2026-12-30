// A sentence becomes a program becomes windows: ask.h, docs/ask.md.
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TWindow
#include "ask.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

#include "app_api.h"
#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "describe.h"
#include "finder.h"
#include "nano/model.h"
#include "window_type_registry.h"
#include "core/words.h"

namespace ask {
namespace {

using KV = std::map<std::string, std::string>;
using nano::Words;
std::string num(int n) { return std::to_string(n); }
using core::lower;
std::string join(const Words& w) { std::string out; for (const auto& s : w) out += (out.empty() ? "" : " ") + s; return out; }

// The model writes words and marks apart: "hello , world ." reads "hello, world." again.
std::string readable(std::string s) {
    for (const char* p : {" ,", " .", " !", " ?", " :", " ;", " '", " )", " %"}) for (size_t i; (i = s.find(p)) != std::string::npos;) s.erase(i, 1);
    for (const char* p : {"' ", "( ", "# "}) for (size_t i; (i = s.find(p)) != std::string::npos;) s.erase(i + 1, 1);
    return s;
}

// A program a word at a time.
struct Reader {
    const Words& w;
    size_t i = 0;
    std::string next() { return i < w.size() ? w[i++] : ""; }
    std::string peek() const { return i < w.size() ? w[i] : ";"; }
    bool more() const { return peek() != ";"; }
    std::string quoted() {                                // " words / words " as lines
        std::string out, line;
        next();
        while (i < w.size() && peek() != "\"") {
            const std::string t = next();
            if (t == "/") { out += line + "\n"; line.clear(); }
            else line += (line.empty() ? "" : " ") + t;
        }
        next();
        return readable(out + line);
    }
};

// ---------------------------------------------------------------- doing it

struct Stop { std::string why; };

class Doer {
public:
    Doer(TWwdosApp& app, const resident::Who& who) : app(app), who(who) {}
    std::vector<std::string> opened;
    std::string note;                                     // what is not as it was asked, though it was done

    void step(Reader& r) {
        const std::string verb = r.next();
        if (verb == "open" || verb == "picture" || verb == "primer" || verb == "app") open(verb, r);
        else if (verb == "find") { const std::string v = r.next(); vars[v] = one(r); }
        else if (verb == "write" || verb == "replace") { const auto id = editor(r); send(id, r.quoted(), verb == "write" ? "append" : "replace"); }
        else if (verb == "figlet") { const auto id = editor(r); const auto text = r.quoted(); run("send_figlet", {{"id", id}, {"text", text}, {"font", r.next()}}); }
        else if (verb == "reverse") { const auto id = editor(r); auto l = lines(id); std::reverse(l.begin(), l.end()); write(id, l); }
        else if (verb == "copy") { const auto from = editor(r), to = editor(r); write(to, lines(from)); }
        else if (verb == "close") { for (const auto& id : some(r)) run("close_window", {{"id", id}}); }
        else if (verb == "keep") { const auto kept = some(r); for (const auto& id : all()) if (!std::count(kept.begin(), kept.end(), id)) run("close_window", {{"id", id}}); }
        else if (verb == "focus") run("focus_window", {{"id", one(r)}});
        else if (verb == "tile" || verb == "cascade") run(verb, {});
        else if (verb == "layout") layout(r);
        else if (verb == "fill" || verb == "put") place(r, verb == "fill");
        else if (verb == "size" || verb == "move") adjust(r, verb == "size");
        else if (verb == "grow" || verb == "shrink") grow(r, verb == "grow");
        else if (verb == "search") run("open_find", {{"text", r.quoted()}});
        else if (verb == "post") run("board_post", {{"text", r.quoted()}, {"by", who.actor}});
        else if (verb == "say") run("say", {{"text", r.quoted()}});
        else if (verb == "send") { const auto text = r.quoted(); run("thing_make", {{"kind", "note"}, {"text", text}, {"to", r.next()}}); }
        else if (verb == "later") later(r);
        else if (verb == "record") run("tape", {{"action", r.next()}});
        else if (verb == "weather") run("weather", {{"action", r.next()}});
        else if (verb == "undo") run("desk_undo", {});
        else throw Stop{verb + " is not something this desk knows"};
    }

    void settle() { if (!moves.empty()) { const std::string m = moves; moves.clear(); run("move_many", {{"moves", m}}); } }   // everything one statement moves is one step to undo

private:
    std::string run(const std::string& name, const KV& kv) {
        const std::string a = ww::deskRunAs(app, name, kv, who);
        if (a.rfind("err", 0) == 0) throw Stop{a.size() > 4 ? a.substr(4) : name + " did not work"};
        if (a.rfind("{\"error\"", 0) == 0) throw Stop{json_string_field(a, "error")};
        return a;
    }
    // Windows, the front one first, as their ids. A box somebody typed this in is not one of them.
    std::vector<std::string> all() {
        std::vector<std::string> out;
        for (TWindow* w : ww::deskWindows()) { const auto id = ww::deskIdOf(app, w); if (!id.empty() && type(id) != "find") out.push_back(id); }
        return out;
    }
    TWindow* window(const std::string& id) { TWindow* w = ww::deskFind(app, id); if (!w) throw Stop{"that window is gone"}; return w; }
    std::string type(const std::string& id) { TWindow* w = window(id); for (const auto& s : all_window_type_specs()) if (s.is(w)) return s.type; return ""; }
    std::string title(const std::string& id) { const char* t = window(id)->getTitle(0); return lower(t ? t : ""); }
    std::vector<std::string> lines(const std::string& id) {
        std::string state, cls;
        std::vector<std::string> out;
        bool model = false;
        ww::describeWindow(window(id), state, out, model, cls);
        while (!out.empty() && out.back().find_first_not_of(" \t\r") == std::string::npos) out.pop_back();
        return out;
    }

    std::vector<std::string> some(Reader& r) {
        const std::string t = r.next();
        if (t != "[") { if (!vars.count(t)) throw Stop{"there is no " + t}; return {vars[t]}; }
        const std::string kind = r.next();
        std::vector<std::string> out;
        const auto keep = [&](bool (*fits)(const std::string&, const std::string&), const std::string& want) { for (const auto& id : all()) if (fits(title(id), want)) out.push_back(id); return !out.empty(); };
        if (kind == "title") {
            // As it is written there, else one that has it in it, else one that has every word of it.
            const std::string want = lower(r.quoted());
            keep([](const std::string& a, const std::string& b) { return a == b; }, want)
                || keep([](const std::string& a, const std::string& b) { return !b.empty() && a.find(b) != std::string::npos; }, want)
                || keep([](const std::string& a, const std::string& b) { const auto have = finder::stems(a), all = finder::stems(b); return !all.empty() && std::all_of(all.begin(), all.end(), [&](const std::string& s) { return std::count(have.begin(), have.end(), s) > 0; }); }, want);
            if (out.empty()) {                            // many have no title: "torus" is then the kind it is
                std::string kind = want;
                std::replace(kind.begin(), kind.end(), ' ', '_');
                for (const auto& id : all()) if (type(id) == kind) out.push_back(id);
            }
            if (out.empty()) missing = "no window called " + want;
        } else {
            const std::string arg = kind == "type" || kind == "narrower" || kind == "wider" ? r.next() : "";
            for (const auto& id : all()) {
                const int wide = window(id)->size.x;
                if (kind == "all" || (kind == "type" && type(id) == arg) || (kind == "narrower" && wide < std::atoi(arg.c_str())) || (kind == "wider" && wide > std::atoi(arg.c_str()))
                    || (kind == "text" && type(id) == "text_editor" && !lines(id).empty()) || ((kind == "front" || kind == "only") && out.empty())) out.push_back(id);
            }
            if (out.empty()) missing = kind == "type" ? "no " + lower(arg) + " window" : kind == "text" ? "no window with words in it" : "no such window";
        }
        r.next();                                         // ]
        return out;
    }
    std::string one(Reader& r) { const auto ids = some(r); if (ids.empty()) throw Stop{"there is " + missing}; return ids[0]; }
    std::string editor(Reader& r) { const auto id = one(r); if (type(id) != "text_editor") throw Stop{"that window does not take words"}; return id; }

    void send(const std::string& id, const std::string& text, const char* mode) { run("send_text", {{"id", id}, {"content", text}, {"mode", mode}}); }
    void write(const std::string& id, const std::vector<std::string>& l) { std::string s; for (const auto& x : l) s += (s.empty() ? "" : "\n") + x; send(id, s, "replace"); }

    void open(const std::string& verb, Reader& r) {
        const std::string v = r.next();
        std::string answer, called;
        int w = 0, h = 0;
        const std::set<std::string> before = ids();
        if (verb == "open") {
            const std::string t = r.next();
            if (r.peek() == "title") { r.next(); called = r.quoted(); }
            const WindowTypeSpec* spec = find_window_type_by_name(t);
            if (!spec) throw Stop{"this desk has no " + t};
            w = t == "text_editor" ? 60 : spec->width; h = t == "text_editor" ? 16 : spec->height;
            KV kv = {{"type", t}};
            if (!called.empty()) kv["title"] = called;
            answer = run("create_window", kv);
        } else if (verb == "app") { answer = run("new_app", {{"about", r.quoted()}}); note = json_string_field(answer, "note"); }
        else answer = run("open_primer", {{"path", picture(r.quoted())}});
        // The answer names it, or it is the one that was not there before.
        std::string id = json_string_field(answer, "id");
        for (const auto& i : ids()) if (id.empty() && !before.count(i)) id = i;
        if (id.empty()) throw Stop{"it did not open"};
        if (!called.empty() && title(id) != lower(called)) ww::deskRunAs(app, "window_title", {{"id", id}, {"title", called}}, who);
        vars[v] = id;
        if (!before.count(id)) { opened.push_back(id); slot(id, w ? w : window(id)->size.x, h ? h : window(id)->size.y); settle(); }
    }
    std::set<std::string> ids() { const auto a = all(); return {a.begin(), a.end()}; }

    // The drawing whose name has most of the words, one that is not on the desk already if there is one.
    std::string picture(const std::string& words) {
        std::string list = api_gallery_list(app, ""), best;
        const auto want = finder::stems(words);
        double most = -1;
        unsigned throwOf = (unsigned)std::hash<std::string>()(words) + (unsigned)opened.size() * 7919u;
        for (size_t p = 0; (p = list.find(".txt\"", p)) != std::string::npos; ++p) {
            const size_t a = list.rfind('"', p) + 1;
            const std::string file = list.substr(a, p + 4 - a), name = file.substr(file.rfind('/') + 1);
            const auto have = finder::stems(name.substr(0, name.size() - 4));
            double score = (double)((std::hash<std::string>()(name) ^ throwOf) % 1000) / 1e6;
            for (const auto& s : want) if (std::count(have.begin(), have.end(), s)) score += 1 - 0.02 * have.size();
            if (shown.count(name)) score -= 0.5;
            if (score > most) { most = score; best = name; }
        }
        if (best.empty()) throw Stop{"there are no drawings here"};
        if (most < 0.4 && !want.empty() && want[0] != "any") throw Stop{"no drawing of " + words + " here"};
        shown.insert(best);
        return best;
    }

    // ---- where things go. The model never does arithmetic; this does.
    TRect desk() const { return TProgram::deskTop->getExtent(); }
    void to(const std::string& id, TRect r) { moves += (moves.empty() ? "" : ";") + id + "," + num(r.a.x) + "," + num(r.a.y) + "," + num(r.b.x - r.a.x) + "," + num(r.b.y - r.a.y); }
    TRect region(const std::string& name) const {
        const int W = desk().b.x, H = desk().b.y;
        const auto has = [&](const char* s) { return name.find(s) != std::string::npos; };
        return TRect(has("right") ? W / 2 : 0, has("bottom") ? H / 2 : 0, has("left") ? W / 2 : W, has("top") ? H / 2 : H);
    }
    // Into the first space that takes it whole, smaller when there is none.
    void slot(const std::string& id, int w, int h) {
        std::vector<TRect> taken;
        for (const auto& o : all()) if (o != id) taken.push_back(window(o)->getBounds());
        const int W = desk().b.x, H = desk().b.y;
        for (int k : {6, 4, 3}) {
            const int ww = std::min(W, std::max(20, w * k / 6)), hh = std::min(H, std::max(7, h * k / 6));
            for (int y = 0; y + hh <= H; ++y) for (int x = 0; x + ww <= W; x += 2) {
                TRect r(x, y, x + ww, y + hh);
                if (std::none_of(taken.begin(), taken.end(), [&](TRect t) { t.intersect(r); return !t.isEmpty() && t.a.x < t.b.x && t.a.y < t.b.y; })) return to(id, r);
            }
        }
        to(id, ww::centred(desk(), w, h));
    }
    void layout(Reader& r) {
        TRect area = desk();
        if (r.peek() == "in") { r.next(); area = region(r.next()); }
        std::vector<std::vector<std::string>> rows(1);
        std::set<std::string> seen;
        while (r.more()) {
            if (r.peek() == "|") { r.next(); rows.emplace_back(); continue; }
            for (const auto& id : some(r)) if (seen.insert(id).second) rows.back().push_back(id);
        }
        rows.erase(std::remove_if(rows.begin(), rows.end(), [](const std::vector<std::string>& v) { return v.empty(); }), rows.end());
        if (rows.empty()) throw Stop{"there is " + (missing.empty() ? "nothing to arrange" : missing)};
        const int W = area.b.x - area.a.x, H = area.b.y - area.a.y, R = (int)rows.size();
        for (int j = 0; j < R; ++j) for (int i = 0, C = (int)rows[j].size(); i < C; ++i)
            to(rows[j][i], TRect(area.a.x + W / C * i, area.a.y + H / R * j, i + 1 < C ? area.a.x + W / C * (i + 1) : area.b.x, j + 1 < R ? area.a.y + H / R * (j + 1) : area.b.y));
    }
    void place(Reader& r, bool fill) {
        const auto which = some(r);
        const std::string where = r.next();
        if (which.empty()) throw Stop{"there is " + missing};
        const TRect g = region(where);
        const auto has = [&](const char* s) { return where.find(s) != std::string::npos; };
        for (const auto& id : which) {
            const TRect b = window(id)->getBounds();
            const int w = std::min(b.b.x - b.a.x, g.b.x - g.a.x), h = std::min(b.b.y - b.a.y, g.b.y - g.a.y);
            int x = b.a.x, y = b.a.y;                     // a side moves it along one way only
            if (has("left")) x = g.a.x; else if (has("right")) x = g.b.x - w; else if (where == "center" || where == "full") x = g.a.x + (g.b.x - g.a.x - w) / 2;
            if (has("top")) y = g.a.y; else if (has("bottom")) y = g.b.y - h; else if (where == "center" || where == "full") y = g.a.y + (g.b.y - g.a.y - h) / 2;
            x = std::max(g.a.x, std::min(x, g.b.x - w)); y = std::max(g.a.y, std::min(y, g.b.y - h));
            to(id, fill ? g : TRect(x, y, x + w, y + h));
        }
    }
    void adjust(Reader& r, bool size) {
        const auto which = some(r);
        const std::string a = r.next(), b = r.next();
        if (which.empty()) throw Stop{"there is " + missing};
        const int W = desk().b.x, H = desk().b.y;
        for (const auto& id : which) {
            const TRect o = window(id)->getBounds();
            int x = o.a.x, y = o.a.y, w = o.b.x - x, h = o.b.y - y;
            (size ? w : x) = a == "=" ? (size ? w : x) : std::atoi(a.c_str());
            (size ? h : y) = b == "=" ? (size ? h : y) : std::atoi(b.c_str());
            w = std::min(w, W); h = std::min(h, H);
            x = std::max(0, std::min(x, W - w)); y = std::max(0, std::min(y, H - h));
            to(id, TRect(x, y, x + w, y + h));
        }
    }

    // Half as big again, or two thirds, about its middle; `wide` or `tall` only that way.
    void grow(Reader& r, bool up) {
        const auto which = some(r);
        const std::string way = r.more() ? r.next() : "";
        if (which.empty()) throw Stop{"there is " + missing};
        const int W = desk().b.x, H = desk().b.y;
        const auto next = [up](int n, int least, int most) { return std::max(std::min(n, least), std::min(most, up ? std::max(n + 1, n * 3 / 2) : std::max(least, n * 2 / 3))); };
        bool changed = false;
        for (const auto& id : which) {
            const TRect o = window(id)->getBounds();
            const int w0 = o.b.x - o.a.x, h0 = o.b.y - o.a.y;
            const int w = way == "tall" ? w0 : next(w0, 20, std::max(w0, W)), h = way == "wide" ? h0 : next(h0, 7, std::max(h0, H));
            if (w == w0 && h == h0) continue;
            changed = true;
            const int x = std::max(0, std::min(o.a.x - (w - w0) / 2, W - w)), y = std::max(0, std::min(o.a.y - (h - h0) / 2, H - h));
            to(id, TRect(x, y, x + w, y + h));
        }
        if (!changed) throw Stop{std::string("it is as ") + (up ? "big as the desk" : "small as it goes")};
    }

    void later(Reader& r) {
        const std::string job = r.next();
        char at[8];
        const int h = std::atoi(r.next().c_str()) % 24, m = std::atoi(r.next().c_str()) % 60;
        std::snprintf(at, sizeof at, "%02d:%02d", h, m);
        if (job == "index") throw Stop{"nothing to do for that: F9 reads everything again whenever it is asked"};
        if (job == "apps") throw Stop{"the night shift makes the apps on its list anyway: open_night, and A adds one"};
        run("night", {{"action", "add"}, {"at", at}, {"what", job == "tests" ? "check" : "tidy"}});
    }

    TWwdosApp& app;
    const resident::Who who;
    KV vars;
    std::set<std::string> shown;
    std::string moves, missing;
};

// ---------------------------------------------------------------- a sentence, whole or in parts

// "open a clock, then put it on the left. close the rest": what stands between these is a step of its own.
Words parts(const std::string& s) {
    Words out(1);
    bool quoted = false;
    const std::string low = lower(s);
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '"') quoted = !quoted;
        size_t skip = 0;
        if (!quoted) for (const char* p : {", and then ", " and then ", ", then ", " then ", ". ", "; ", "\n"}) if (!skip && low.compare(i, std::string(p).size(), p) == 0) skip = std::string(p).size();
        if (skip) { out.emplace_back(); i += skip - 1; }
        else out.back() += s[i];
    }
    out.erase(std::remove_if(out.begin(), out.end(), [](const std::string& p) { return p.find_first_not_of(" .,;\n") == std::string::npos; }), out.end());
    return out;
}

// "make the castle bigger" is about a window that is there, never something new. The model has no word for it and
// opened a drawing of a castle, so these few plain sentences are read here.
bool resizing(const std::string& sentence, Words& step) {
    Words w;
    std::string t;
    for (char c : lower(sentence) + " ") {
        if (std::isspace((unsigned char)c) || std::strchr(",.!?\"", c)) { if (!t.empty()) w.push_back(t); t.clear(); }
        else t += c;
    }
    const auto lead = [&](std::initializer_list<const char*> ws) { for (const char* x : ws) if (!w.empty() && w.front() == x) { w.erase(w.begin()); return true; } return false; };
    const auto tail = [&](std::initializer_list<const char*> ws) { for (const char* x : ws) if (!w.empty() && w.back() == x) { w.pop_back(); return true; } return false; };
    while (lead({"please", "can", "could", "you", "now"})) {}
    while (tail({"please"})) {}
    static const std::map<std::string, std::pair<const char*, const char*>> ends = {
        {"bigger", {"grow", ""}}, {"larger", {"grow", ""}}, {"wider", {"grow", "wide"}}, {"taller", {"grow", "tall"}},
        {"smaller", {"shrink", ""}}, {"narrower", {"shrink", "wide"}}, {"shorter", {"shrink", "tall"}}};
    const char *verb = "", *way = "";
    if (lead({"make"})) {
        const auto e = w.empty() ? ends.end() : ends.find(w.back());
        if (e == ends.end()) return false;
        verb = e->second.first; way = e->second.second;
        w.pop_back();
        while (tail({"much", "bit", "a", "little", "even", "slightly", "lot"})) {}
    }
    else if (lead({"enlarge"})) verb = "grow";
    else if (lead({"shrink"})) verb = "shrink";
    else if (lead({"widen"})) { verb = "grow"; way = "wide"; }
    else return false;
    bool all = false;
    for (bool more = true; more;) { more = lead({"the", "my", "this", "that"}); if (lead({"all", "every"})) all = more = true; }
    if (tail({"window", "windows"}) && all && w.empty()) step = {verb, "[", "all", "]"};
    else if (w.empty() || (w.size() == 1 && (w[0] == "it" || w[0] == "front"))) step = {verb, "[", all ? "all" : "front", "]"};
    else if (w[0] == "everything" || w[0] == "them") step = {verb, "[", "all", "]"};
    else {
        if (w.size() > 5) return false;
        static const std::set<std::string> more = {"a", "an", "and", "that", "app", "then", "to", "by", "than", "without", "so"};      // something new, a size, or more than one thing
        for (const auto& x : w) if (more.count(x) || std::isdigit((unsigned char)x[0])) return false;
        step = {verb, "[", "title", "\""};
        step.insert(step.end(), w.begin(), w.end());
        step.insert(step.end(), {"\"", "]"});
    }
    if (*way) step.push_back(way);
    return true;
}

// ---------------------------------------------------------------- the same in words

std::string which(Reader& r, KV& names) {
    const std::string t = r.next();
    if (t != "[") return names.count(t) ? names[t] : t;
    const std::string kind = r.next();
    std::string out = kind == "all" ? "every window" : kind == "front" || kind == "only" ? "the front window" : "the window with words in it";
    if (kind == "title") out = "\"" + r.quoted() + "\"";
    else if (kind == "type") { out = r.next(); std::replace(out.begin(), out.end(), '_', ' '); out = "the " + out + " windows"; }
    else if (kind == "narrower" || kind == "wider") out = "windows " + kind + " than " + r.next();
    r.next();
    return out;
}
std::string saying(Reader& r, KV& names) {
    const std::string v = r.next();
    if (v == "open") {
        const std::string var = r.next();
        std::string t = r.next(), called;
        std::replace(t.begin(), t.end(), '_', ' ');
        if (r.peek() == "title") { r.next(); called = r.quoted(); }
        names[var] = called.empty() ? "the " + t : "\"" + called + "\"";
        return "open a " + t + (called.empty() ? "" : " called \"" + called + "\"");
    }
    if (v == "picture" || v == "primer" || v == "app") {
        const std::string var = r.next(), what = r.quoted();
        names[var] = v == "app" ? "the app" : "the drawing";
        return v == "app" ? "make an app: " + what : what == "any" ? "open a drawing" : "open a drawing of " + what;
    }
    if (v == "find") { const std::string var = r.next(); names[var] = which(r, names); return ""; }
    if (v == "write" || v == "replace") { const auto w = which(r, names); return (v == "write" ? "write \"" : "make it say \"") + r.quoted() + "\" in " + w; }
    if (v == "figlet") { const auto w = which(r, names); const auto t = r.quoted(); r.next(); return "write " + t + " in big letters in " + w; }
    if (v == "reverse") return "turn the lines of " + which(r, names) + " round";
    if (v == "copy") { const auto a = which(r, names); return "copy " + a + " into " + which(r, names); }
    if (v == "close") return "close " + which(r, names);
    if (v == "keep") return "close everything but " + which(r, names);
    if (v == "focus") return "bring " + which(r, names) + " to the front";
    if (v == "tile" || v == "cascade") return v + " the windows";
    if (v == "layout") {
        std::string where, out;
        if (r.peek() == "in") { r.next(); where = " in the " + r.next() + " half"; }
        while (r.more()) { if (r.peek() == "|") { r.next(); out += ", and under that "; continue; } out += (out.empty() || out.back() == ' ' ? "" : " beside ") + which(r, names); }
        return "put " + out + where;
    }
    if (v == "fill" || v == "put") {
        const auto w = which(r, names), where = r.next();
        const std::string there = where == "full" ? "the whole desk" : where == "center" ? "the middle" : where.size() > 6 ? "the " + where.substr(0, where[0] == 't' ? 3 : 6) + " " + where.substr(where[0] == 't' ? 3 : 6) : "the " + where;
        return (v == "fill" ? "fill " + there + " with " + w : "move " + w + " to " + there);
    }
    if (v == "size" || v == "move") { const auto w = which(r, names), a = r.next(), b = r.next(); return (v == "size" ? "make " : "move ") + w + (v == "size" ? " " : " to ") + (a == "=" ? "as it is" : a) + " by " + (b == "=" ? "as it is" : b); }
    if (v == "grow" || v == "shrink") {
        const auto w = which(r, names), way = r.more() ? r.next() : "";
        const bool up = v == "grow";
        return "make " + w + (way == "wide" ? up ? " wider" : " narrower" : way == "tall" ? up ? " taller" : " shorter" : up ? " bigger" : " smaller");
    }
    if (v == "search") return "look for " + r.quoted();
    if (v == "post") return "put \"" + r.quoted() + "\" on the board";
    if (v == "say") return "say \"" + r.quoted() + "\" aloud";
    if (v == "send") { const auto t = r.quoted(); return "send \"" + t + "\" to the desk on the " + r.next(); }
    if (v == "later") { const auto j = r.next(), h = r.next(), m = r.next(); return (j == "tidy" ? "tidy up" : j == "tests" ? "look everything over" : j) + " at " + h + ":" + (m.size() < 2 ? "0" : "") + m; }
    if (v == "record") return r.next() == "stop" ? "stop the tape" : "start a tape";
    if (v == "weather") { const auto s = r.next(); return s == "clear" ? "clear the sky" : "let it " + s; }
    return v == "undo" ? "put the windows back one step" : v;
}

// ---------------------------------------------------------------- commands

std::string planned(const std::string& text) {
    const Plan p = plan(text);
    if (p.steps.empty()) return "err ask in a sentence, such as: open two editors side by side";
    char sure[16];
    std::snprintf(sure, sizeof sure, "%.2f", p.sure);
    return "{\"program\":\"" + json_escape(p.program()) + "\",\"in_words\":\"" + json_escape(inWords(p.program())) + "\",\"sure\":" + sure + "}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    const Params p(kv);
    *handled = name == "ask" || name == "ask_plan" || name == "ask_do";
    if (!*handled) return "";
    if (name == "ask_plan") return planned(p.str("text"));
    std::string program = p.str("program");
    if (name == "ask") {
        const Plan made = plan(p.str("text"));
        if (made.steps.empty()) return "err ask in a sentence, such as: open two editors side by side";
        program = made.program();
    }
    std::vector<std::string> opened;
    std::string note;
    const std::string wrong = run(app, program, resident::currentWho(), &opened, &note);
    std::string out = "{\"ok\":" + std::string(wrong.empty() ? "true" : "false") + ",\"program\":\"" + json_escape(program) + "\",\"in_words\":\"" + json_escape(inWords(program)) + "\"";
    if (!wrong.empty()) out += ",\"stopped\":\"" + json_escape(wrong) + "\"";
    if (!note.empty()) out += ",\"note\":\"" + json_escape(note) + "\"";
    out += ",\"opened\":[";
    for (size_t i = 0; i < opened.size(); ++i) out += (i ? ",\"" : "\"") + opened[i] + "\"";
    return out + "]}";
}

}  // namespace

std::string Plan::program() const { std::string out; for (const auto& s : steps) out += (out.empty() ? "" : " ; ") + join(s); return out; }

Plan plan(const std::string& sentence) {
    Plan whole, cut;
    const auto& m = nano::builtIn();
    const Words p = parts(sentence);
    Words sized;
    bool ours = false;
    for (const auto& s : p) ours = resizing(s, sized) || ours;
    if (ours && p.size() == 1) { whole.steps = {sized}; whole.sure = 1; return whole; }
    const auto w = m.program(sentence, &whole.sure);
    if (!w.empty()) whole.steps = {w};
    // A whole that has fewer statements than the sentence has parts left something out.
    if (p.size() < 2 || p.size() > 12 || (!ours && whole.sure > 0.8 && 1 + std::count(w.begin(), w.end(), ";") >= (long)p.size())) return whole;
    cut.sure = 1;
    for (const auto& s : p) {
        double sure = 0;
        const bool size = resizing(s, sized);
        const auto one = size ? sized : m.program(s, &sure);
        if (size) sure = 1;
        if (one.empty()) return whole;
        cut.steps.push_back(one);
        cut.sure = std::min(cut.sure, sure);
    }
    return ours || cut.sure > std::min(whole.sure, 0.6) ? cut : whole;
}

bool worthOffering(const Plan& p) {
    if (p.steps.empty() || p.sure < 0.6) return false;
    for (const auto& s : p.steps) if (s[0] != "search") return true;
    return false;
}

std::string inWords(const std::string& program) {
    const Words w = nano::split(program);
    Reader r{w};
    KV names;
    std::string out;
    while (r.i < w.size()) {
        const std::string s = saying(r, names);
        while (r.more() && r.i < w.size()) r.next();
        r.next();
        if (!s.empty()) out += (out.empty() ? "" : ", then ") + s;
    }
    return out;
}

std::string run(TWwdosApp& app, const std::string& program, const resident::Who& who, std::vector<std::string>* opened, std::string* note) {
    const Words w = nano::split(program);
    // Steps of a longer request each start their own names, so each is a program of its own to the grammar.
    std::vector<Words> steps(1);
    std::set<std::string> made;
    for (size_t i = 0; i < w.size(); ++i) {
        const bool names = (w[i] == "open" || w[i] == "picture" || w[i] == "primer" || w[i] == "app" || w[i] == "find") && i + 1 < w.size() && w[i + 1] == "$a" && (i == 0 || w[i - 1] == ";");
        if (names && made.count("$a")) { if (!steps.back().empty()) steps.back().pop_back(); steps.emplace_back(); made.clear(); }
        if (names) made.insert("$a");
        steps.back().push_back(w[i]);
    }
    const auto& table = nano::builtIn().table();
    for (const auto& s : steps) {                          // grow and shrink are not in the model's table: the rest is read without them
        Words known;
        for (size_t a = 0, e; a < s.size(); a = e + 1) {
            e = (size_t)(std::find(s.begin() + (long)a, s.end(), ";") - s.begin());
            if (s[a] == "grow" || s[a] == "shrink") continue;
            if (!known.empty()) known.push_back(";");
            known.insert(known.end(), s.begin() + (long)a, s.begin() + (long)e);
        }
        const std::string bad = known.empty() && !s.empty() ? "" : nano::wrong(table, known);
        if (!bad.empty()) return bad;
    }
    std::string stopped;
    for (const auto& s : steps) {
        Doer d(app, who);
        try {
            Reader r{s};
            while (r.i < s.size()) {
                d.step(r);
                d.settle();
                if (r.more() && r.i < s.size()) return "the program is not one";
                r.next();
            }
        } catch (const Stop& e) { stopped = e.why; }
        if (note && !d.note.empty()) *note = d.note;
        if (opened) opened->insert(opened->end(), d.opened.begin(), d.opened.end());
        if (!stopped.empty()) break;
    }
    return stopped;
}

}  // namespace ask

WW_DESK_FEATURE(ask) {
    f.commands = {{"ask", "Do what a sentence says, with the small model in this program (docs/ask.md): text=\"open two editors side by side\". No key and no network", true},
                  {"ask_plan", "What ask would do with text=, as a program and in words, and how sure it is. Does nothing", true},
                  {"ask_do", "Do a program of ask's language: program='open $a life ; fill $a left' (docs/ask.md)", true}};
    f.exec = ask::exec;
}
