#include "desk_app.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <random>
#include <sstream>

#include "describe.h"

namespace deskapp {
namespace {

const size_t kMostText = 2000, kMostItems = 300, kMostLines = 300, kMostSource = 16000;
const int kDeepest = 40;                      // brackets inside brackets
const double kFastest = 0.1;                  // seconds

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool isName(const std::string& s) {
    if (s.empty() || s.size() > 24 || !(std::isalpha((unsigned char)s[0]) || s[0] == '_')) return false;
    for (unsigned char c : s) if (!std::isalnum(c) && c != '_') return false;
    return true;
}
// The first `what` outside quotes and braces, or npos.
size_t outside(const std::string& s, const std::string& what, size_t from = 0) {
    bool quoted = false;
    int deep = 0;
    for (size_t i = from; i < s.size(); ++i) {
        if (s[i] == '"') quoted = !quoted;
        else if (!quoted && s[i] == '{') ++deep;
        else if (!quoted && s[i] == '}') --deep;
        else if (!quoted && deep <= 0 && s.compare(i, what.size(), what) == 0) return i;
    }
    return std::string::npos;
}
std::vector<std::string> split(const std::string& s, const std::string& at) {
    std::vector<std::string> out;
    for (size_t p = 0;;) {
        const size_t e = outside(s, at, p);
        const std::string part = trim(s.substr(p, e == std::string::npos ? e : e - p));
        if (!part.empty()) out.push_back(part);
        if (e == std::string::npos) return out;
        p = e + at.size();
    }
}
std::string word(std::string& rest) {
    rest = trim(rest);
    const size_t e = rest.find_first_of(" \t");
    const std::string w = rest.substr(0, e);
    rest = e == std::string::npos ? "" : trim(rest.substr(e));
    return w;
}
double chance() {
    static std::mt19937 r{std::random_device{}()};
    return std::uniform_real_distribution<double>(0, 1)(r);
}
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
bool isTime(const std::string& f) { return f == "clock" || f == "date" || f == "day" || f == "hour" || f == "minute" || f == "second"; }

}  // namespace

// ---------------------------------------------------------------- values

bool Value::numeric() const {
    if (isNumber) return true;
    char* end = nullptr;
    const std::string t = trim(s);
    std::strtod(t.c_str(), &end);
    return !t.empty() && !*end && (std::isdigit((unsigned char)t.back()) || t.back() == '.');
}
double Value::number() const { return isNumber ? n : numeric() ? std::strtod(s.c_str(), nullptr) : 0; }
std::string Value::text() const {
    if (!isNumber) return s;
    if (!std::isfinite(n)) return "?";
    char b[40];
    if (n == std::floor(n) && std::fabs(n) < 1e15) std::snprintf(b, sizeof b, "%.0f", n);
    else std::snprintf(b, sizeof b, "%.6g", n);
    return b;
}

// ---------------------------------------------------------------- expressions

// Reads an expression and works it out as it goes. An error is kept and the rest reads as 0.
struct Reader {
    const App& app;
    const std::string& s;
    size_t p = 0;
    int deep = 0;
    std::string err;

    void fail(const std::string& why) { if (err.empty()) err = why; p = s.size(); }
    void blank() { while (p < s.size() && std::isspace((unsigned char)s[p])) ++p; }
    bool take(const char* t) {
        blank();
        const std::string w = t;
        if (s.compare(p, w.size(), w) != 0) return false;
        if (std::isalpha((unsigned char)w[0]) && p + w.size() < s.size() && (std::isalnum((unsigned char)s[p + w.size()]) || s[p + w.size()] == '_')) return false;
        p += w.size();
        return true;
    }
    Value either() {
        Value v = both();
        while (take("or")) { Value r = both(); v = Value(v.yes() || r.yes() ? 1.0 : 0.0); }
        return v;
    }
    Value both() {
        Value v = compare();
        while (take("and")) { Value r = compare(); v = Value(v.yes() && r.yes() ? 1.0 : 0.0); }
        return v;
    }
    Value compare() {
        Value v = sum();
        for (const char* op : {"==", "!=", "<=", ">=", "<", ">"}) {
            if (!take(op)) continue;
            const Value r = sum();
            const bool num = v.numeric() && r.numeric();
            const double d = num ? v.number() - r.number() : (double)v.text().compare(r.text());
            const std::string o = op;
            return Value((o == "==" ? d == 0 : o == "!=" ? d != 0 : o == "<=" ? d <= 0 : o == ">=" ? d >= 0 : o == "<" ? d < 0 : d > 0) ? 1.0 : 0.0);
        }
        return v;
    }
    Value sum() {
        Value v = product();
        for (;;) {
            if (take("+")) {
                const Value r = product();
                v = v.numeric() && r.numeric() ? Value(v.number() + r.number()) : Value((v.text() + r.text()).substr(0, kMostText));
            } else if (take("-")) { v = Value(v.number() - product().number()); }
            else return v;
        }
    }
    Value product() {
        Value v = one();
        for (;;) {
            if (take("*")) v = Value(v.number() * one().number());
            else if (take("/")) { const double d = one().number(); v = Value(d == 0 ? 0 : v.number() / d); }
            else if (take("%")) { const double d = one().number(); v = Value(d == 0 ? 0 : v.number() - d * std::floor(v.number() / d)); }
            else return v;
        }
    }
    Value one() {
        if (++deep > kDeepest) { fail("too many brackets"); return {}; }
        const Value v = plain();
        --deep;
        return v;
    }
    Value plain() {
        blank();
        if (p >= s.size()) { fail("something is missing at the end of: " + s); return {}; }
        if (take("(")) { const Value v = either(); if (!take(")")) fail("a bracket is not closed in: " + s); return v; }
        if (take("-")) return Value(-one().number());
        if (take("not")) return Value(one().yes() ? 0.0 : 1.0);
        if (s[p] == '"') {
            const size_t e = s.find('"', p + 1);
            if (e == std::string::npos) { fail("a quote is not closed in: " + s); return {}; }
            const std::string t = s.substr(p + 1, e - p - 1);
            p = e + 1;
            return Value(t);
        }
        if (std::isdigit((unsigned char)s[p]) || s[p] == '.') {
            char* end = nullptr;
            const double v = std::strtod(s.c_str() + p, &end);
            if (end == s.c_str() + p) { fail("no number at: " + s.substr(p)); return {}; }
            p = (size_t)(end - s.c_str());
            return Value(v);
        }
        std::string name;
        while (p < s.size() && (std::isalnum((unsigned char)s[p]) || s[p] == '_')) name += s[p++];
        if (name.empty()) { fail("cannot read: " + s.substr(p)); return {}; }
        if (take("(")) return call(name);
        const auto v = app.values.find(name);
        if (v != app.values.end()) return v->second;
        if (app.lists.count(name)) return Value((double)app.lists.at(name).items.size());
        fail("nothing is called " + name);
        return {};
    }
    // A function whose first argument is a list takes the list's name.
    Value call(const std::string& f) {
        const List* list = nullptr;
        std::vector<Value> v;
        blank();
        size_t q = p;
        while (q < s.size() && (std::isalnum((unsigned char)s[q]) || s[q] == '_')) ++q;
        const auto l = app.lists.find(s.substr(p, q - p));
        if (l != app.lists.end()) { list = &l->second; p = q; take(","); }
        while (!take(")")) {
            if (p >= s.size()) { fail("a bracket is not closed in: " + s); return {}; }
            v.push_back(either());
            take(",");
        }
        auto n = [&](size_t i, double otherwise = 0) { return i < v.size() ? v[i].number() : otherwise; };
        auto t = [&](size_t i) { return i < v.size() ? v[i].text() : std::string(); };
        if (list) {
            const auto& it = list->items;
            if (f == "count") return Value((double)it.size());
            if (f == "ticked") return Value((double)std::count(list->ticked.begin(), list->ticked.end(), true));
            if (f == "pick") return it.empty() ? Value(std::string()) : Value(it[(size_t)(chance() * it.size()) % it.size()]);
            if (f == "item") { const int i = (int)n(0) - 1; return i < 0 || i >= (int)it.size() ? Value(std::string()) : Value(it[(size_t)i]); }
            if (f == "last") return it.empty() ? Value(std::string()) : Value(it.back());
            if (f == "sum") { double d = 0; for (const auto& i : it) d += std::strtod(i.c_str(), nullptr); return Value(d); }
            if (f == "at") return Value(it.empty() ? 0.0 : list->at + 1.0);
            fail("a list has no " + f + "(): there are count ticked pick item last sum at");
            return {};
        }
        if (isTime(f)) {
            const std::time_t now = std::time(nullptr);
            const std::tm tm = *std::localtime(&now);
            char b[40];
            if (f == "hour") return Value((double)tm.tm_hour);
            if (f == "minute") return Value((double)tm.tm_min);
            if (f == "second") return Value((double)tm.tm_sec);
            std::strftime(b, sizeof b, f == "clock" ? "%H:%M" : f == "date" ? "%Y-%m-%d" : "%A", &tm);
            return Value(std::string(b));
        }
        if (f == "random") return Value(std::floor(n(0, 1) + chance() * (n(1, 6) - n(0, 1) + 1)));    // random(1, 6)
        if (f == "floor") return Value(std::floor(n(0)));
        if (f == "round") { const double k = std::pow(10, std::max(0.0, std::min(6.0, n(1)))); return Value(std::floor(n(0) * k + 0.5) / k); }
        if (f == "abs") return Value(std::fabs(n(0)));
        if (f == "min") return Value(std::min(n(0), n(1)));
        if (f == "max") return Value(std::max(n(0), n(1)));
        if (f == "if") return n(0) != 0 || (!v.empty() && v[0].yes()) ? (v.size() > 1 ? v[1] : Value()) : (v.size() > 2 ? v[2] : Value());
        if (f == "len") return Value((double)t(0).size());
        if (f == "upper") return Value(upper(t(0)));
        if (f == "lower") return Value(lower(t(0)));
        if (f == "has") return Value(lower(t(0)).find(lower(t(1))) != std::string::npos ? 1.0 : 0.0);
        if (f == "money") { char b[40]; std::snprintf(b, sizeof b, "%.2f", n(0)); return Value(std::string(b)); }
        if (f == "repeat") { std::string r; for (int i = 0; i < std::min(200.0, n(1)); ++i) r += t(0); return Value(r.substr(0, kMostText)); }
        if (f == "mmss") {
            const long x = (long)std::max(0.0, std::min(359999.0, n(0)));
            char b[40];
            if (x >= 3600) std::snprintf(b, sizeof b, "%ld:%02ld:%02ld", x / 3600, x / 60 % 60, x % 60); else std::snprintf(b, sizeof b, "%ld:%02ld", x / 60, x % 60);
            return Value(std::string(b));
        }
        fail("there is no " + f + "()");
        return {};
    }
};

Value App::eval(const std::string& expression, std::string* err) const {
    Reader r{*this, expression};
    const Value v = r.either();
    r.blank();
    if (r.err.empty() && r.p < expression.size()) r.fail("cannot read: " + expression.substr(r.p));
    if (err) *err = r.err;
    return v;
}

std::string App::fill(const std::string& text) const {
    std::string out;
    for (size_t p = 0; p < text.size();) {
        const size_t e = text[p] == '{' ? text.find('}', p) : std::string::npos;
        if (e == std::string::npos) { out += text[p++]; continue; }
        out += eval(text.substr(p + 1, e - p - 1)).text();
        p = e + 1;
    }
    return out.substr(0, kMostText);
}

// ---------------------------------------------------------------- what a file says

std::string App::parse(const std::string& text) {
    *this = App();
    if (text.size() > kMostSource) return "an app is at most 16,000 letters";
    source = text;
    std::istringstream in(text);
    std::string raw;
    int n = 0;
    auto bad = [&n](const std::string& why) { return "line " + std::to_string(n) + ": " + why; };
    while (std::getline(in, raw)) {
        if (++n > (int)kMostLines) return bad("an app is at most 300 lines");
        std::string rest = trim(raw);
        if (rest.empty() || rest[0] == '#') continue;
        const std::string what = word(rest);
        // The part after " : " is what happens; a label with no action is a label.
        const size_t colon = outside(rest, ":");
        const bool acts = colon != std::string::npos && (what == "button" || what == "every" || what == "when" || what == "key" || what == "start" || what == "field" || what == "check" || what == "show");
        const std::string label = trim(acts ? rest.substr(0, colon) : rest), act = acts ? trim(rest.substr(colon + 1)) : "";
        Item item;
        item.line = n;
        item.act = act;
        item.text = label;
        if (what == "app") title = ww::clipText(rest, 40);
        else if (what == "about") about = ww::clipText(rest, 200);
        else if (what == "by") by = ww::clipText(rest, 40);
        else if (what == "from") from = ww::clipText(rest, 40);
        else if (what == "size") { std::sscanf(rest.c_str(), "%d %d", &width, &height); width = std::max(16, std::min(120, width)); height = std::max(0, std::min(50, height)); }
        else if (what == "can") can = ww::Scopes(rest);
        else if (what == "keep" || what == "let") {
            const size_t eq = rest.find('=');
            const std::string name = trim(rest.substr(0, eq));
            if (!isName(name)) return bad("a value needs a name of letters: " + name);
            if (values.count(name) || lists.count(name)) return bad(name + " is there already");
            std::string err;
            values[name] = eq == std::string::npos ? Value() : eval(trim(rest.substr(eq + 1)), &err);
            if (!err.empty()) return bad(err);
            if (what == "keep") keeps.push_back(name);
        } else if (what == "list") {                          // list jobs = "one", "two"
            const size_t eq = rest.find('=');
            const std::string name = trim(rest.substr(0, eq));
            if (!isName(name)) return bad("a list needs a name of letters: " + name);
            if (values.count(name) || lists.count(name)) return bad(name + " is there already");
            List& l = lists[name];
            if (eq != std::string::npos)
                for (const auto& part : split(rest.substr(eq + 1), ",")) {
                    std::string err;
                    l.items.push_back(eval(part, &err).text());
                    l.ticked.push_back(false);
                    if (!err.empty()) return bad(err);
                    if (l.items.size() > kMostItems) return bad("a list holds 300 at most");
                }
            keeps.push_back(name);
        } else if (what == "text") { item.kind = Item::Text; items.push_back(item); }
        else if (what == "big") { item.kind = Item::Big; item.rows = 3; items.push_back(item); }
        else if (what == "line") { item.kind = Item::Line; items.push_back(item); }
        else if (what == "gap") { item.kind = Item::Gap; items.push_back(item); }
        else if (what == "button") {
            if (label.empty() || act.empty()) return bad("a button is: button LABEL : what it does");
            item.kind = Item::Button;
            items.push_back(item);
        } else if (what == "field" || what == "check") {      // field name Its label : what Enter does
            item.kind = what == "field" ? Item::Field : Item::Check;
            std::string words = label;
            item.name = word(words);
            item.text = words;
            if (!isName(item.name)) return bad("a " + what + " is: " + what + " name Its label");
            if (lists.count(item.name)) return bad(item.name + " is a list");
            if (!values.count(item.name)) values[item.name] = what == "field" ? Value(std::string()) : Value(0.0);
            items.push_back(item);
        } else if (what == "meter") {
            item.kind = Item::Meter;
            const size_t of = outside(rest, " of ");
            item.a = trim(rest.substr(0, of));
            item.b = of == std::string::npos ? "100" : trim(rest.substr(of + 4));
            items.push_back(item);
        } else if (what == "show") {                          // show jobs 6
            item.kind = Item::Show;
            std::string words = label;
            item.name = word(words);
            item.rows = std::max(1, std::min(40, words.empty() ? 5 : std::atoi(words.c_str())));
            item.text.clear();
            items.push_back(item);
        } else if (what == "art") {
            item.kind = Item::Art;
            item.text.clear();
            item.rows = 0;
            bool ended = false;
            while (!ended && std::getline(in, raw)) {
                ++n;
                if (trim(raw) == "end") { ended = true; break; }
                while (!raw.empty() && raw.back() == '\r') raw.pop_back();
                item.text += (item.rows++ ? "\n" : "") + raw;
            }
            if (!ended) return bad("art goes on until a line that says end");
            if (item.rows > 40) return bad("a drawing is 40 rows at most");
            items.push_back(item);
        } else if (what == "every") {                         // every 1 if left > 0 : ...
            Every e;
            std::string words = label;
            e.seconds = std::max(kFastest, std::atof(word(words).c_str()));
            if (words.compare(0, 3, "if ") == 0) e.when = trim(words.substr(3));
            else if (!words.empty()) return bad("every SECONDS if CONDITION : what happens");
            e.act = act;
            e.line = n;
            if (act.empty()) return bad("every SECONDS : what happens");
            every.push_back(e);
        } else if (what == "when") {
            if (label.empty() || act.empty()) return bad("when CONDITION : what happens");
            when.push_back(When{label, act, false, n});
        } else if (what == "key") {
            if (label.empty() || act.empty()) return bad("key LETTER : what happens");
            keys.push_back(Key{lower(label), act, n});
        } else if (what == "start") atStart = act;
        else return bad("an app has no \"" + what + "\"");
    }
    if (title.empty()) return "an app starts with: app ITS NAME";
    if (items.empty()) return "there is nothing in the window";
    values["said"] = Value(std::string());
    return check();
}

// Every expression and every action is read once with nothing let out, so a mistake shows before the window opens.
std::string App::check() {
    std::string err;
    auto at = [](int line, const std::string& why) { return "line " + std::to_string(line) + ": " + why; };
    auto wellFilled = [&](const std::string& t) {
        for (size_t p = 0; (p = t.find('{', p)) != std::string::npos && err.empty();) {
            const size_t e = t.find('}', p);
            if (e == std::string::npos) break;
            const std::string x = t.substr(p + 1, e - p - 1);
            eval(x, &err);
            for (const char* f : {"clock(", "second(", "minute(", "hour("}) if (x.find(f) != std::string::npos) clock = true;
            p = e;
        }
    };
    for (const auto& i : items) {
        if (i.kind == Item::Show && !lists.count(i.name)) return at(i.line, "there is no list " + i.name);
        if (i.kind == Item::Meter) { eval(i.a, &err); if (err.empty()) eval(i.b, &err); }
        else wellFilled(i.text);
        if (!err.empty()) return at(i.line, err);
    }
    // Tried on a copy, with run and ring that do nothing.
    auto tryAct = [this](const std::string& a) {
        App copy = *this;
        copy.run = [](const std::string&, const std::map<std::string, std::string>&) { return std::string(); };
        copy.when.clear();
        for (const auto& part : split(a, ";")) {              // a part whose condition is false now is read all the same
            const size_t f = outside(part, " if ");
            std::string e;
            if (f != std::string::npos) { copy.eval(trim(part.substr(f + 4)), &e); if (!e.empty()) return e; }
            e = copy.act(trim(part.substr(0, f)));
            if (!e.empty()) return e;
        }
        return std::string();
    };
    for (const auto& i : items) if (!i.act.empty()) if (!(err = tryAct(i.act)).empty()) return at(i.line, err);
    for (const auto& k : keys) if (!(err = tryAct(k.act)).empty()) return at(k.line, err);
    for (const auto& e : every) {
        if (!e.when.empty()) eval(e.when, &err);
        if (err.empty()) err = tryAct(e.act);
        if (!err.empty()) return at(e.line, err);
    }
    for (auto& w : when) {
        w.was = eval(w.when, &err).yes();                     // what is true from the start did not just happen
        if (err.empty()) err = tryAct(w.act);
        if (!err.empty()) return at(w.line, err);
    }
    if (!atStart.empty() && !(err = tryAct(atStart)).empty()) return "start: " + err;
    return "";
}

// ---------------------------------------------------------------- what happens

void App::set(const std::string& name, const Value& v) {
    values[name] = v.isNumber ? v : Value(v.s.substr(0, kMostText));
    if (std::find(keeps.begin(), keeps.end(), name) != keeps.end()) changed = true;
}

std::string App::act(const std::string& actions) {
    for (std::string part : split(actions, ";")) {
        std::string err;
        const size_t cond = outside(part, " if ");            // left = 0 if left < 0
        if (cond != std::string::npos) {
            const bool go = eval(trim(part.substr(cond + 4)), &err).yes();
            if (!err.empty()) return err;
            if (!go) continue;
            part = trim(part.substr(0, cond));
        }
        std::string rest = part;
        const std::string what = word(rest);
        if (what == "ring") { if (ring) ring(); continue; }
        if (what == "add" || what == "drop" || what == "clear" || what == "tick") {
            const std::string name = word(rest);
            const auto l = lists.find(name);
            if (what == "clear" && l == lists.end() && values.count(name)) { set(name, values[name].isNumber ? Value(0.0) : Value(std::string())); continue; }
            if (l == lists.end()) return "there is no list " + name;
            List& list = l->second;
            if (what == "add") {                              // add jobs what
                const std::string t = eval(rest, &err).text();
                if (!err.empty()) return err;
                if (trim(t).empty() || list.items.size() >= kMostItems) continue;
                list.items.push_back(ww::clipText(t, 200));
                list.ticked.push_back(false);
                list.at = (int)list.items.size() - 1;
            } else if (what == "clear") list = List();
            else {                                            // drop jobs, drop jobs 2, drop jobs ticked
                if (what == "drop" && rest == "ticked") {
                    for (size_t i = list.items.size(); i-- > 0;) if (list.ticked[i]) { list.items.erase(list.items.begin() + (long)i); list.ticked.erase(list.ticked.begin() + (long)i); }
                } else {
                    const int i = rest.empty() ? list.at : (int)eval(rest, &err).number() - 1;
                    if (!err.empty()) return err;
                    if (i < 0 || i >= (int)list.items.size()) continue;
                    if (what == "tick") list.ticked[(size_t)i] = !list.ticked[(size_t)i];
                    else { list.items.erase(list.items.begin() + i); list.ticked.erase(list.ticked.begin() + i); }
                }
                list.at = std::max(0, std::min(list.at, (int)list.items.size() - 1));
            }
            changed = true;
            continue;
        }
        if (what == "run") {                                  // run open_snake x=2   run send_text id=w1 content="Hello {name}"
            const std::string command = word(rest);
            std::map<std::string, std::string> kv;
            for (const auto& arg : split(rest, " ")) {
                const size_t eq = arg.find('=');
                if (eq == std::string::npos) return "run COMMAND name=value: " + arg;
                std::string v = arg.substr(eq + 1);
                if (v.size() > 1 && v[0] == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
                kv[arg.substr(0, eq)] = fill(v);
            }
            if (!isName(command)) return "run needs a command";
            if (run) err = run(command, kv);
            if (!err.empty()) return err;
            continue;
        }
        const size_t eq = part.find('=');
        const std::string name = trim(part.substr(0, eq));
        if (eq == std::string::npos || !isName(name) || (eq + 1 < part.size() && part[eq + 1] == '=')) return "cannot do: " + part + " (name = value, add, drop, tick, clear, ring, run)";
        if (!values.count(name)) return "nothing is called " + name + ": let " + name + " = 0 makes it";
        const Value v = eval(trim(part.substr(eq + 1)), &err);
        if (!err.empty()) return err;
        set(name, v);
    }
    settle();
    return "";
}

void App::answered(const std::string& text) {
    values["said"] = Value(text.substr(0, kMostText));
    settle();
}

void App::settle() {
    if (when.empty()) return;
    auto lines = std::move(when);                             // so what they do cannot come back here
    when.clear();
    for (size_t round = 0; round <= lines.size(); ++round) {
        bool any = false;
        for (auto& w : lines) {
            const bool is = eval(w.when).yes(), rose = is && !w.was;
            w.was = is;
            if (rose) { act(w.act); any = true; }
        }
        if (!any) break;
    }
    when = std::move(lines);
}

void App::begin(double now) {
    for (auto& e : every) e.next = now + e.seconds;
    if (!atStart.empty()) act(atStart);
}

bool App::tick(double now) {
    bool any = false;
    for (auto& e : every) {
        if (now < e.next) continue;
        e.next = now - e.next > 5 ? now + e.seconds : e.next + e.seconds;   // after a sleep it goes on, it does not catch up
        if (!e.when.empty() && !eval(e.when).yes()) continue;
        act(e.act);
        any = true;
    }
    return any || clock;
}

// ---------------------------------------------------------------- what is kept

std::string App::kept() const {
    std::string out;
    auto line = [](std::string s) { for (char& c : s) if (c == '\n' || c == '\r') c = ' '; return s; };
    for (const auto& name : keeps) {
        const auto l = lists.find(name);
        if (l == lists.end()) { out += name + "=" + line(values.at(name).text()) + "\n"; continue; }
        out += name + ":\n";
        for (size_t i = 0; i < l->second.items.size(); ++i) out += std::string(l->second.ticked[i] ? "x " : "- ") + line(l->second.items[i]) + "\n";
    }
    return out;
}

void App::restore(const std::string& text) {
    std::istringstream in(text);
    std::string s;
    List* list = nullptr;
    while (std::getline(in, s)) {
        if (list && s.size() > 1 && (s[0] == '-' || s[0] == 'x') && s[1] == ' ') {
            if (list->items.size() < kMostItems) { list->items.push_back(s.substr(2)); list->ticked.push_back(s[0] == 'x'); }
            continue;
        }
        list = nullptr;
        const size_t eq = s.find('=');
        if (!s.empty() && s.back() == ':' && lists.count(s.substr(0, s.size() - 1))) { list = &lists[s.substr(0, s.size() - 1)]; *list = List(); continue; }
        if (eq == std::string::npos || std::find(keeps.begin(), keeps.end(), s.substr(0, eq)) == keeps.end()) continue;
        const Value v(s.substr(eq + 1));
        Value& now = values[s.substr(0, eq)];
        now = now.isNumber && v.numeric() ? Value(v.number()) : v;
    }
    std::string err;
    for (auto& w : when) w.was = eval(w.when, &err).yes();
}

std::string withFrom(const std::string& text, const std::string& from) {
    std::istringstream in(text);
    std::string out, s;
    bool art = false, put = from.empty();
    while (std::getline(in, s)) {
        const std::string t = trim(s);
        if (!art && (t == "from" || t.compare(0, 5, "from ") == 0)) continue;
        art = art ? t != "end" : t == "art";
        out += s + "\n";
        if (!put && t.compare(0, 4, "app ") == 0) { out += "from " + ww::clipText(from, 40) + "\n"; put = true; }
    }
    return out;
}

std::string language() {
    return R"(An app is lines of text. Each line starts with one of these words.

app NAME                      first line, always
about ONE SENTENCE
size WIDTH                    16 to 100, 40 without it
can note | desk | sound       what it may do through `run`: leave words on the board, move and open windows, be heard

keep NAME = VALUE             a value that is remembered when the window closes
let NAME = VALUE              one that is not
list NAME = "one", "two"      a list, remembered; list NAME alone is an empty one

text WORDS                    words, with {expressions} in them
big WORDS                     the same in large letters; good for one number or a time
meter A of B                  a bar
field NAME LABEL : ACTIONS    a line to type in; Enter does the actions
check NAME LABEL              a box to tick
button LABEL : ACTIONS
show LIST ROWS : ACTIONS      a list; Space ticks a line, Del takes it out, Enter does the actions
art ... end                   a drawing, on lines of its own, with {expressions} in it
line      gap                 a rule, an empty row

every SECONDS if CONDITION : ACTIONS
when CONDITION : ACTIONS      once, each time it becomes true
key LETTER : ACTIONS          also space, enter, left, right, up, down
start : ACTIONS

ACTIONS are parted by ";" and each may end in "if CONDITION":
NAME = EXPRESSION   add LIST EXPRESSION   drop LIST   drop LIST ticked   tick LIST NUMBER   clear NAME   ring
run COMMAND name=value name="words {expression}"     a command of the desk; its answer is in {said} soon after

EXPRESSIONS: + - * / %  == != < <= > >=  and or not  ( )  "text"  names of values; a list's name is how many it holds
random(1,6) floor(x) round(x,2) abs min max if(c,a,b) len upper lower has(text,part) repeat("*",n) money(x) mmss(seconds)
clock() date() day() hour() minute() second()
count(l) ticked(l) pick(l) item(l,n) last(l) sum(l) at(l)

There are no loops, no files, no network and nothing hidden. Example:

app Tea timer
about Times a pot of tea.
can sound
keep minutes = 4
let left = 0
big {mmss(left)}
meter left of minutes * 60
text {if(left > 0, "steeping", "ready when you are")}
button Start : left = minutes * 60
button Stop : left = 0
button + : minutes = minutes + 1
button - : minutes = max(1, minutes - 1)
every 1 if left > 0 : left = left - 1; ring if left == 0
)";
}

}  // namespace deskapp
