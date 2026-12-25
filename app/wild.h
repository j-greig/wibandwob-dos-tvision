// The wild: a desktop left alone goes back to nature.
//
// Words come loose from the text in the open windows, drift to a window's top edge or the desk's
// floor and grow into plants drawn in their own letters. A word that has gone leaves a gap where it
// was; when its plant dies the word goes home. Weather and seasons follow the calendar, and what grew
// is worked out for the time the program was closed. Nothing a window holds is ever changed.
// Off until the wild command (or View > Leave It Alone) turns it on. Docs: docs/wild.md.
#ifndef WW_WILD_H
#define WW_WILD_H

#include <functional>
#include <map>
#include <string>

struct TEvent;

namespace wild {

using KV = std::map<std::string, std::string>;

const unsigned short cmWild = 9978;   // View > Leave It Alone

// Set by the app: opens a text file in a window (the herbarium).
extern std::function<void(const std::string& path, const std::string& title)> openText;

// What happened, in words: "sow kettle flower 24 13", "bloom ...", "loose ...", "home ...", "cross ...",
// "drip X Y WIDTH", "bird X Y". Also a mark in a film of the desk (desk_record). Set by whoever listens.
extern std::function<void(const std::string&)> heard;

void wake();                        // reads WILD.TXT from the residents' home; goes on if it was on
void tick();                        // from the idle loop
void close();                       // writes WILD.TXT
void personSeen();                  // the person's own key, click or wheel
bool handleCommand(unsigned short cmd);

bool isCommand(const std::string& name);
std::string command(const std::string& name, const KV& kv);

}  // namespace wild

#endif
