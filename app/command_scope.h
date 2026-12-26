// How far a command reaches. One list for everybody who runs commands for somebody else: a visitor's token
// (docs/agent-api.md), a button in an app that came from another desk, a sentence given to the small model, a job in the
// night and a tape being replayed. A command nobody put on the list is `out`, so a new one is refused to all of them
// until somebody has thought about it.
#pragma once

#include <map>
#include <string>

namespace ww {

enum class Scope {
    Look,    // changes nothing
    Note,    // leaves words where people look for words: the board, the guestbook, the sheet
    Desk,    // opens, moves, writes and draws in windows; the sky, the floor, the figures
    Sound,   // is heard in the room
    Out      // reaches past the desk: programs, files by path, the network, a model, other desks, the rules
};

const char* scopeName(Scope s);
bool scopeNamed(const std::string& name, Scope& out);
Scope scopeOf(const std::string& command, const std::map<std::string, std::string>& kv = {});
const char* scopeSays(Scope s);   // one line for a label or a spec

// A set of scopes, written "look desk". Look is always in it.
class Scopes {
public:
    Scopes() = default;
    explicit Scopes(const std::string& words);      // unknown words are dropped
    bool has(Scope s) const { return s == Scope::Look || (bits >> (int)s & 1); }
    std::string words() const;
private:
    unsigned bits = 0;
};

// may=<scopes> on a command line, put there by whoever runs it for somebody else (tools/api_server/visitors.py): takes it out of
// kv and says why the command is not allowed, "" when it is. The one place that holds a caller to a pass.
std::string refusal(const std::string& command, std::map<std::string, std::string>& kv);

}  // namespace ww
