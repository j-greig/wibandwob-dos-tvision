#ifndef APP_CORE_WORDS_H
#define APP_CORE_WORDS_H

#include <cctype>
#include <string>

namespace core {
// A to Z made small; every other byte as it is.
inline std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
}  // namespace core

#endif
