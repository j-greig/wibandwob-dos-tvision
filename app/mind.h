// A model call for text and nothing else: the claude CLI from /tmp with no tools, no MCP servers, no user settings and
// a system prompt of the caller's own. Off when no CLI is found, with WWDOS_MIND=0 or in safe mode; the caller then
// goes by its rules. WWDOS_MIND_CMD names another program to run in its place (the tests' stand-in,
// tests/resident/fake_mind.py). A call never blocks the desk: ask, then look at done() from a tick.
#pragma once

#include <memory>
#include <string>

namespace mind {

struct Job;
using Asked = std::shared_ptr<Job>;

void start(const std::string& cli);                 // the CLI's path, "" when there is none
bool on();
long waitMs();                                      // how long a caller waits before its rules (WWDOS_MIND_WAIT_MS)
Asked ask(const std::string& system, const std::string& prompt, const char* model = "haiku");
Asked run(const std::string& line);                  // any shell line, asked and looked at in the same way
bool done(const Asked& job);                        // true for no job
bool reply(const Asked& job, std::string& out);     // false when it is not done, failed, or said nothing
std::string shellQuote(const std::string& s);
std::string command(const std::string& cli, const std::string& system, const std::string& prompt, const char* model);

}  // namespace mind
