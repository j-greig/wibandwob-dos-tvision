// The files of a directory, as the pickers list them, and the lines of a file.
#pragma once

#include <dirent.h>

#include <algorithm>
#include <fstream>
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

// Adds the lines of a file, without line ends (LF or CRLF). false when it does not open.
inline bool readLines(const std::string& path, std::vector<std::string>& lines) {
    std::ifstream in(path);
    if (!in) return false;
    for (std::string line; std::getline(in, line); lines.push_back(line))
        if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

}  // namespace ww
