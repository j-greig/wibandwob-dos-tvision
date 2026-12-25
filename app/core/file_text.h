#ifndef APP_CORE_FILE_TEXT_H
#define APP_CORE_FILE_TEXT_H

#include <fstream>
#include <sstream>
#include <string>

// Reads a whole file as bytes; false when it cannot be opened. What opens and cannot be read, such as a
// directory, is empty: a stream iterator would throw there, and end the app.
inline bool readFileText(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream all;
    all << in.rdbuf();
    out = all.str();
    return true;
}

#endif
