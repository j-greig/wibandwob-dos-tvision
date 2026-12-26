// The desk's own shelves: folders in WWDOS_HOME with one kind of file in each (TAPES, APPS). A file is asked for by its
// name, never by a path, so what a visitor or an app names cannot lie anywhere else.
#pragma once

#include <string>
#include <vector>

namespace ww {

class Shelf {
public:
    Shelf(const char* folder, const char* ending) : folder(folder), ending(ending) {}
    struct File { std::string name; long long bytes, changed; };   // changed: seconds since 1970
    std::string dir() const;
    // Where the file of that name is: letters, digits, dashes; anything else becomes a dash. "" for a name with none.
    std::string path(const std::string& name) const;
    bool there(const std::string& name) const;
    bool read(const std::string& name, std::string& text) const;
    bool write(const std::string& name, const std::string& text) const;   // whole or not at all
    std::vector<File> list() const;                                        // the newest first
    std::string freeName(const std::string& name) const;                   // name, or name-2 ... when it is taken
private:
    const char *folder, *ending;
};

std::string slug(const std::string& words, size_t most = 40);   // "Tea for Wob!" -> tea-for-wob
bool writeWhole(const std::string& path, const std::string& text);   // beside it first, then renamed

}  // namespace ww
