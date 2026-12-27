// The desk notices where people trip over it, and keeps count (docs/moans.md).
#pragma once
#include <map>
#include <string>

namespace ww {

// Every command that came from outside, once it has been answered. A refusal and a word the command never read are counted.
// Only the command, the names of its words and the refusal without what was in them are kept.
// The words nobody read, with commas; "" is none.
std::string moanAbout(const std::string& name, const std::map<std::string, std::string>& kv, const std::string& answer);

}  // namespace ww
