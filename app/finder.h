// Finding things (docs/find.md): one index over what is on this desk and what has been, asked in plain words.
//
//   "the list with the snail"   "what did wib write yesterday"   "tape of the bug"   "how do I make it rain"
//
// What it reads: open windows, apps and what is in them, tapes, the board, the residents' notes, drawings left for
// others, saved desks, chats, folders named in WWDOS_FIND, and the desk's own commands. The private notebook is never
// read. Nothing is written but a count of what was opened from where (WWDOS_HOME/FIND/used), and nothing leaves the
// desk. The index is made again when somebody asks; a file is read again only when it has changed.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "resident_senses.h"

class TWwdosApp;

namespace finder {

struct Doc {
    std::string key;                          // kind and name: how it is known between askings
    std::string kind;                         // window app tape post note left desk chat file type command
    std::string title, text;
    long long when = 0;                       // seconds since 1970 when it last changed; 0 for what has no time
    std::string open;                         // the command line that opens it, "" when there is nothing to open
    bool away = false;                        // put away by tidy
    bool shared = false;                      // anybody on the desk may read it anyway
};

struct Hit {
    const Doc* doc;
    double score;
    std::string line;                         // the line of it that says why
};

struct Question {
    std::vector<std::string> words;           // stems; those of a kind or a time are taken out
    std::string kind;
    long long from = 0, to = 0;               // 0: any time
};
Question read(const std::string& asked, long long now);
std::string stem(const std::string& word);
std::vector<std::string> stems(const std::string& text);

std::vector<Hit> find(TWwdosApp& app, const std::string& asked, size_t most, bool sharedOnly = false);
void used(const std::string& key);            // it was opened: it comes a little higher next time
std::string open(TWwdosApp& app, const Doc& doc, const resident::Who& who);   // what the command answered

}  // namespace finder
