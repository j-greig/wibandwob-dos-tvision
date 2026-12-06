// The residents' sense of the world outside the desk: events from the person's Rex workspace (other
// tabs and sessions), forwarded by tools/rex/wibwob_relay.lua through the socket (rex_event).
// Each event is one act in the Feed (actor "rex") and a rex_event on /events. A program that blocks
// on the person or fails wakes the residents if they sleep, and Scramble remarks on it.
// Docs: docs/rex.md.
#ifndef WW_REX_SENSE_H
#define WW_REX_SENSE_H

#include <functional>
#include <map>
#include <string>

namespace rexsense {

// Scramble says a line in its window (the app sets it; nothing happens when Scramble is closed).
void setSay(std::function<void(const std::string&)> say);
// rex_event kind=status|exit|bell|block|window|session [session= label= block= state= kind= app= msg= exit= what=]
std::string event(const std::map<std::string, std::string>& kv);
// rex_world: what the residents know of the outside: every block's last status, newest first.
std::string world(const std::map<std::string, std::string>& kv);

}  // namespace rexsense

#endif
