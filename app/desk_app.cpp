#include "desk_clock.h"
#include "desk_app.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <random>
#include <sstream>

#define Uses_TText
#include <tvision/tv.h>
#include <functional>

#include "describe.h"
#include "core/words.h"

namespace deskapp {
int reading = 0;
namespace {

const size_t kMostText = 2000, kMostItems = 300, kMostLines = 800, kMostSource = 24000;
const int kDeepest = 40;                      // brackets inside brackets
const double kFastest = 0.04;                 // seconds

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
// The parts between commas that are in no brackets: 1, 3, if(a, b, c)
std::vector<std::string> commas(const std::string& s) {
    std::vector<std::string> out;
    std::string part;
    bool quoted = false;
    int deep = 0;
    for (char c : s) {
        if (c == '"') quoted = !quoted;
        if (!quoted) deep += c == '(' || c == '{' ? 1 : c == ')' || c == '}' ? -1 : 0;
        if (c == ',' && !quoted && deep <= 0) { if (!trim(part).empty()) out.push_back(trim(part)); part.clear(); }
        else part += c;
    }
    if (!trim(part).empty()) out.push_back(trim(part));
    return out;
}
std::string word(std::string& rest) {
    rest = trim(rest);
    const size_t e = rest.find_first_of(" \t");
    const std::string w = rest.substr(0, e);
    rest = e == std::string::npos ? "" : trim(rest.substr(e));
    return w;
}
// A \" in the text of an app is kept as this mark until it is shown.
std::string unmarked(std::string s) { std::replace(s.begin(), s.end(), '\x01', '"'); return s; }
// The first "NAME":VALUE in what a command answered, without its quotes; "" when it has none.
std::string fieldOf(const std::string& json, const std::string& name) {
    const std::string key = "\"" + name + "\":";
    size_t p = json.find(key);
    if (p == std::string::npos) return "";
    p = json.find_first_not_of(' ', p + key.size());
    if (p == std::string::npos) return "";
    if (json[p] != '"') return trim(json.substr(p, json.find_first_of(",}]", p) - p));
    std::string out;
    for (++p; p < json.size() && json[p] != '"'; ++p) {
        if (json[p] == '\\' && p + 1 < json.size()) { ++p; out += json[p] == 'n' ? ' ' : json[p]; }
        else out += json[p];
    }
    return out;
}
double chance() {
    if (reading) return 0.5;                                  // see desk_app.h
    static ww::Dice r;
    return std::uniform_real_distribution<double>(0, 1)(r());
}
using core::lower;
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
std::vector<std::string> cellsOf(const std::string& row) {    // "Stripy | 3 | 2"
    std::vector<std::string> out;
    for (size_t p = 0;;) {
        const size_t e = row.find('|', p);
        out.push_back(trim(row.substr(p, e == std::string::npos ? e : e - p)));
        if (e == std::string::npos) return out;
        p = e + 1;
    }
}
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
    std::string filled(const std::string& t) {                // "Welcome, {name}"
        std::string out;
        for (size_t i = 0; i < t.size();) {
            const size_t e = t[i] == '{' ? t.find('}', i) : std::string::npos;
            if (e == std::string::npos) { out += t[i++]; continue; }
            std::string why;
            if (++deep > kDeepest) { fail("too many brackets"); return out; }
            out += app.eval(t.substr(i + 1, e - i - 1), &why).text();
            --deep;
            if (!why.empty()) fail(why);
            i = e + 1;
        }
        return out.substr(0, kMostText);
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
            const bool joins = take("&");                     // "7" & "7" is 77, "7" + "7" is 14
            if (joins || take("+")) {
                const Value r = product();
                v = !joins && v.numeric() && r.numeric() ? Value(v.number() + r.number()) : Value((v.text() + r.text()).substr(0, kMostText));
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
            return Value(t.find('{') == std::string::npos ? t : filled(t));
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
        const auto x = app.sums.find(name);
        if (x != app.sums.end()) {
            if (app.sumsDeep > 12) { fail("calc " + name + " needs itself"); return {}; }
            std::string why;
            ++app.sumsDeep;
            const Value got = app.eval(x->second, &why);
            --app.sumsDeep;
            if (!why.empty()) fail(why);
            return got;
        }
        if (app.lists.count(name)) return Value((double)app.lists.at(name).items.size());
        fail("nothing is called " + name + (app.maps.count(name) ? " but a map" : ""));
        return {};
    }
    // Something worked out for every line of a list and added up: total(socks, abs(c2 - c3)). c1 c2 ... are the cells of
    // the line, it is the whole of it.
    Value total(const std::string& f) {
        const size_t comma = outside(s, ",", p);
        const std::string name = trim(s.substr(p, comma == std::string::npos ? 0 : comma - p));
        const auto l = app.lists.find(name);
        if (l == app.lists.end()) { fail(f + "(LIST, EXPRESSION), with c1 c2 c3 for the cells of a line and it for the line"); return {}; }
        size_t e = comma + 1;
        for (int d = 1; e < s.size(); ++e) { if (s[e] == '"') { e = s.find('"', e + 1); if (e == std::string::npos) { e = s.size(); break; } } if (s[e] == '(') ++d; if (s[e] == ')' && --d == 0) break; }
        if (e >= s.size()) { fail("a bracket is not closed in: " + s); return {}; }
        const std::string x = s.substr(comma + 1, e - comma - 1);
        p = e + 1;
        App one;
        one.values = app.values; one.lists = app.lists; one.sums = app.sums;
        double sum = 0;
        std::vector<std::string> rows = l->second.items;
        if (rows.empty()) rows.push_back("");                 // read once all the same, so a mistake shows
        for (const auto& row : rows) {
            const auto c = cellsOf(row);
            for (size_t i = 0; i < 12; ++i) one.values["c" + std::to_string(i + 1)] = Value(i < c.size() ? c[i] : std::string());
            one.values["it"] = Value(row);
            std::string why;
            const double d = one.eval(x, &why).number();
            if (!why.empty()) { fail(why); return {}; }
            sum += d;
        }
        return Value(l->second.items.empty() ? 0.0 : sum);
    }
    Value ofMap(const std::string& f, const Map& m) {         // x(m) y(m) x(m, "C") over(m) over(m, "P") left(m, "o") see(m, X, Y)
        std::vector<Value> v;
        take(",");
        while (!take(")")) { if (p >= s.size()) { fail("a bracket is not closed in: " + s); return {}; } v.push_back(either()); take(","); }
        const std::string t = v.empty() ? "@" : v[0].text();
        const int i = m.thing(t);
        if (f == "x" || f == "y") return Value(i < 0 ? 0.0 : (f == "x" ? m.things[(size_t)i].x : m.things[(size_t)i].y) + 1.0);
        if (f == "over") return Value(i < 0 ? std::string() : m.at(m.things[(size_t)i].x, m.things[(size_t)i].y));
        if (f == "on" && v.size() == 2) return Value((double)std::count_if(m.things.begin(), m.things.end(), [&](const Thing& k) { return k.tile == t && m.at(k.x, k.y) == v[1].text(); }));
        if (f == "left" || f == "count") return Value((double)(std::count(m.base.begin(), m.base.end(), t) + std::count_if(m.things.begin(), m.things.end(), [&](const Thing& k) { return k.tile == t; })));
        if (f == "see" && v.size() == 2) {
            const int x = (int)v[0].number() - 1, y = (int)v[1].number() - 1;
            if (!m.in(x, y)) return Value(std::string());
            for (const auto& k : m.things) if (k.x == x && k.y == y) return Value(k.tile);
            return Value(m.at(x, y));
        }
        fail("a map has no " + f + "(): there are x(m) y(m) over(m) left(m, \"o\") on(m, \"C\", \"P\") see(m, X, Y), and x y over of another letter: x(m, \"C\")");
        return {};
    }
    // A function whose first argument is a list takes the list's name.
    Value call(const std::string& f) {
        const List* list = nullptr;
        std::vector<Value> v;
        if (f == "total") return total(f);
        const size_t firstArg = p;
        blank();
        size_t q = p;
        while (q < s.size() && (std::isalnum((unsigned char)s[q]) || s[q] == '_')) ++q;
        const auto l = app.lists.find(s.substr(p, q - p));
        const auto mp = app.maps.find(s.substr(p, q - p));
        if (mp != app.maps.end()) { p = q; return ofMap(f, mp->second); }
        if (l != app.lists.end()) { list = &l->second; p = q; take(","); }
        while (!take(")")) {
            if (p >= s.size()) { fail("a bracket is not closed in: " + s); return {}; }
            v.push_back(either());
            take(",");
        }
        auto n = [&](size_t i, double otherwise = 0) { return i < v.size() ? v[i].number() : otherwise; };
        auto t = [&](size_t i) { return i < v.size() ? v[i].text() : std::string(); };
        if (!list && f == "pick") { if (!v.empty()) return v[(size_t)(chance() * v.size()) % v.size()]; fail("pick(LIST) or pick(\"a\", \"b\")"); return {}; }
        if (!list) for (const char* w : {"count", "item", "last", "at", "chosen", "cell", "sum", "find", "ticked", "join"})
            if (f == w) { fail(f + "() takes a list first, and there is no list " + trim(s.substr(firstArg, s.find_first_of(",)", firstArg) - firstArg))); return {}; }
        if (list) {
            const auto& it = list->items;
            if (f == "count") return Value((double)it.size());
            if (f == "ticked") return Value((double)std::count(list->ticked.begin(), list->ticked.end(), true));
            if (f == "pick") return it.empty() ? Value(std::string()) : Value(it[(size_t)(chance() * it.size()) % it.size()]);
            if (f == "item") { const int i = (int)n(0) - 1; return i < 0 || i >= (int)it.size() ? Value(std::string()) : Value(it[(size_t)i]); }
            if (f == "last") return it.empty() ? Value(std::string()) : Value(it.back());
            if (f == "sum") {                                 // sum(l), sum(l, 2) of its second column
                double d = 0;
                const size_t k = v.empty() ? 0 : (size_t)std::max(1.0, n(0));
                for (const auto& i : it) { if (!k) { d += std::strtod(i.c_str(), nullptr); continue; } const auto c = cellsOf(i); if (k <= c.size()) d += std::strtod(c[k - 1].c_str(), nullptr); }
                return Value(d);
            }
            if (f == "cell") {                                // cell(l, LINE, COLUMN)
                const int i = (int)n(0) - 1, k = (int)n(1, 1) - 1;
                if (i < 0 || i >= (int)it.size() || k < 0) return Value(std::string());
                const auto c = cellsOf(it[(size_t)i]);
                return Value(k < (int)c.size() ? c[(size_t)k] : std::string());
            }
            if (f == "chosen") return Value(it.empty() ? std::string() : it[(size_t)std::min(list->at, (int)it.size() - 1)]);
            if (f == "find") {                                      // the line that is the word or begins with it as its first cell, else the first that has it
                for (size_t i = 0; i < it.size(); ++i) if (lower(trim(it[i].substr(0, it[i].find('|')))) == lower(trim(t(0)))) return Value(i + 1.0);
                for (size_t i = 0; i < it.size(); ++i) if (lower(it[i]).find(lower(t(0))) != std::string::npos) return Value(i + 1.0); return Value(0.0); }
            if (f == "len") return Value((double)it.size());
            if (f == "join") {                                // join(l), join(l, ", ")
                std::string all;
                const std::string between = v.empty() ? " " : t(0);
                for (size_t i = 0; i < it.size() && all.size() < kMostText; ++i) all += (i ? between : "") + it[i];
                return Value(all.substr(0, kMostText));
            }
            if (f == "at") return Value(it.empty() ? 0.0 : list->at + 1.0);
            fail("a list has no " + f + "(): there are count ticked pick item last sum at chosen cell find join total");
            return {};
        }
        if (isTime(f)) {
            const std::time_t now = ww::wallTime();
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
        if (f == "replace") {                                 // replace("the goat", "goat", "cow"), every one of them
            const std::string from = t(1), to = t(2);
            std::string all = t(0);
            if (!from.empty()) for (size_t p = 0; (p = all.find(from, p)) != std::string::npos && all.size() < kMostText; p += to.size()) all.replace(p, from.size(), to);
            return Value(all.substr(0, kMostText));
        }
        if (f == "window") {                                  // window("w3", "x"), window("Notes", "y"), window(self, "w")
            int d = 0;
            if (const std::string k = t(1); k != "x" && k != "y" && k != "w" && k != "h") { fail("window(\"w3\", \"x\"), or \"y\", \"w\", \"h\""); return {}; }
            return app.where && app.where(t(0), t(1), d) ? Value((double)d) : Value(std::string());
        }
        if (f == "neighbours") return Value(app.beside ? app.beside(t(0)) : std::string());
        if (f == "field") {                                   // field(said, "word")
            // An answer with an empty list has nothing in it to tell: hear, before anything is heard.
            if (app.unfound.empty() && t(0).rfind('{', 0) == 0 && t(0) != "{}" && t(0).find("[]") == std::string::npos && t(0).find("\"" + t(1) + "\":") == std::string::npos)
                app.unfound = "no " + t(1) + " in the answer " + t(0).substr(0, 60);
            return Value(fieldOf(t(0), t(1)));
        }
        if (f == "has") return Value(lower(t(0)).find(lower(unmarked(t(1)))) != std::string::npos ? 1.0 : 0.0);
        if (f == "pad") {                                     // pad("tea", 8), pad(3, -5) to the right
            const int to = (int)std::max(-200.0, std::min(200.0, n(1))), w = strwidth(TStringView(t(0)));
            const std::string gap((size_t)std::max(0, std::abs(to) - w), ' ');
            return Value(to < 0 ? gap + t(0) : t(0) + gap);
        }
        if (f == "plural") {                                  // plural(2, "sock"), plural(2, "box", "boxes")
            const bool one = n(0) == 1;
            return Value(Value(n(0)).text() + " " + (one ? t(1) : v.size() > 2 ? t(2) : t(1) + "s"));
        }
        if (f == "mid") {                                     // mid("teapot", 4, 3): letters, not bytes
            const std::string x = t(0);
            std::string out;
            double k = 0;
            for (char c : x) { if (((unsigned char)c & 0xC0) != 0x80) ++k; if (k >= n(1) && (v.size() < 3 || k < n(1) + n(2))) out += c; }
            return Value(out);
        }
        if (f == "flipping") {                                // how many letters are still on their way
            double k = 0;
            for (const auto& w : app.flaps) {
                const std::string is = upper(app.values.at(w.first).text());
                for (size_t i = 0; i < std::max(is.size(), w.second.size()); ++i) k += (i < is.size() ? is[i] : ' ') != (i < w.second.size() ? w.second[i] : ' ');
            }
            return Value(k);
        }
        if (f == "fold") {                                    // fold("a long sentence", 19, 2): the second line of it
            const size_t most = (size_t)std::max(1.0, std::min(200.0, n(1)));
            std::vector<std::string> lines{""};
            size_t wide = 0;
            for (const std::string& w : split(t(0), " ")) {
                const size_t is = (size_t)strwidth(TStringView(w));
                if (wide && wide + 1 + is > most) { lines.push_back(""); wide = 0; }
                lines.back() += (wide ? " " : "") + w;
                wide += (wide ? 1 : 0) + is;
            }
            const int k = (int)n(2, 1) - 1;
            return Value(k >= 0 && k < (int)lines.size() ? lines[(size_t)k] : std::string());
        }
        if (f == "sin") return Value(std::sin(n(0)));
        if (f == "chance") return Value(chance() * 100 < n(0) ? 1.0 : 0.0);
        if (f == "money") { char b[40]; std::snprintf(b, sizeof b, "%.2f", n(0)); return Value(std::string(b)); }
        if (f == "repeat") { std::string r; for (int i = 0; i < std::min(200.0, n(1)); ++i) r += t(0); return Value(r.substr(0, kMostText)); }
        if (f == "mmss") {
            const long x = (long)std::max(0.0, std::min(359999.0, n(0)));
            char b[40];
            if (x >= 3600) std::snprintf(b, sizeof b, "%ld:%02ld:%02ld", x / 3600, x / 60 % 60, x % 60); else std::snprintf(b, sizeof b, n(1) == 2 ? "%02ld:%02ld" : "%ld:%02ld", x / 60, x % 60);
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
        if (text.compare(p, 2, "{{") == 0) { out += '{'; p += 2; continue; }      // a brace that is one
        const size_t e = text[p] == '{' ? text.find('}', p) : std::string::npos;
        if (e == std::string::npos) { out += text[p++]; continue; }
        std::string x = text.substr(p + 1, e - p - 1);
        int wide = 0;                                         // {name:12} takes 12 cells, {n:-4} has its blanks before it
        if (const size_t c = x.rfind(':'); c != std::string::npos && c + 1 < x.size() && x.find_first_not_of("-0123456789 ", c + 1) == std::string::npos) { wide = std::atoi(x.c_str() + c + 1); x.resize(c); }
        std::string t = eval(x).text();
        if (const int more = std::min(160, std::abs(wide)) - strwidth(TStringView(t)); more > 0) t.insert(wide < 0 ? 0 : t.size(), (size_t)more, ' ');
        out += t;
        p = e + 1;
    }
    return out.substr(0, kMostText);
}

// ---------------------------------------------------------------- what a file says

namespace {

struct Row { int n; std::string text; };      // a line, and which it was in the file

std::string said(int n, const std::string& why) { return "line " + std::to_string(n) + ": " + why; }

// The next place in a line: a number, or an {expression} with whatever blanks it has.
bool place1(std::istringstream& in, std::string& out) {
    out.clear();
    in >> std::ws;
    if (in.peek() == '{') {
        for (int deep = 0, c; (c = in.get()) != EOF;) { out += (char)c; deep += c == '{' ? 1 : c == '}' ? -1 : 0; if (!deep) return true; }
        return false;
    }
    in >> out;
    char* end = nullptr;
    return !out.empty() && (std::strtol(out.c_str(), &end, 10), !*end);
}
// `text at 6 1 "words"` and `at 6 1 text "words"` are `at 6 1` and the thing on the next line.
bool twoInOne(const std::string& line, std::string& place, std::string& thing) {
    std::istringstream in(line);
    std::string what, at, x, y, left;
    in >> what;
    if (what == "at") {
        place = what;
        int numbers = 0;
        std::streampos here = in.tellg();
        while (place1(in, x)) { place += " " + x; ++numbers; here = in.tellg(); }
        if (numbers < 2 || numbers > 4 || x.empty() || !std::isalpha((unsigned char)x[0]) || x == "x") return false;
        in.clear();
        in.seekg(here);
        std::getline(in, left);
        thing = trim(left);
        return true;
    }
    if (what != "text" && what != "centre" && what != "big" && what != "button" && what != "box") return false;
    if (!(in >> at) || at != "at" || !place1(in, x) || !place1(in, y)) return false;
    std::getline(in, left);
    left = trim(left);
    if (left.empty() || (what != "button" && what != "box" && left[0] != '"' && left[0] != '{')) return false;      // the words "at 6 1 today"
    place = "at " + x + " " + y;
    thing = what + " " + left;
    return true;
}

// A label written "like this" means the words.
std::string bare(const std::string& s) {
    return s.size() > 1 && s[0] == '"' && s.back() == '"' && std::count(s.begin(), s.end(), '"') == 2 ? s.substr(1, s.size() - 2) : s;
}
// `LABEL as big slab arrow`: how a button looks, off the end of its label. False when what follows is no style.
bool bigLook(const std::string& label, Item& item) {
    const size_t at = label.rfind(" as big");
    if (at == std::string::npos || (at + 7 < label.size() && label[at + 7] != ' ')) return true;
    item.look.style = "push";
    std::istringstream in(label.substr(at + 7));
    for (std::string w; in >> w;) {
        if (w == "arrow") item.look.arrow = true;
        else if (std::find(big::styles().begin(), big::styles().end(), w) != big::styles().end()) item.look.style = w;
        else return false;
    }
    item.text = bare(trim(label.substr(0, at)));
    return !item.text.empty();
}
void swapAll(std::string& s, const std::string& from, const std::string& to) {   // $n, and not the start of $name
    for (size_t p = 0; (p = s.find(from, p)) != std::string::npos;) {
        const char c = p + from.size() < s.size() ? s[p + from.size()] : ' ';
        if (std::isalnum((unsigned char)c) || c == '_') { p += from.size(); continue; }
        s.replace(p, from.size(), to);
        p += to.size();
    }
}
bool opens(const std::string& w) { return w == "box" || w == "row" || w == "if" || w == "menu" || w == "map" || w == "art" || w == "part" || w == "for"; }

// `part NAME a b ... end` with `use NAME 1 "two"`, and `for n = 1 to 12 ... end`, written out in full.
std::string spread(const std::vector<Row>& in, size_t from, size_t to, std::map<std::string, std::pair<std::vector<std::string>, std::vector<Row>>>& parts, std::vector<Row>& out, int deep) {
    if (deep > 8) return "parts go 8 deep at most";
    for (size_t i = from; i < to; ++i) {
        if (out.size() > 1500) return said(in[i].n, "written out in full this is over 1,500 lines");
        std::string rest = in[i].text;
        const std::string what = word(rest);
        if (what == "map" || what == "art") {                 // as they are
            out.push_back(in[i]);
            while (++i < to) { out.push_back(in[i]); if (trim(in[i].text) == "end") break; }
            continue;
        }
        if (what == "use") {
            const std::string name = word(rest);
            const auto p = parts.find(name);
            if (p == parts.end()) return said(in[i].n, "there is no part " + name + ": part " + name + " ... end, above it");
            std::vector<std::string> args;
            bool quoted = false, open = false;
            for (char c : rest + " ") {
                if (c == '"') { quoted = !quoted; if (!open) { args.emplace_back(); open = true; } continue; }
                if (!quoted && (c == ' ' || c == ',')) { open = false; continue; }
                if (!open) { args.emplace_back(); open = true; }
                args.back() += c;
            }
            if (args.size() != p->second.first.size()) return said(in[i].n, "part " + name + " takes " + std::to_string(p->second.first.size()) + " words, not " + std::to_string(args.size()));
            auto body = p->second.second;
            for (auto& l : body) { l.n = in[i].n; for (size_t k = 0; k < args.size(); ++k) swapAll(l.text, "$" + p->second.first[k], args[k]); }
            const std::string err = spread(body, 0, body.size(), parts, out, deep + 1);
            if (!err.empty()) return err;
            continue;
        }
        if (what != "part" && what != "for") { out.push_back(in[i]); continue; }
        size_t e = i + 1;
        for (int d = 1; e < to; ++e) {
            std::string t = in[e].text;
            const std::string w = word(t);
            if (w == "map" || w == "art") { while (++e < to && trim(in[e].text) != "end") {} continue; }
            if (opens(w)) ++d;
            if (w == "end" && --d == 0) break;
        }
        if (e >= to) return said(in[i].n, "this " + what + " has no end");
        if (what == "part") {
            const std::string name = word(rest);
            std::vector<std::string> names;
            while (!rest.empty()) { std::string a = word(rest); if (a[0] == '$') a.erase(0, 1); names.push_back(a); }
            if (!isName(name)) return said(in[i].n, "part NAME a b, then its lines with $a and $b in them, then end");
            parts[name] = {names, std::vector<Row>(in.begin() + (long)i + 1, in.begin() + (long)e)};
        } else {
            char name[32] = "";
            int a = 0, b = 0;
            if (std::sscanf(rest.c_str(), "%24[A-Za-z_0-9] = %d to %d", name, &a, &b) != 3) return said(in[i].n, "for n = 1 to 12, then lines with $n in them, then end");
            for (int n = a; n <= b && n < a + 200; ++n) {
                std::vector<Row> body(in.begin() + (long)i + 1, in.begin() + (long)e);
                for (auto& l : body) swapAll(l.text, std::string("$") + name, std::to_string(n));
                const std::string err = spread(body, 0, body.size(), parts, out, deep + 1);
                if (!err.empty()) return err;
            }
        }
        i = e;
    }
    return "";
}

// What somebody who knows other kits would have written.
std::string instead(const std::string& w) {
    static const std::map<std::string, const char*> known = {
        {"label", "text WORDS"}, {"title", "app NAME, or head WORDS for a bar along the top"}, {"header", "head WORDS"}, {"heading", "big WORDS or head WORDS"}, {"footer", "foot WORDS"}, {"status", "foot WORDS"},
        {"panel", "box TITLE ... end"}, {"frame", "box TITLE ... end"}, {"group", "box TITLE ... end"}, {"window", "app NAME; a box over the rest is: at centre, then box TITLE ... end"}, {"dialog", "at centre, then box TITLE ... end"},
        {"columns", "row ... end puts things side by side"}, {"cols", "row ... end puts things side by side"}, {"column", "box ... end inside a row"}, {"input", "field NAME LABEL"}, {"entry", "field NAME LABEL"},
        {"list", "list NAME = \"one\", \"two\""}, {"textarea", "page NAME ROWS"}, {"editor", "page NAME ROWS"}, {"checkbox", "check NAME LABEL"}, {"radio", "choice NAME \"one\", \"two\""}, {"select", "choice NAME \"one\", \"two\""}, {"progress", "meter A of B"}, {"bar", "meter A of B"}, {"gauge", "meter A of B"},
        {"theme", "colours green"}, {"colors", "colours green"}, {"color", "colour yellow on black"}, {"background", "colours yellow on brown, or ground PATTERN"}, {"grid", "map NAME ... end"}, {"rule", "line"}, {"hr", "line"}, {"space", "gap"},
        {"var", "let NAME = VALUE"}, {"set", "let NAME = VALUE, or NAME = VALUE after a colon"}, {"timer", "every SECONDS : ACTIONS"}, {"on", "when CONDITION : ACTIONS, or key LETTER : ACTIONS"}, {"else", "else goes inside if ... end"}};
    const auto k = known.find(core::lower(w));
    return k == known.end() ? "" : std::string("; write: ") + k->second;
}

}  // namespace

std::string App::parse(const std::string& text) {
    *this = App();
    if (text.size() > kMostSource) return "an app is at most 24,000 letters";
    source = text;
    flips = text.find("flip ") != std::string::npos;
    std::vector<Row> all, rows;
    {
        std::istringstream in(text);
        std::string raw;
        int k = 0;
        bool plain = false;                                   // in a drawing or a map
        while (std::getline(in, raw)) {
            if (++k > (int)kMostLines) return said(k, "an app is at most 800 lines: `for` and `part` write lines that are alike once");
            while (!raw.empty() && raw.back() == '\r') raw.pop_back();
            if (std::string t = raw; word(t) == "tile")       // a tile that is a \, or looks like one
                for (const char* b : {"\"\\\\\"", "\"\\\""}) if (const size_t q = raw.find(b), z = q + std::string(b).size(); q != std::string::npos && q < raw.find(" : ") && (z >= raw.size() || raw[z] == ' ')) { raw.replace(q, std::string(b).size(), "\"\x02\""); break; }
            std::string t = raw;
            const std::string first = word(t);
            if (plain ? trim(raw) == "end" : first == "art" || first == "map") plain = !plain;
            // \" in words is a quote, kept as \x01 until it is shown. Words may end in a \ too: "/| |\\", or "/| |\" when a quote would be missing.
            if (!plain) for (size_t q = 0; (q = raw.find("\\\\\"", q)) != std::string::npos;) raw.replace(q, 3, "\\\x03");
            size_t last = std::string::npos;
            for (size_t q; (q = raw.find("\\\"")) != std::string::npos; last = q) raw.replace(q, 2, "\x01");
            std::replace(raw.begin(), raw.end(), '\x03', '"');
            if (!plain && last != std::string::npos && first != "#" && std::count(raw.begin(), raw.end(), '"') % 2) raw.replace(last, 1, "\\\"");
            all.push_back({k, raw});
        }
        std::map<std::string, std::pair<std::vector<std::string>, std::vector<Row>>> parts;
        {                                                     // the parts first, wherever they were written
            std::vector<Row> first, then;
            int deep = 0;
            bool plain = false;                               // in a drawing or a map
            for (const auto& l : all) {
                std::string t = l.text;
                const std::string w = word(t);
                const bool top = !deep && !plain && w == "part";
                if (deep || top) first.push_back(l); else then.push_back(l);
                if (plain) { plain = trim(l.text) != "end"; continue; }
                if (w == "art" || w == "map") { plain = true; continue; }
                if (top || (deep && opens(w))) ++deep;
                else if (deep && w == "end") --deep;
            }
            all = first;
            all.insert(all.end(), then.begin(), then.end());
        }
        const std::string err = spread(all, 0, all.size(), parts, rows, 0);
        if (!err.empty()) return err;
    }
    int n = 0;
    auto bad = [&n](const std::string& why) { return said(n, why); };
    struct Open { int item, line; Ink colour; std::string what, by; };
    std::vector<Open> blocks;                                 // the ones that have no end yet
    int edge = -1;                                            // the last `edge`
    Ink now;                                                  // the last `colour` in this block
    struct { bool on = false, middle = false; int x = 0, y = 0, w = 0, h = 0; std::string xBy, yBy; } at;
    std::string nowBy;                                        // the same when an expression says it
    std::map<std::string, Ink> dyes;
    std::map<std::string, std::vector<Map::Sign>> signs;
    std::string swallowed;                                    // what a drawing took that looks like a line of the app
    auto add = [&](Item& i) {
        i.up = blocks.empty() ? -1 : blocks.back().item;
        if (i.kind != Item::If && i.kind != Item::Row) { i.colour = now; i.colourBy = nowBy; }
        i.edge = edge;
        if (i.kind == Item::Art) i.dyes = dyes;
        if (at.on) { i.placed = true; i.middle = at.middle; i.px = at.x; i.py = at.y; i.pw = at.w; i.ph = at.h; i.pxBy = at.xBy; i.pyBy = at.yBy; at.on = false; }
        items.push_back(i);
    };
    auto open = [&](Item& i, const std::string& what) { add(i); blocks.push_back({(int)items.size() - 1, n, now, what, nowBy}); if (i.kind == Item::Box) { now = Ink(); nowBy.clear(); } };
    auto many = [&](const std::string& s, std::vector<std::string>& out) {      // "one", "two": or one, two
        for (const auto& part : split(s, ",")) out.push_back(part[0] == '"' ? bare(part) : part);
    };
    for (size_t r = 0; r < rows.size(); ++r) {
        n = rows[r].n;
        std::string place, thing;
        if (twoInOne(rows[r].text, place, thing)) { rows[r].text = place; rows.insert(rows.begin() + r + 1, Row{n, thing}); }
        std::string rest = trim(rows[r].text);
        if (rest.empty() || rest[0] == '#') continue;
        const std::string what = word(rest);
        // The part after " : " is what happens; a label with no action is a label.
        static const char* const acting[] = {"touch", "button", "every", "when", "key", "start", "field", "check", "show", "item", "tabs", "choice", "table", "tile", "do"};
        size_t colon = std::string::npos, after = 1;
        if (std::find(std::begin(acting), std::end(acting), what) != std::end(acting)) {
            colon = what == "start" && rest[0] == ':' ? 0 : outside(rest, " : ");
            if (colon != std::string::npos && colon) after = 3;
            else if (colon == std::string::npos && what != "tile") colon = outside(rest, ":");
        }
        const bool acts = colon != std::string::npos, newList = what == "let" && rest.compare(0, 5, "list ") == 0 && trim(rest.substr(5))[0] != '=';
        const std::string label = trim(acts ? rest.substr(0, colon) : rest), act = acts ? trim(rest.substr(colon + after)) : "";
        Item item;
        item.line = n;
        item.act = act;
        item.text = bare(label);
        if (what == "end") {
            if (blocks.empty()) { if (r + 1 >= rows.size()) continue; return bad("this end closes nothing"); }      // some end the whole app too
            now = blocks.back().colour;
            nowBy = blocks.back().by;
            blocks.pop_back();
            if (at.on) return bad("at is for the thing on the next line, and there is none");
        }
        else if (what == "app") title = rest.find('{') == std::string::npos ? ww::clipText(bare(rest), 40) : bare(rest);
        else if (what == "about") about = ww::clipText(rest, 200);
        else if (what == "by") by = ww::clipText(rest, 40);
        else if (what == "from") from = ww::clipText(rest, 40);
        else if (what == "size" && rest == "full") whole = true;
        else if (what == "size") { sized = true; std::sscanf(rest.c_str(), "%d%*[ x,]%d", &width, &height); width = std::max(16, std::min(160, width)); height = std::max(0, std::min(60, height)); }
        else if (what == "can") can = ww::Scopes(can.words() + " " + rest);      // two lines add up
        else if (what == "colours") {
            if (rest.find('{') != std::string::npos) { schemeBy = rest; coloured = true; schemeOf("night", scheme); continue; }
            if (!schemeOf(rest, scheme)) return bad("colours is one of green cyan magenta red yellow brown blue blues grey phosphor amber night, or two colours such as: yellow on brown");
            coloured = true;
        } else if (what == "colour") {
            nowBy.clear();
            if (rest.find('{') != std::string::npos) { nowBy = rest; now = Ink(); continue; }
            if (!inkOf(rest, now)) return bad("no colour \"" + rest + "\": black blue green cyan red magenta brown grey, dark grey, bright green and so on, yellow, white; as: yellow on red");
        } else if (what == "tint") {                          // tint OOPS bright red: lines of a list that have the word
            std::string words = rest;
            const size_t e = !words.empty() && words[0] == '"' ? words.find('"', 1) : std::string::npos;
            const std::string which = e == std::string::npos ? word(words) : words.substr(1, e - 1);
            if (e != std::string::npos) words = trim(words.substr(e + 1));
            Ink i;
            if (which.empty() || words.empty() || !inkOf(words, i)) return bad("tint WORD COLOUR: lines of a list, table or feed that have the word are in that colour: tint OOPS bright red");
            tints.push_back({which, i});
        } else if (what == "edge") {                          // edge yellow: the frames of the boxes after it
            Ink i;
            if (!inkOf(rest, i)) return bad("edge COLOUR, for the frames of the boxes after it: edge yellow");
            edge = i.ink;
        } else if (what == "snug") {
            if (blocks.empty() || blocks.back().what != "box") return bad("snug goes inside a box: it is then no taller than what is in it");
            items[(size_t)blocks.back().item].snug = true;
        } else if (what == "calc") {                          // calc total = sum(jobs) * 2
            const size_t eq = rest.find('=');
            const std::string name = trim(rest.substr(0, eq));
            if (!isName(name) || eq == std::string::npos) return bad("calc NAME = EXPRESSION, worked out each time it is read");
            if (has(name)) return bad(name + " is there already");
            sums[name] = trim(rest.substr(eq + 1));
        } else if (what == "ground") {                        // ground PATTERN [INK on PAPER]
            std::string words = rest;
            Ink plain;
            if (rest.find('{') != std::string::npos) { ground = " "; groundBy = rest; continue; }
            if (inkOf(rest, plain) && plain.ink >= 0 && plain.paper < 0) { ground = " "; groundInk = {plain.ink, plain.ink}; continue; }
            ground = bare(word(words));
            if (ground.empty()) return bad("ground PATTERN, such as: ground \xE2\x96\x91");
            if (!inkOf(words, groundInk)) return bad("ground PATTERN blue on cyan");
        } else if (what == "at") {
            at = {};
            at.on = true;
            std::string words = rest;
            if (words.rfind("cent", 0) == 0 || words.rfind("middle", 0) == 0) { word(words); at.middle = true; std::sscanf(words.c_str(), "%d%*[ x,]%d", &at.w, &at.h); }
            else if (words.find_first_not_of("-0123456789 ,x") != std::string::npos) {      // where it is changes: at 6 {17 - f * 3}
                std::string flat;
                for (char c : words) flat += c == '{' ? '(' : c == '}' ? ')' : c;
                const auto a = argsOf(flat);
                if (a.size() < 2) return bad("at X Y; both may be {expressions}");
                at.xBy = a[0]; at.yBy = a[1];
                if (a.size() > 2) at.w = std::atoi(a[2].c_str());
                if (a.size() > 3) at.h = std::atoi(a[3].c_str());
            }
            else if (std::sscanf(words.c_str(), "%d%*[ ,]%d%*[ ,]%d%*[ x,]%d", &at.x, &at.y, &at.w, &at.h) < 2) return bad("at X Y [WIDTH HEIGHT], or at centre [WIDTH HEIGHT], for the thing on the next line");
        }
        else if (what == "keep" || (what == "let" && !newList)) {
            const size_t eq = rest.find('=');
            const std::string name = trim(rest.substr(0, eq));
            if (!isName(name)) return bad("a value needs a name of letters: " + name);
            if (has(name)) return bad(name + " is there already");
            std::string err;
            values[name] = eq == std::string::npos ? Value() : eval(trim(rest.substr(eq + 1)), &err);
            if (!err.empty()) return bad(err);
            written[name] = rest;
            if (what == "keep") keeps.push_back(name);
        } else if (what == "list" || what == "let") {         // list jobs = "one", "two"; let list: new each time
            if (what == "let") word(rest);
            const size_t eq = rest.find('=');
            const std::string name = trim(rest.substr(0, eq));
            if (!isName(name)) return bad("a list needs a name of letters: " + name);
            if (has(name)) return bad(name + " is there already");
            std::string all = eq == std::string::npos ? "" : trim(rest.substr(eq + 1));
            while (!all.empty() && all.back() == ',' && r + 1 < rows.size()) all += " " + trim(rows[++r].text);      // it goes on
            List& l = lists[name];
            for (const auto& part : commas(all)) {
                std::string err;
                l.items.push_back(eval(part, &err).text());
                l.ticked.push_back(false);
                if (!err.empty()) return bad(err);
                if (l.items.size() > kMostItems) return bad("a list holds 300 at most");
            }
            written[name] = all;
            if (what == "list") keeps.push_back(name);
        } else if (what == "text" || what == "centre" || what == "center") { item.kind = Item::Text; item.centred = what != "text"; add(item); }
        else if (what == "big") { item.kind = Item::Big; item.rows = 3; add(item); }
        else if (what == "ticker") { item.kind = Item::Ticker; clock = true; add(item); }
        else if (what == "dye" && rest.empty()) dyes.clear();
        else if (what == "dye") {                             // dye "~" bright blue
            std::string words = rest;
            const size_t e = words.size() && words[0] == '"' ? words.find('"', 1) : std::string::npos;
            const std::string which = e == std::string::npos ? word(words) : words.substr(1, e - 1);
            if (e != std::string::npos) words = trim(words.substr(e + 1));
            Ink ink;
            if (which.empty() || !inkOf(words, ink)) return bad("dye \"LETTERS\" COLOUR, above the drawing: dye \"~\" bright blue");
            for (size_t i = 0; i < which.size();) { size_t k = 1; while (i + k < which.size() && ((unsigned char)which[i + k] & 0xC0) == 0x80) ++k; dyes[which.substr(i, k)] = ink; i += k; }
        }
        else if (what == "do") {
            if (!isName(label) || act.empty()) return bad("do NAME : ACTIONS, and then `do NAME` as an action");
            deeds[label] = act;
            deedLines[label] = n;
        }
        else if (what == "head") { item.kind = Item::Head; add(item); }
        else if (what == "foot") { item.kind = Item::Foot; add(item); }
        else if (what == "line") { item.kind = Item::Line; add(item); }
        else if (what == "gap") { item.kind = Item::Gap; item.rows = std::max(1, std::min(40, rest.empty() ? 1 : std::atoi(rest.c_str()))); add(item); }
        else if (what == "box") { item.kind = Item::Box; open(item, what); }
        else if (what == "row") {
            item.kind = Item::Row;
            item.text.clear();
            std::istringstream in(rest);
            for (std::string w; in >> w;) item.widths.push_back(std::max(0, std::min(160, std::atoi(w.c_str()))));
            open(item, what);
        } else if (what == "if") {
            if (rest.empty()) return bad("if CONDITION, then what is to be seen when it is true, then end");
            item.kind = Item::If;
            item.a = rest;
            item.text.clear();
            open(item, what);
        } else if (what == "else") {
            if (blocks.empty() || blocks.back().what != "if") return bad("else goes inside if ... end");
            Item other;
            other.kind = Item::If;
            other.line = n;
            other.a = "not (" + items[(size_t)blocks.back().item].a + ")";
            blocks.pop_back();
            open(other, "if");
        } else if (what == "menu") {
            if (!blocks.empty()) return bad("a menu is not inside anything");
            item.kind = Item::Menu;
            open(item, what);
        } else if (what == "item") {
            if (blocks.empty() || blocks.back().what != "menu") return bad("an item goes inside menu TITLE ... end");
            if (label.empty() || act.empty()) return bad("item LABEL : what it does");
            item.kind = Item::Entry;
            add(item);
        } else if (what == "button") {
            if (label.empty() || act.empty()) return bad("a button is: button LABEL : what it does");
            item.kind = Item::Button;
            if (!bigLook(label, item)) return bad("a big button is: button LABEL as big STYLE arrow : ACTIONS; STYLE is one of small push key window line slab block sign");
            add(item);
        } else if (what == "field" || what == "check") {      // field name Its label : what Enter does
            item.kind = what == "field" ? Item::Field : Item::Check;
            std::string words = label;
            item.name = word(words);
            item.text = bare(words);
            if (!isName(item.name)) return bad("a " + what + " is: " + what + " name Its label");
            if (lists.count(item.name)) return bad(item.name + " is a list");
            if (!values.count(item.name)) values[item.name] = what == "field" ? Value(std::string()) : Value(0.0);
            add(item);
        } else if (what == "page") {                          // page letter 8: many lines to write in
            std::string words = rest;
            item.kind = Item::Page;
            item.name = word(words);
            item.text.clear();
            item.rows = std::max(1, std::min(50, words.empty() ? 8 : std::atoi(words.c_str())));
            if (!isName(item.name) || lists.count(item.name)) return bad("page NAME ROWS: many lines to write in; NAME is a value, with \\n between its lines");
            if (!values.count(item.name)) values[item.name] = Value(std::string());
            add(item);
        } else if (what == "tabs" || what == "choice") {      // tabs page "Log", "Files"
            item.kind = what == "tabs" ? Item::Tabs : Item::Choice;
            std::string words = label;
            item.name = word(words);
            if (words[0] == '=') words = trim(words.substr(1));
            many(words, item.options);
            if (!isName(item.name) || item.options.size() < 2) return bad(what + " NAME \"one\", \"two\"; NAME is then the one that is chosen");
            if (lists.count(item.name)) return bad(item.name + " is a list");
            item.rows = what == "tabs" ? 1 : (int)item.options.size();
            item.text.clear();
            if (!values.count(item.name)) values[item.name] = Value(item.options[0]);
            add(item);
        } else if (what == "meter") {
            item.kind = Item::Meter;
            const size_t of = outside(rest, " of ");
            item.a = trim(rest.substr(0, of));
            item.b = of == std::string::npos ? "100" : trim(rest.substr(of + 4));
            add(item);
        } else if (what == "show" || what == "table" || what == "chart" || what == "feed") {      // show jobs 6   table socks 6 Sock, Left, Right
            item.kind = what == "show" ? Item::Show : what == "table" ? Item::Table : what == "feed" ? Item::Feed : Item::Chart;
            std::string words = label;
            item.name = word(words);
            const bool sized = !words.empty() && std::isdigit((unsigned char)words[0]);
            item.rows = sized ? std::max(1, std::min(40, std::atoi(word(words).c_str()))) : 5;
            if (what == "table") {
                many(words, item.options);
                if (item.options.empty()) return bad("table LIST ROWS Heading, Heading; each line of the list is \"cell | cell\"");
                if (!sized && lists.count(item.name)) item.rows = std::max(3, std::min(20, (int)lists[item.name].items.size()));
                ++item.rows;                                  // the headings
            }
            item.text.clear();
            add(item);
        } else if (what == "art" || what == "map") {
            std::vector<std::string> lines;
            const int from = n;
            bool ended = false;
            while (++r < rows.size()) {
                if (trim(rows[r].text) == "end") { ended = true; break; }
                lines.push_back(rows[r].text);
            }
            if (!ended) return bad(what + " goes on until a line that says end");
            for (size_t k = 0; what == "art" && swallowed.empty() && k < lines.size(); ++k) {      // did it forget its own end?
                std::string t = lines[k];
                const std::string w = word(t);
                for (const char* q : {"art", "gap", "centre", "button", "row", "box", "text", "colour", "if", "head", "foot", "show", "field", "big"})
                    if (w == q) { swallowed = ". The drawing at line " + std::to_string(from) + " took line " + std::to_string(from + (int)k + 1) + " (" + ww::clipText(trim(lines[k]), 30) + ") as a part of it: is its own end missing?"; break; }
            }
            if (what == "art") {
                if (lines.size() > 400) return bad("a drawing is 400 rows at most");
                if (rest == "raw" || rest == "centre raw" || rest == "center raw") for (auto& l : lines) for (size_t q = 0; (q = l.find('{', q)) != std::string::npos; q += 2) l.insert(q, "{");
                item.kind = Item::Art;
                item.centred = rest.rfind("cent", 0) == 0;
                item.text.clear();
                item.rows = (int)lines.size();
                for (size_t k = 0; k < lines.size(); ++k) item.text += (k ? "\n" : "") + lines[k];
            } else {
                item.kind = Item::Place;
                item.name = rest;
                item.text.clear();
                if (!isName(rest) || values.count(rest) || lists.count(rest) || maps.count(rest)) return bad("map NAME, then its rows, then end; NAME is a new name of letters");
                const std::string err = parseMap(rest, lines, from);
                if (!err.empty()) return err;
                item.rows = maps[rest].h;
            }
            add(item);
        } else if (what == "tile") {                          // tile g white "&" wander 0.3 : say "Boo"
            std::string words = label;
            if (words.compare(0, 3, "\" \"") == 0) words.replace(0, 3, "space");
            std::string name = bare(word(words));
            if (name == "space") name = " ";
            Tile t;
            t.act = act;
            t.line = n;
            t.solid = name == "#";
            if (name == "@") t.colour.ink = 15;
            std::string colours;
            while (!words.empty()) {
                if (words[0] == '"') {
                    const size_t e = words.find('"', 1);
                    if (e == std::string::npos) return bad("a quote is not closed");
                    t.glyph = words.substr(1, e - 1);
                    words = trim(words.substr(e + 1));
                    continue;
                }
                const std::string w = word(words);
                const Tile::Way way = w == "wander" ? Tile::Wander : w == "chase" ? Tile::Chase : w == "flee" ? Tile::Flee : Tile::Still;
                if (way != Tile::Still) { t.way = way; if (!words.empty() && (std::isdigit((unsigned char)words[0]) || words[0] == '.')) t.seconds = std::max(0.1, std::atof(word(words).c_str())); }
                else if (w == "seek") {
                    t.way = Tile::Seek;
                    t.seconds = 0.3;
                    t.goal = bare(word(words));
                    if (strwidth(TStringView(t.goal)) != 1) return bad("seek LETTER, then the seconds a step takes: tile p yellow seek \"D\" 0.3");
                    if (!words.empty() && (std::isdigit((unsigned char)words[0]) || words[0] == '.')) t.seconds = std::max(0.05, std::atof(word(words).c_str()));
                }
                else if (w == "slow") {
                    t.slow = std::atof(word(words).c_str());
                    if (t.slow < 1) return bad("slow 3: a step onto it is as hard as three, for those who seek");
                }
                else if (w == "sideways") t.sideways = true;
                else if (w == "slide") t.slide = true;
                else if (w == "any") t.any = true;
                else if (t.way != Tile::Still && std::atof(w.c_str()) > 0) t.seconds = std::max(0.05, std::atof(w.c_str()));
                else if (w == "fly" || w == "roll" || w == "pace") {
                    const std::string to = word(words);
                    t.way = to == "left" ? Tile::Left : to == "right" ? Tile::Right : to == "up" ? Tile::Up : to == "down" ? Tile::Down : Tile::Still;
                    if (t.way == Tile::Still) return bad(w + " left, right, up or down, then the seconds a step takes: tile ! yellow fly up 0.1");
                    t.seconds = 0.15;
                    t.course = w == "roll" ? Tile::Roll : w == "pace" ? Tile::Pace : Tile::Fly;
                    if (!words.empty() && (std::isdigit((unsigned char)words[0]) || words[0] == '.')) t.seconds = std::max(0.05, std::atof(word(words).c_str()));
                }
                else if (w == "solid") t.solid = true;
                else if (w == "take") t.take = true;
                else if (w == "push") t.push = true;
                else if (w.size() == 1 || (unsigned char)w[0] >= 0x80) t.glyph = w;
                else colours += w + " ";
            }
            if (name.empty() || strwidth(TStringView(name)) != 1) return bad("tile LETTER, one letter of the map: tile k yellow take : has_key = 1");
            if (!inkOf(colours, t.colour)) return bad("a tile has a colour, a \"letter\" to show, and solid take push wander chase flee seek fly; not \"" + trim(colours) + "\"");
            if (name == "@" && t.colour.ink < 0) t.colour.ink = 15;
            if (t.glyph == "\x02") t.glyph = "\\";
            tiles[name == "\x02" ? "\\" : name] = t;
        } else if (what == "sign") {                          // sign yard 4 2 Kitchen
            std::string words = rest;
            const std::string name = word(words);
            const int x = std::atoi(word(words).c_str()), y = std::atoi(word(words).c_str());
            if (x < 1 || y < 1 || words.empty()) return bad("sign MAP X Y WORDS; the first cell of a map is 1 1");
            Ink colour;                                       // sign yard 4 2 "Kitchen" yellow
            if (const size_t end = words[0] == '"' ? words.find('"', 1) : std::string::npos; end != std::string::npos && end + 1 < words.size()) {
                if (!inkOf(trim(words.substr(end + 1)), colour)) return bad("sign MAP X Y \"WORDS\" COLOUR: sign yard 4 2 \"Kitchen\" yellow on blue");
                words.erase(end + 1);
            }
            signs[name].push_back({x - 1, y - 1, bare(words), colour});
            if (!maps.count(name)) return bad("there is no map " + name + " above this");
        } else if (what == "every") {                         // every 1 if left > 0 : ...
            Every e;
            std::string words = label;
            const double wanted = std::atof(word(words).c_str());
            e.seconds = std::max(kFastest, wanted);
            if (words.compare(0, 3, "if ") == 0) e.when = trim(words.substr(3));
            else if (!words.empty()) return bad("every SECONDS if CONDITION : what happens");
            if (wanted > 0 && wanted < kFastest) return bad("every 0.04 is the fastest, a frame of a film");
            e.act = act;
            e.line = n;
            if (act.empty()) return bad("every SECONDS : what happens");
            every.push_back(e);
        } else if (what == "when") {
            if (label.empty() || act.empty()) return bad("when CONDITION : what happens");
            when.push_back(When{label, act, false, n});
        } else if (what == "touch") {
            if (!label.empty() || act.empty()) return bad("touch : what happens, with touchx and touchy; touching is 1 while the button is held");
            keys.push_back(Key{"touch", act, n});             // a key no keyboard has
            for (const char* v : {"touchx", "touchy", "touching"}) values.emplace(v, Value(0.0));
        } else if (what == "key") {
            if (label.empty() || act.empty()) return bad("key LETTER : what happens");
            keys.push_back(Key{lower(bare(label)), act, n});
        } else if (what == "start") atStart = act;
        else if (what == "limit") {                           // on a line of its own it always holds
            const size_t gap = rest.find_first_of(", ");
            if (gap == std::string::npos || !lists.count(rest.substr(0, gap))) return bad("limit LIST 40, below its list line");
            when.push_back(When{"count(" + rest.substr(0, gap) + ") > (" + trim(rest.substr(gap + 1)) + ")", "limit " + rest, false, n});
        }
        else return bad("an app has no \"" + what + "\"" + instead(what));
    }
    if (!blocks.empty()) return said(blocks.back().line, "this " + blocks.back().what + " has no end" + swallowed);
    if (title.empty()) return "an app starts with: app ITS NAME";
    if (items.empty() && ground.empty() && !coloured) return "there is nothing in the window: write what is seen, or ground for an empty one with a colour";
    for (const auto& l : rows) {                              // a command it may never run would only be missed when nothing happens
        bool quoted = false, begins = false;
        for (size_t p = 0; p < l.text.size(); ++p) {
            const char c = l.text[p];
            if (c == '"') quoted = !quoted;
            if (!quoted && begins && l.text.compare(p, 4, "run ") == 0) {
                std::string words = l.text.substr(p + 4);
                const std::string command = word(words);
                const ww::Scope s = ww::scopeOf(command);
                if (s != ww::Scope::Out && !can.has(s)) return said(l.n, "run " + command + " needs a line of its own: can " + ww::scopeName(s));
            }
            if (c != ' ') begins = !quoted && (c == ':' || c == ';');
        }
    }
    for (auto& s : signs) maps[s.first].signs = s.second;
    for (auto& m : maps)                                      // what moves stands on the floor
        for (int y = 0; y < m.second.h; ++y) for (int x = 0; x < m.second.w; ++x) {
            const std::string c = m.second.at(x, y);
            const Tile& t = tile(c);
            if (c != "@" && !t.push && t.way == Tile::Still) continue;
            m.second.things.push_back({c, x, y, 0, 0, 1});
            m.second.at(x, y) = floorAt(m.second, x, y);
        }
    for (auto& v : values) if (!v.second.isNumber) for (size_t p; (p = v.second.s.find("\\n")) != std::string::npos;) v.second.s.replace(p, 2, "\n");
    if (!values.count("said")) { values["said"] = Value(std::string()); hears = true; }
    firstValues = values;
    firstLists = lists;
    if (!maps.empty() && !values.count("by")) values["by"] = Value(std::string("@"));
    firstMaps = maps;
    return check();
}

// Every mistake in a text, up to eight: the line of each is made harmless and the rest is read again. "" when there is none.
std::string faults(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);) lines.push_back(l);
    std::vector<std::pair<int, std::string>> found;
    for (std::string now = text;;) {
        App a;
        const std::string err = a.parse(now);
        int n = 0;
        if (err.empty()) break;
        if (std::sscanf(err.c_str(), "line %d:", &n) != 1 || n < 1 || n > (int)lines.size()) { if (found.empty()) return err; break; }
        if (std::any_of(found.begin(), found.end(), [n](const auto& f) { return f.first == n; })) break;       // it is not only that line
        found.push_back({n, err});
        std::string rest = lines[(size_t)n - 1];
        const std::string what = word(rest), name = word(rest);
        // What stands in for it keeps the names and the blocks, or lines that are right would be blamed for it.
        if (what == "map" || what == "art" || what == "part" || what == "for" || what == "end" || what == "else" || err.find("has no end") != std::string::npos || found.size() == 8) break;
        std::string& l = lines[(size_t)n - 1];
        if (what == "if") l = "if 1";
        else if (what == "box" || what == "row" || what == "menu") l = what;
        else if (what == "let" && name == "list") l = "let list " + word(rest);
        else if ((what == "let" || what == "keep" || what == "list") && isName(name)) l = what + " " + name;
        else if ((what == "field" || what == "check" || what == "page" || what == "tabs" || what == "choice") && isName(name)) l = "field " + name;
        else if (what == "do" && isName(name)) l = "do " + name + " : said = said";
        else if (what == "text" || what == "centre" || what == "center" || what == "big" || what == "button" || what == "meter" || what == "show" || what == "table" || what == "chart" || what == "feed" || what == "ticker") l = "text .";
        else l = "#";
        now.clear();
        for (const auto& k : lines) now += k + "\n";
    }
    std::sort(found.begin(), found.end());
    std::string out;
    for (const auto& f : found) out += (out.empty() ? "" : "; and ") + f.second;
    return out;
}

bool App::shown(int i) const {
    for (; i >= 0; i = items[(size_t)i].up) if (items[(size_t)i].kind == Item::If && !eval(items[(size_t)i].a).yes()) return false;
    return true;
}

void App::fresh() {
    const auto ink = [this](const std::string& by, Ink& out) { Ink i; if (inkOf(trim(fill(by)), i)) out = i; };
    for (auto& i : items) {
        if (!i.colourBy.empty()) ink(i.colourBy, i.colour);
        if (!i.pxBy.empty()) { i.px = (int)std::floor(eval(i.pxBy).number()); i.py = (int)std::floor(eval(i.pyBy).number()); }
    }
    if (!schemeBy.empty()) { Scheme s; if (schemeOf(trim(fill(schemeBy)), s)) scheme = s; }
    if (!groundBy.empty()) { Ink g; ink(groundBy, g); groundInk = g.paper < 0 ? Ink{g.ink, g.ink} : g; }
}

std::string App::pressed(int i, const std::string& option) {
    const Item it = items[(size_t)i];
    set(it.name, Value(option));
    settle();
    return it.act.empty() ? "" : act(it.act);
}

// Every expression and every action is read once with nothing let out, so a mistake shows before the window opens.
std::string App::check() {
    struct Reading { Reading() { ++reading; } ~Reading() { --reading; } } const quiet;
    std::string err;
    auto at = [](int line, const std::string& why) { return "line " + std::to_string(line) + ": " + why; };
    auto wellFilled = [&](const std::string& t) {
        for (size_t p = 0; (p = t.find('{', p)) != std::string::npos && err.empty();) {
            if (p + 1 < t.size() && t[p + 1] == '{') { p += 2; continue; }
            const size_t e = t.find('}', p);
            if (e == std::string::npos) break;
            std::string x = t.substr(p + 1, e - p - 1);
            if (const size_t c = x.rfind(':'); c != std::string::npos && c + 1 < x.size() && x.find_first_not_of("-0123456789 ", c + 1) == std::string::npos) x.resize(c);
            eval(x, &err);
            for (const char* f : {"clock(", "second(", "minute(", "hour("}) if (x.find(f) != std::string::npos) clock = true;
            p = e;
        }
    };
    for (const auto& x : sums) { eval(x.second, &err); if (!err.empty()) return "calc " + x.first + ": " + err; }
    for (const auto& i : items) {
        if ((i.kind == Item::Show || i.kind == Item::Table || i.kind == Item::Chart || i.kind == Item::Feed) && !lists.count(i.name)) return at(i.line, "there is no list " + i.name + ": list " + i.name + " = \"one\", \"two\"");
        if (i.kind == Item::If) eval(i.a, &err);
        if (i.kind == Item::Meter) { eval(i.a, &err); if (err.empty()) eval(i.b, &err); }
        else wellFilled(i.text);
        if (err.empty()) wellFilled(i.colourBy);
        if (err.empty() && !i.colourBy.empty()) { Ink t; if (!inkOf(trim(fill(i.colourBy)), t)) return at(i.line, "that makes \"" + trim(fill(i.colourBy)) + "\", which is no colour"); }
        if (err.empty() && !i.pxBy.empty()) { eval(i.pxBy, &err); if (err.empty()) eval(i.pyBy, &err); }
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
            std::string rest = trim(part.substr(0, f)), first = rest;
            if (word(first) == "after") { word(first); rest = first; }
            e = copy.act(rest);
            if (!e.empty()) return e;
        }
        return std::string();
    };
    if (deedsDeep == 0) for (const auto& d : deeds) if (!(err = tryAct(d.second)).empty()) return at(deedLines[d.first], err);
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
    for (const auto& t : tiles) if (!t.second.act.empty() && !(err = tryAct(t.second.act)).empty()) return at(t.second.line, err);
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
        const bool sets = !rest.empty() && rest[0] == '=' && (rest.size() < 2 || rest[1] != '=');      // a value may be called tick
        if (!sets && what == "after") {                       // after 2 who = "somebody"
            const double secs = std::atof(word(rest).c_str());
            if (rest.empty()) return "after SECONDS ACTION";
            if (later.size() < 100) later.push_back({at + std::max(0.0, secs), rest});
            continue;
        }
        if (!sets && what == "flip") {                        // flip row = "LAST TRAIN": like the board of a station
            const std::string name = word(rest);
            if (!values.count(name) || rest.empty() || rest[0] != '=') return "flip NAME = EXPRESSION, and let NAME = \"\" makes the NAME";
            const std::string to = eval(trim(rest.substr(1)), &err).text();
            if (!err.empty()) return err;
            if (flaps.empty()) nextFlap = at;
            flaps[name] = upper(to);
            continue;
        }
        if (!sets && what == "say") {
            saying = eval(rest, &err).text();
            if (!err.empty()) return err;
            continue;
        }
        if (!sets && what == "do") {
            const auto d = deeds.find(rest);
            if (d == deeds.end()) return "there is no deed " + rest + ": do " + rest + " : ACTIONS makes it";
            if (deedsDeep > 20) return "do " + rest + " goes round for ever: `every 0.1 if ...` does a thing again and again";
            ++deedsDeep;
            err = act(std::string(d->second));
            --deedsDeep;
            if (!err.empty()) return err;
            continue;
        }
        if (!sets && what == "focus") {
            if (rest != "none" && !has(rest) && !maps.count(rest)) return "focus NAME: there is nothing named " + rest + "; focus none leaves them all";
            wanted = rest;
            continue;
        }
        if (!sets && what == "restart") {                              // as it was when it opened; what is kept stays
            for (const auto& f : firstValues) if (std::find(keeps.begin(), keeps.end(), f.first) == keeps.end()) values[f.first] = f.second;
            for (const auto& f : firstLists) if (std::find(keeps.begin(), keeps.end(), f.first) == keeps.end()) lists[f.first] = f.second;
            maps = firstMaps;
            later.clear();
            flaps.clear();
            if (!atStart.empty() && deedsDeep < 5) { ++deedsDeep; err = act(std::string(atStart)); --deedsDeep; if (!err.empty()) return err; }
            continue;
        }
        if (!sets && what == "walk") {                        // walk left: the player of the map that is seen
            const int dx = rest == "left" ? -1 : rest == "right" ? 1 : 0, dy = rest == "up" ? -1 : rest == "down" ? 1 : 0;
            if (!dx && !dy) return "walk left, right, up or down";
            for (size_t i = 0; i < items.size() && deedsDeep < 5; ++i) if (items[i].kind == Item::Place && shown((int)i)) { ++deedsDeep; walk(items[i].name, dx, dy); --deedsDeep; break; }
            continue;
        }
        bool handled = false;
        if (!sets) err = mapAct(what, rest, &handled);
        if (!err.empty()) return err;
        if (handled) continue;
        if (!sets && what == "put") {                                  // put jobs, 2, "words"   put socks, 2, 3, 5
            const auto arg = commas(rest);
            const auto l = arg.empty() ? lists.end() : lists.find(arg[0]);
            if (l == lists.end() || arg.size() < 3 || arg.size() > 4) return "put LIST, LINE, WORDS or put LIST, LINE, COLUMN, WORDS";
            std::vector<Value> v;
            for (size_t i = 1; i < arg.size(); ++i) { v.push_back(eval(arg[i], &err)); if (!err.empty()) return err; }
            const int i = (int)v[0].number() - 1;
            if (i < 0 || i >= (int)l->second.items.size()) continue;
            std::string& row = l->second.items[(size_t)i];
            if (v.size() == 2) row = ww::clipText(v[1].text(), 200);
            else {
                auto c = cellsOf(row);
                const int k = std::max(1, std::min(20, (int)v[1].number()));
                if ((int)c.size() < k) c.resize((size_t)k);
                c[(size_t)k - 1] = v[2].text();
                row.clear();
                for (size_t j = 0; j < c.size(); ++j) row += (j ? " | " : "") + c[j];
            }
            changed = true;
            continue;
        }
        if (!sets && what == "ring") { if (ring) ring(); continue; }
        if (!sets && (what == "add" || what == "top" || what == "limit" || what == "sort" || what == "drop" || what == "clear" || what == "tick")) {
            const std::string name = word(rest);
            const auto l = lists.find(name);
            if (what == "clear" && l == lists.end() && values.count(name)) { set(name, values[name].isNumber ? Value(0.0) : Value(std::string())); continue; }
            if (l == lists.end()) return "there is no list " + name;
            List& list = l->second;
            if (what == "limit") {                            // limit tide 40: the oldest go
                const size_t most = (size_t)std::max(0.0, eval(rest, &err).number());
                if (!err.empty()) return err;
                while (list.items.size() > most) {
                    if (list.head) { list.items.pop_back(); list.ticked.pop_back(); }
                    else { list.items.erase(list.items.begin()); list.ticked.erase(list.ticked.begin()); }
                }
                list.at = std::max(0, std::min(list.at, (int)list.items.size() - 1));
            } else if (what == "top") {                       // top log what: the same, at the head of it
                const std::string t = eval(rest, &err).text();
                if (!err.empty()) return err;
                if (trim(t).empty()) continue;
                list.items.insert(list.items.begin(), ww::clipText(t, 200));
                list.ticked.insert(list.ticked.begin(), false);
                if (list.items.size() > kMostItems) { list.items.pop_back(); list.ticked.pop_back(); }
                list.at = 0;
                list.head = true;
            } else if (what == "add") {                       // add jobs what
                const std::string t = eval(rest, &err).text();
                if (!err.empty()) return err;
                if (trim(t).empty()) continue;
                if (list.items.size() >= kMostItems) { list.items.erase(list.items.begin()); list.ticked.erase(list.ticked.begin()); }
                list.head = false;
                list.items.push_back(ww::clipText(t, 200));
                list.ticked.push_back(false);
                list.at = (int)list.items.size() - 1;
            } else if (what == "sort") {                      // sort socks, sort socks 2, sort socks 2 down
                bool down = false;
                if (rest.size() >= 4 && rest.compare(rest.size() - 4, 4, "down") == 0) { down = true; rest = trim(rest.substr(0, rest.size() - 4)); }
                const int k = rest.empty() ? 0 : (int)eval(rest, &err).number() - 1;
                if (!err.empty()) return err;
                std::vector<size_t> to(list.items.size());
                for (size_t i = 0; i < to.size(); ++i) to[i] = i;
                const auto key = [&](size_t i) { const auto c = cellsOf(list.items[i]); return k >= 0 && k < (int)c.size() ? c[(size_t)k] : std::string(); };
                std::stable_sort(to.begin(), to.end(), [&](size_t x, size_t y) {
                    if (down) std::swap(x, y);
                    const Value a(key(x)), b(key(y));
                    return a.numeric() && b.numeric() ? a.number() < b.number() : core::lower(a.text()) < core::lower(b.text());
                });
                List now = list;
                for (size_t i = 0; i < to.size(); ++i) { now.items[i] = list.items[to[i]]; now.ticked[i] = list.ticked[to[i]]; }
                list = now;
            } else if (what == "clear") list = List();
            else {                                            // drop jobs, drop jobs 2, drop jobs ticked
                if (what == "drop" && rest == "ticked") {
                    for (size_t i = list.items.size(); i-- > 0;) if (list.ticked[i]) { list.items.erase(list.items.begin() + (long)i); list.ticked.erase(list.ticked.begin() + (long)i); }
                } else {
                    const int i = rest.empty() ? list.at : rest == "last" ? (int)list.items.size() - 1 : rest == "first" ? 0 : (int)eval(rest, &err).number() - 1;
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
        if (!sets && what == "run") {                                  // run open_snake x=2   run send_text id=w1 content="Hello {name}"
            const std::string command = word(rest);
            std::map<std::string, std::string> kv;
            for (const auto& arg : split(rest, " ")) {
                const size_t eq = arg.find('=');
                if (eq == std::string::npos) return "run COMMAND name=value: " + arg;
                std::string v = arg.substr(eq + 1);
                if (v.size() > 1 && v[0] == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
                v = fill(v);
                std::replace(v.begin(), v.end(), '\x01', '"');         // it was \" in the text of the app; a command reads the mark itself
                kv[arg.substr(0, eq)] = v;
            }
            if (!isName(command)) return "run needs a command";
            if (run) if (const std::string no = run(command, kv); !no.empty()) refused = no;     // the rest of the line is done all the same
            continue;
        }
        const size_t eq = part.find('=');
        const std::string name = trim(part.substr(0, eq));
        if (eq == std::string::npos || !isName(name) || (eq + 1 < part.size() && part[eq + 1] == '=')) return "cannot do: " + part + " (name = value, add, top, drop, put, limit, sort, tick, clear, say, after, swap, place, make, leave, reset, do, focus, restart, ring, run)";
        if (sums.count(name)) return name + " is a calc: it is worked out, not set";
        if (!values.count(name)) return "nothing is called " + name + ": let " + name + " = 0 makes it";
        const Value v = eval(trim(part.substr(eq + 1)), &err);
        if (!err.empty()) return err;
        set(name, v);
    }
    settle();
    if (deedsDeep) return "";                                      // the line that asked for this deed says so
    std::string no;
    no.swap(refused);
    return no;
}

void App::answered(const std::string& text) {
    if (hears) values["said"] = Value(text.substr(0, kMostText));      // an app may have a value of that name itself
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
    at = now;
    for (auto& e : every) e.next = now + e.seconds;
    if (!atStart.empty()) act(atStart);
}

void App::goOn(const App& before, double now) {
    at = now;
    auto same = [&](const std::string& name) {
        const auto a = written.find(name);
        const auto b = before.written.find(name);
        return a != written.end() && b != before.written.end() && a->second == b->second;
    };
    for (auto& v : values) { const auto was = before.values.find(v.first); if (was != before.values.end() && same(v.first)) v.second = was->second; }
    for (auto& l : lists) { const auto was = before.lists.find(l.first); if (was != before.lists.end() && same(l.first)) l.second = was->second; }
    auto drawn = [](const Map& a, const Map& b) {                 // the two were written the same
        if (a.w != b.w || a.h != b.h || a.base != b.base || a.things.size() != b.things.size()) return false;
        for (size_t i = 0; i < a.things.size(); ++i) if (a.things[i].tile != b.things[i].tile || a.things[i].x != b.things[i].x || a.things[i].y != b.things[i].y) return false;
        return true;
    };
    for (auto& m : maps) {
        const auto now_ = firstMaps.find(m.first);
        const auto then = before.firstMaps.find(m.first), was = before.maps.find(m.first);
        if (now_ != firstMaps.end() && then != before.firstMaps.end() && was != before.maps.end() && drawn(now_->second, then->second)) m.second = was->second;
    }
    std::vector<bool> taken(before.every.size(), false);
    for (auto& e : every) {
        e.next = now + e.seconds;
        for (size_t i = 0; i < before.every.size(); ++i) {
            const Every& b = before.every[i];
            if (taken[i] || b.seconds != e.seconds || b.when != e.when || b.act != e.act) continue;
            taken[i] = true;
            e.next = b.next;
            break;
        }
    }
    later = before.later;
    for (const auto& f : before.flaps) if (values.count(f.first)) flaps[f.first] = f.second;
    std::string err;
    for (auto& w : when) w.was = eval(w.when, &err).yes();       // what is true already does not happen again
    if (!atStart.empty() && atStart != before.atStart) act(atStart);
}

// The letters on a wheel, in their order. One that is not on it is there at once.
bool App::turn(double now) {
    static const std::string wheel = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:.,-'!?";
    if (flaps.empty() || now < nextFlap) return false;
    if (now - nextFlap > 1) nextFlap = now;                   // after a sleep it does not catch up
    for (; nextFlap <= now; nextFlap += 0.05) for (auto f = flaps.begin(); f != flaps.end();) {
        std::string is = upper(values[f->first].text());
        const std::string& to = f->second;
        if (is.size() < to.size()) is.resize(to.size(), ' ');
        bool there = true;
        for (size_t i = 0; i < is.size(); ++i) {
            const char goal = i < to.size() ? to[i] : ' ';
            if (is[i] == goal) continue;
            const size_t k = wheel.find(is[i]);
            is[i] = k == std::string::npos || wheel.find(goal) == std::string::npos ? goal : wheel[(k + 1) % wheel.size()];
            if (is[i] != goal) there = false;
        }
        set(f->first, Value(there ? to : is));
        f = there ? flaps.erase(f) : std::next(f);
    }
    settle();
    return true;
}

bool App::tick(double now) {
    bool any = false;
    at = now;
    for (size_t i = 0; i < later.size();) {
        if (now < later[i].at) { ++i; continue; }
        const std::string a = later[i].act;
        later.erase(later.begin() + (long)i);
        if (const std::string e = act(a); !e.empty()) wrong = e;
        any = true;
    }
    if (creep(now)) any = true;
    if (turn(now)) any = true;
    // What is due, in the order of its time and then of the lines: a window that ticks slower than they do goes through them
    // round by round, and each line sees every round.
    for (std::vector<int> times(every.size(), 0);;) {
        size_t first = every.size();
        for (size_t i = 0; i < every.size(); ++i)
            if (now >= every[i].next && times[i] < 8 && (first == every.size() || every[i].next < every[first].next - 1e-6)) first = i;
        if (first == every.size()) break;
        auto& e = every[first];
        ++times[first];
        e.next = now - e.next > 5 ? now + e.seconds : e.next + e.seconds;   // after a sleep it goes on, it does not catch up
        if (!e.when.empty() && !eval(e.when).yes()) continue;
        if (const std::string err = act(e.act); !err.empty()) wrong = err;
        any = true;
    }
    return any || clock;
}

// ---------------------------------------------------------------- what is kept

std::string App::kept() const {
    std::string out;
    auto line = [](const std::string& s) { std::string t; for (char c : s) if (c == '\n') t += "\\n"; else t += c == '\r' ? ' ' : c; return t; };
    for (const auto& name : keeps) {
        const auto how = written.find(name);                  // how the app set it at first; when that changes, what was kept is old
        if (how != written.end()) out += "#" + name + " " + std::to_string(std::hash<std::string>{}(how->second) % 1000000007) + "\n";
        const auto l = lists.find(name);
        if (l == lists.end()) { out += name + "=" + line(values.at(name).text()) + "\n"; continue; }
        out += name + ":\n";
        for (size_t i = 0; i < l->second.items.size(); ++i) out += std::string(l->second.ticked[i] ? "x " : "- ") + line(l->second.items[i]) + "\n";
    }
    return out;
}

void App::restore(const std::string& text) {
    std::istringstream in(text), first(text);
    std::string s;
    std::vector<std::string> old;
    while (std::getline(first, s)) {
        if (s.size() < 2 || s[0] != '#') continue;
        const size_t b = s.find(' ');
        const std::string name = s.substr(1, b == std::string::npos ? b : b - 1);
        const auto how = written.find(name);
        if (b != std::string::npos && how != written.end() && s.substr(b + 1) != std::to_string(std::hash<std::string>{}(how->second) % 1000000007)) old.push_back(name);
    }
    const auto gone = [&](const std::string& name) { return std::find(old.begin(), old.end(), name) != old.end(); };
    List* list = nullptr;
    while (std::getline(in, s)) {
        if (list && s.size() > 1 && (s[0] == '-' || s[0] == 'x') && s[1] == ' ') {
            if (list->items.size() < kMostItems) { list->items.push_back(s.substr(2)); list->ticked.push_back(s[0] == 'x'); }
            continue;
        }
        list = nullptr;
        const size_t eq = s.find('=');
        if (!s.empty() && s.back() == ':' && lists.count(s.substr(0, s.size() - 1)) && !gone(s.substr(0, s.size() - 1))) { list = &lists[s.substr(0, s.size() - 1)]; *list = List(); continue; }
        if (eq == std::string::npos || std::find(keeps.begin(), keeps.end(), s.substr(0, eq)) == keeps.end() || gone(s.substr(0, eq)) || lists.count(s.substr(0, eq))) continue;
        std::string t = s.substr(eq + 1);
        for (size_t p; (p = t.find("\\n")) != std::string::npos;) t.replace(p, 2, "\n");
        const Value v(t);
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
        art = art ? t != "end" : t == "art" || t.compare(0, 4, "art ") == 0;
        out += s + "\n";
        if (!put && t.compare(0, 4, "app ") == 0) { out += "from " + ww::clipText(from, 40) + "\n"; put = true; }
    }
    return out;
}

std::string language() {
    return R"(An app is lines of text, at most 800 lines and 24,000 letters; each starts with one of these words. Blocks finish with `end` and go inside one another.

app NAME                    first, always
about ONE SENTENCE
size WIDTH                  in letters, up to 160; it is as tall as what is in it. size WIDTH HEIGHT (up to 60) when it must be taller:
                            WIDTH is inside the frame, HEIGHT is with the frame, so 13 rows of drawing need 15;
                            size full is the whole desk; a window larger than the desk: open_app called=.. x=-1 y=-1 w=84 h=54
                            no frame to be seen: start : run window_frame id=self lines=none
colours green               the look of it all, on a ground of that colour: green cyan magenta red yellow brown blue grey; blues is blue
                            with cyan letters; phosphor, amber and night are green, amber and many colours on black (one name only). Or your own
                            two, letters on ground: colours yellow on brown
colour white on red         for the things after it in this block, a menu bar and head and foot too; `colour yellow` is the letters alone; a bare `colour` ends it. A box
                            is filled with it, a field has it where you type. The 16 are black blue green cyan red magenta
                            brown grey, dark grey, bright blue ... bright magenta, yellow, white
ground green                behind everything instead, letters too; or a pattern: ground ░ blue on cyan
                            Any of these can change as it runs: colour {if(open, "red", "white on blue")}
# WORDS                     a note to yourself. A " inside "words" is \", and a \ at their end is \\

VALUES
let NAME = VALUE            new each time; keep NAME = VALUE is remembered when the window closes
calc NAME = EXPRESSION      follows what it is made of: calc total = tea + cake. A let does not: it has its first value until an action sets it
list NAME = "one", "two"    a list, remembered; let list NAME = ... is new each time. A line with cells is "cell | cell | cell"

WHAT IS SEEN, from the top down
head WORDS   foot WORDS     a bar along the top, along the bottom. {expressions} work in all words you write, in every line here
text WORDS   centre WORDS   words, wrapped when they are long
big WORDS                   large letters, 4 wide 3 tall: A-Z, 0-9 and . , : - + ! ? % / ' " ( ) = & * ; °; others stay small; on more lines when they are long
ticker WORDS                they slide by from right to left, for ever: news
line   gap                  a rule, an empty row
button LABEL : ACTIONS      buttons stand side by side, and go on below when the width runs out
button LABEL as big STYLE : ACTIONS    the same with large letters, 4 to 12 rows tall: easy to hit, for the one or two that matter. STYLE is small push
                            key window line slab block or sign; add `arrow` for a play button: button Play as big slab arrow : playing = 1. One
                            that is too wide becomes push, then small, then plain. Only `colour` changes its colours
field NAME LABEL : ACTIONS  a line to type in; Enter does the actions
page NAME ROWS              many lines to write in, for letters and notes; \n in the value is a new line
check NAME LABEL            a box to tick: NAME is 1 or 0
choice NAME "one", "two" : ACTIONS     pick one; NAME is its words
tabs NAME "one", "two"      the same in a row; use with if. NAME is the first one at the start
show LIST ROWS : ACTIONS    a list to choose from, showing the first cell of each line; chosen(LIST) is the line the cursor is on, as it
                            moves; Enter does the actions
feed LIST ROWS              what was said, wrapped, the newest at the bottom; not to choose from
table LIST ROWS Sock, Left, Right : ACTIONS     the same with columns and headings
tint OOPS bright red        lines of a list, table or feed that have the word OOPS are in that colour
meter A of B                a bar
chart LIST ROWS             upright bars of the last numbers in a list, ROWS tall, the largest as tall as it goes
art ... end                 a drawing, every blank kept; art centre puts it in the middle. {name:12} in any words takes 12 cells whatever name is;
                            {{ is a brace; the other one, }, is written once. `art raw`: every { is a brace, for a drawing from elsewhere
dye "~≈" bright blue        above a drawing: those letters of it, and of the drawings after it, have that colour. One line for each
                            colour; a bare `dye` ends them
menu TITLE ... end          in the bar at the top; in it: item LABEL : ACTIONS

box TITLE ... end           a frame round what is in it. Room that is left over goes to a list, table, feed or page, else to the first box;
                            `snug` inside a box keeps it as tall as what is in it. `edge yellow` colours the frames of the boxes after it
row ... end                 side by side, in equal shares; row 20 * 30 gives widths, * is the rest
if CONDITION ... else ... end     seen only while it is true, and takes no room when it is not: pages, tabs, answers
at X Y   at X Y WIDE TALL   the thing on the next line (or after it: at 6 1 text "hi") goes there, over the rest; at centre 40 with a box is a dialog. {expressions}
                            make it move: at {x} {17 - floor * 3} and then art ... end, and its blanks let the rest show, and its
                            letters stand on what is behind them unless they have a ground of their own

MAPS, seen from above
map yard                    #######
#######                     # is a wall, @ is the player, who walks with the arrow keys
#@..k.D
#######
end
tile k yellow "♪" take : has_key = 1; say "A key"      colour, "letter to show", how it is, ACTIONS for when the player walks on it
tile D brown solid : swap yard "D" "." if has_key       or into it, or it meets the player. How it is, in one or two words:
tile . green on black                                     solid; take (goes when it is met); push; wander, chase, flee and after it
tile G white "Ω" wander 0.3 : say "Sorry"                 the seconds a step takes; fly up 0.1 (goes on until it hits something:
tile ! yellow fly up 0.1                                   what is hit does its ACTIONS, and goes if it is take); roll left 0.3 (comes in
tile o red roll left 0.3 : place yard "@" 2 3              again at the other side, for ever); pace left 0.3 (turns round at walls)
tile @ white on red "☺" sideways                          sideways: the player walks left and right only
tile _ blue on cyan slide                                 slide: ice, the player goes on over it until something is in the way
tile : brown any : become "P" if by == "G"                any: also when a wandering, chasing, fleeing or seeking one walks onto it
tile w yellow seek "D" 0.3                                seek: it goes to the nearest D by the easiest way, also slantwise. At a D the
tile D brown solid : become "h" if by == "w"               ACTIONS of D are done, solid or not: here it turns into an h, which may seek
tile , green any slow 3 : leave "."                       something else. slow 3: a step there is as hard as three. leave: the ground
                                                           under whoever came is that letter now
In ACTIONS of a tile `by` is who came: "@" the player, "G" the G came to the player, "!" a ! hit it; the ACTIONS of tile @ are done when
something flying hits the player. become "P" changes that one alone: the one that came by itself, or the thing the player walked into.
What moves stands on whatever is round it, and a tile with no ground of its own has the floor's.
sign yard 3 2 Kitchen       words on a map; the first cell is 1 1; with a colour: sign yard 3 2 "Kitchen" yellow. Tiles are for every map. The arrows walk in the map that is
seen, with nothing written for it; `walk left` is the same as an action, and `key left : ...` is done instead of walking.
In actions: swap yard "D" "." (every D becomes .; swap yard "D" "." 5 is five of them, by chance)   place yard "C" X Y (moves it there)   make yard "!" X Y (one more)   reset yard
In expressions: x(yard) y(yard) = where the player is, x(yard, "C") for others; left(yard, "k") = how many there are;
on(yard, "C", "P") = how many C stand on a P (a thing hides what it stands on);
see(yard, X, Y) = the letter in that cell; over(yard, "P") = the letter P stands on

WHAT HAPPENS
every SECONDS if CONDITION : ACTIONS      0.04 at the fastest, a frame of a film
when CONDITION : ACTIONS    once, each time it becomes true
key LETTER : ACTIONS        also space enter esc left right up down f1 to f10. Letters go to a field while one is typed in; space goes
                            to `key space` first
touch : ACTIONS             a hand on the window, where no button or field is: when it comes down, and at each cell it goes to while held.
                            touchx touchy = the cell, counted as in `at X Y`; touching is 1 while it is held, so: when not touching : ...
start : ACTIONS             when it opens
ACTIONS are parted by ";" and done one after another; each may end in "if CONDITION", asked when its turn comes:
NAME = EXPRESSION   say "Words, {name}" (a box, until a key)   after 1.5 ACTION   focus NAME (focus none leaves a field)   ring
flip NAME = EXPRESSION      the same, but its letters turn over one by one until they are right, like the board of a station, in capitals;
                            flipping() = how many are still turning
restart (all as it was at first)   do NAME: yours, from a line  do NAME : ACTIONS  and so `do serve if x > 0` does many things on one if
add LIST X   top LIST X (at its head)   drop LIST (the chosen line)   drop LIST 2   drop LIST last   clear NAME   put LIST, 3, X (its third line)
put LIST, LINE, COLUMN, X   limit LIST 40 (the oldest go)   sort LIST   sort LIST 2 down (by column 2)   tick LIST 2   run COMMAND name=value (of the desk; needs `can desk`)
                    id=self is the app's own window: run glide id=self x={x} y=4 ms=500; another is known by its id or its title.
                    The name after `app` is the window's title and may hold {expressions}. Two of one app that talk: open_app called=chat who=wib other=wob title=wib another=1 opens it with values
                    five a second for ever, or eight at once; one that only looks or hears hardly counts,
                    nor does a click: run synth action=note midi=90 dur=15 vel=30 window=0. Of those too soon the last of a
                    kind waits and is done; the others are in `trouble` of app_state
                    a place in 3D with it: run open_land world=hill   run land_line line="say wib \"hello\" at=now" (land_words says all a line can)

EXPRESSIONS  + - * / %  == != < <= > >=  and or not  ( )  "text"; + adds numbers and joins words, & always joins; true is 1, false is 0
if(c, a, b) random(1, 6) chance(20) pick(list) pick("a", "b", "c") floor round(x, 2) abs min max sin len upper lower has(text, part)
window("w3", "x") = where a window is, by its id or its title: x y w h; "" when there is none; window("self", "x") is this one
neighbours() = the ids of the windows that touch this one or lie over it, one blank between; neighbours("left") only on that side (right up
down): run app_set id={neighbours("left")} what=heat to=+1
said = what the last `run` answered, a moment later. field(said, "word") is one thing in it; a word that is not there is trouble. An app that listens:
    every 0.1 : run hear last=1 of=voice; heard = field(said, "word")
    Two that ask at once: run hear of=voice then=listen; run hear of=synth then=boats   does listen when its own answer is in said, and then boats
replace(text, "goat", "cow") = every goat in it a cow   join(l) join(l, ", ") = the lines of a list as one text
fold(text, 19, 2) = the 2nd line of it when no line may be wider than 19, for `big`, which has room for 19 in a window of 80
mid(text, 4, 3) = 3 letters from the 4th   pad(text, 8) pad(text, -8) (blanks after, before) repeat("*", n) plural(n, "sock") = "2 socks" money(x) = 1.50 mmss(65) = 1:05 mmss(65, 2) = 01:05
clock() = 09:41 date() day() hour() minute() second()
count(l) item(l, n) last(l) at(l) = the number of the chosen line, chosen(l) cell(l, LINE, COLUMN) sum(l) sum(l, COLUMN) find(l, text: a first cell that is it comes first) ticked(l)
total(l, abs(c2 - c3)) adds that up over the lines, c1 c2 ... their cells

AGAIN AND AGAIN
for n = 1 to 12 ... end     its lines 12 times, $n in them is the number, even in names: let open$n = 0
part door n what ... end    then: use door 7 "a hat"     its lines, with 7 for $n and a hat for $what, anywhere in them, no quotes added

EXAMPLE
app Tea hatch
colours yellow on brown
size 60
let sugars = 1
let who = ""
list orders
head THE HATCH
row 26 *
box Order
field who For whom
text Sugars: {sugars}
button + : sugars = sugars + 1
button - : sugars = max(0, sugars - 1)
button Order : add orders "{who}, {sugars} sugars" if who != ""; say "Who is it for?" if who == ""
end
box Orders
show orders 6
end
end
foot {count(orders)} waiting
)";
}

}  // namespace deskapp
