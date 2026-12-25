// The files of a directory, as the pickers list them.
#pragma once

#include <dirent.h>

#include <algorithm>
#include <string>
#include <vector>

namespace ww {

inline bool endsWith(const std::string& s, const std::string& tail) {
    return s.size() > tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

// Sorted names of what is in dir and ends in ext ("" is everything but . and ..). Empty when there is no dir.
inline std::vector<std::string> namesIn(const std::string& dir, const std::string& ext = "") {
    std::vector<std::string> names;
    DIR* d = opendir(dir.c_str());
    if (!d) return names;
    while (dirent* e = readdir(d)) {
        std::string name = e->d_name;
        if (name != "." && name != ".." && (ext.empty() || endsWith(name, ext))) names.push_back(name);
    }
    closedir(d);
    std::sort(names.begin(), names.end());
    return names;
}

}  // namespace ww
