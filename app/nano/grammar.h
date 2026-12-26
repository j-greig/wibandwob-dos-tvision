// The command language the small model writes, and which word may come next in it (docs/ask.md). The table of verbs and sets
// is not here: it comes with the model (tools/local_agent/nano/grammar.py), so the two cannot disagree.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

namespace nano {

using Words = std::vector<std::string>;
extern const char* const kEnd;                            // the word that ends a program
Words split(const std::string& s);                        // at spaces

struct Table {
    std::map<std::string, Words> sets, verbs;             // verb -> its pattern
};

class Constraint {
public:
    explicit Constraint(const Table& t) : table(t), stack{"first"} {}
    bool ok(const std::string& word) const;               // may it come next?
    bool feed(const std::string& word);                   // it does; false when it may not
private:
    bool takes(const std::string& symbol, const std::string& word) const;
    void push(const Words& symbols) { stack.insert(stack.end(), symbols.rbegin(), symbols.rend()); }
    const Table& table;
    Words stack, vars;
    std::set<std::string> texts;                          // variables that hold a window with text in it
};

// "" for a program the language takes, else what is wrong with it.
std::string wrong(const Table& t, const Words& program);

}  // namespace nano
