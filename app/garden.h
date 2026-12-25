// Niff's garden (docs/garden-and-door.md): one bed of soil for the whole desk, wherever it is looked at from.
#pragma once

#include <string>
#include <vector>

namespace garden {

// A window that lets the garden be seen. Niff hums, and rain is noticed, only while there is one.
void show(const std::string& window);
void leave(const std::string& window);

std::vector<std::string> rows(int w, int h);   // as it looks now
std::string report();                          // "nothing yet" or "one sprout"
std::string says();                            // the report, and what has happened there
std::string stateJson();

}  // namespace garden
