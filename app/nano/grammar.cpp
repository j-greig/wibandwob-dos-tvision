// The language of tools/local_agent/nano/grammar.py, symbol for symbol: grammar.h.
#include "grammar.h"

#include <algorithm>
#include <cctype>

namespace nano {

const char* const kEnd = "</s>";

namespace {
const size_t kVars = 8;                                   // $a to $h
std::string var(size_t i) { return std::string("$") + (char)('a' + i); }
bool in(const Words& w, const std::string& s) { return std::find(w.begin(), w.end(), s) != w.end(); }
bool number(const std::string& s) { return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); }); }
bool nullable(const std::string& s) { return s == "?t" || s == "L*"; }
const Words kKinds = {"type", "title", "front", "only", "all", "text", "narrower", "wider"};
const Words kTextKinds = {"type", "title", "only", "front", "text"};
}  // namespace

Words split(const std::string& s) {
    Words out;
    std::string word;
    for (char c : s + " ") {
        if (c == ' ' || c == '\n' || c == '\t') { if (!word.empty()) out.push_back(word); word.clear(); }
        else word += c;
    }
    return out;
}

bool Constraint::takes(const std::string& s, const std::string& t) const {
    if (s == "first" || s == "verb") return table.verbs.count(t) || (t == kEnd && s == "verb");
    if (s == "sep") return t == ";" || t == kEnd;
    if (s == "+v" || s == "+e") return vars.size() < kVars && t == var(vars.size());
    if (s[0] == '@') { const auto it = table.sets.find(s.substr(1)); return it != table.sets.end() && in(it->second, t); }
    if (s == "s") return t == "\"";
    if (s == "s1") return t != "\"" && t != ";" && t != kEnd;
    if (s == "s2") return t != ";" && t != kEnd;
    if (s == "S" || s == "L1") return t == "[" || in(vars, t);
    if (s == "E") return t == "[" || texts.count(t);
    if (s == "Sk") return in(kKinds, t);
    if (s == "Ek") return in(kTextKinds, t);
    if (s == "D") return number(t);
    if (s == "N") return number(t) || t == "=";
    if (s == "?t") return t == "title";
    if (s == "L") return t == "in" || takes("S", t);
    if (s == "L*") return t == "|" || takes("S", t);
    return s == t;                                        // "]" and "text_editor" stand for themselves
}

bool Constraint::ok(const std::string& t) const {
    for (auto s = stack.rbegin(); s != stack.rend(); ++s) {
        if (takes(*s, t)) return true;
        if (!nullable(*s)) return false;
    }
    return false;
}

bool Constraint::feed(const std::string& t) {
    while (!stack.empty() && !takes(stack.back(), t) && nullable(stack.back())) stack.pop_back();
    if (stack.empty() || !takes(stack.back(), t)) return false;
    const std::string s = stack.back();
    stack.pop_back();
    if (s == "first" || s == "verb") {
        if (t != kEnd) { push({"sep"}); push(table.verbs.at(t)); }
    } else if (s == "sep") {
        if (t == ";") push({"verb"});
    } else if (s == "+v" || s == "+e") {
        vars.push_back(t);
        if (s == "+e") texts.insert(t);
    } else if (s == "@types") {
        // only `open` names a type outside a selector, and its variable is the last one made
        if (t == "text_editor" && (stack.empty() || stack.back() != "]")) texts.insert(vars.back());
    } else if (s == "s" || s == "?t") {
        push({s == "s" ? "s1" : "s"});
    } else if (s == "s1" || s == "s2") {
        if (s == "s1" || t != "\"") push({"s2"});
    } else if (s == "S" || s == "E") {
        if (t == "[") push({s + "k"});
    } else if (s == "Sk" || s == "Ek") {
        push({"]"});
        if (t == "type") push({s == "Sk" ? "@types" : "text_editor"});
        else if (t == "title") push({"s"});
        else if (t == "narrower" || t == "wider") push({"D"});
    } else if (s == "L" || s == "L1" || s == "L*") {
        if (t == "in") push({"@halves", "L1"});
        else if (t == "|") push({"L1"});
        else if (t == "[") push({"Sk", "L*"});
        else push({"L*"});
    }
    return true;
}

std::string wrong(const Table& table, const Words& program) {
    Constraint c(table);
    for (const auto& w : program) if (!c.feed(w)) return "\"" + w + "\" cannot come there";
    return c.ok(kEnd) ? "" : "it stops in the middle";
}

}  // namespace nano
