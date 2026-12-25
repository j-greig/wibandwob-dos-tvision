#ifndef APP_CORE_FILE_TEXT_H
#define APP_CORE_FILE_TEXT_H

#include <fstream>
#include <iterator>
#include <string>

// Reads a whole file as bytes; false when it cannot be opened.
inline bool readFileText(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

#endif
