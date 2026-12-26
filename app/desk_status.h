// The desk reports its own state to the terminal it runs in, with OSC 7501 (program_status.h).
// In Rex the desk's tab then shows a spinner while a model replies, a mark when something waits on
// the person, and the session picker lists it; other terminals ignore the sequence.
//
// Records: the root (app=wibwob) sums the desk up; children say what each long job is doing:
//   w<id>      a chat window replying, or a desk terminal whose program reports (nested status)
//   scramble   Scramble thinking
//   <name>     anything reported with desk_status (a show, a print, a script)
// WWDOS_STATUS_OSC=0 turns the reports off, =1 writes them even when stdout is not a tty.
// Docs: docs/program-status.md.
#ifndef WW_DESK_STATUS_H
#define WW_DESK_STATUS_H

#include "program_status.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace deskstatus {

struct Live {
    bool asleep = false;                  // the residents sleep
    std::vector<pstatus::Record> jobs;    // children the app sees this tick (ids as above)
};

// Bytes for the terminal itself, past Turbo Vision (an escape sequence); nothing in a browser.
void emit(const std::string& bytes);

// Called on every tick to read the app's live state.
void setProbe(std::function<void(Live&)> probe);
// Publishes an event to /events subscribers (the IPC server's publish_event).
void setPublish(std::function<void(const char* type, const std::string& json)> pub);
void publish(const char* type, const std::string& json);

// A record someone reported (desk_status, the chat bridge dying). state "clear" removes it.
void report(const pstatus::Record& r);
// The person pressed a key or clicked at the console: done and error records have been seen.
void personSeen();
// Every idle pass: works out the records and writes the ones that changed (at most every 200 ms).
void tick();
// The app is closing (how: Exit, SIGTERM, SIGHUP): clears every record it reported. A clean Exit
// also withdraws the resume report; a signal (a reboot, Rex stopping) leaves it for the restart.
void shutdown(const std::string& how);

// desk_status: no args reads the records; state= (with id=, kind=, msg=, title=, progress=) reports.
std::string command(const std::map<std::string, std::string>& kv);

}  // namespace deskstatus

#endif
