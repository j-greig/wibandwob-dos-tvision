// The page around the browser desktop: files it hands over at the start, commands it sends, what it hears.
// Module.wwdosOpts.empty   start with no windows
// Module.wwdosFiles        {path: text} written before the desktop opens; bytes go as "base64:..."
// Module.wwdosCommands     [["name", {key: value}], ...] run from the idle loop; the answer goes to
//                          Module.wwdosAnswer(name, text). ["@read", {path}] answers with a file's text;
//                          ["@write", {path, text}] writes one.
//                          The app adds get_state and open_text {path, x, y, w, h} to the registry's commands.
// Module.wwdosHeard(what)  events of the wild (docs/wild.md)
#ifndef WW_PAGE_BRIDGE_H
#define WW_PAGE_BRIDGE_H

#include <functional>
#include <map>
#include <string>

namespace page {

bool startsEmpty();
void takeFiles();
void poll(const std::function<std::string(const std::string&, const std::map<std::string, std::string>&)>& run);
void heard(const std::string& what);

}  // namespace page

#endif
