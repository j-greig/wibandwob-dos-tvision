// State from outside (docs/sources.md): small events that a source tells the desk through the command `outside`. A clock, a
// tape, a neighbouring desk and a chain are all sources (embed/gap/sources.js), and here they look the same: who told it, what
// happened, to what, when, and a number that goes up by one. An event is something that happened, never something to do.
#pragma once

#include <string>
#include <vector>

namespace outside {

struct Event {
    std::string from, what, of, to, value;
    long long at = 0;                        // seconds since 1970
    long long n = 0;
};

const std::vector<Event>& heard(const std::string& from);   // everything one source told, in its order
unsigned revision();                                          // goes up with every change to that
long long now();                                              // seconds on this desk's clock

}  // namespace outside
