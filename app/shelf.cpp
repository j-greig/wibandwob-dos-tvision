#include "shelf.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdio>

#include "core/file_text.h"
#include "resident_life.h"

namespace ww {

std::string slug(const std::string& words, size_t most) {
    std::string out;
    for (unsigned char c : words) {
        if (std::isalnum(c)) out += (char)std::tolower(c);
        else if (!out.empty() && out.back() != '-' && c < 0x80) out += '-';
        if (out.size() >= most) break;
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

bool writeWhole(const std::string& path, const std::string& text) {
    const std::string part = path + ".part";
    std::ofstream out(part, std::ios::trunc | std::ios::binary);
    out << text;
    out.close();
    return out && std::rename(part.c_str(), path.c_str()) == 0;
}

std::string Shelf::dir() const { return life::home() + "/" + folder; }
std::string Shelf::path(const std::string& name) const {
    const std::string s = slug(name);
    return s.empty() ? "" : dir() + "/" + s + ending;
}
bool Shelf::there(const std::string& name) const {
    struct stat st;
    const std::string p = path(name);
    return !p.empty() && stat(p.c_str(), &st) == 0;
}
bool Shelf::read(const std::string& name, std::string& text) const {
    const std::string p = path(name);
    return !p.empty() && readFileText(p, text);
}
bool Shelf::write(const std::string& name, const std::string& text) const {
    const std::string p = path(name);
    if (p.empty()) return false;
    mkdir(life::home().c_str(), 0755);
    mkdir(dir().c_str(), 0755);
    return writeWhole(p, text);
}
std::vector<Shelf::File> Shelf::list() const {
    std::vector<File> out;
    const std::string end = ending;
    if (DIR* d = opendir(dir().c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            struct stat st;
            if (n.size() <= end.size() || n.compare(n.size() - end.size(), end.size(), end) != 0 || stat((dir() + "/" + n).c_str(), &st) != 0) continue;
            out.push_back({n.substr(0, n.size() - end.size()), (long long)st.st_size, (long long)st.st_mtime});
        }
        closedir(d);
    }
    std::sort(out.begin(), out.end(), [](const File& a, const File& b) { return a.changed != b.changed ? a.changed > b.changed : a.name > b.name; });
    return out;
}
std::string Shelf::freeName(const std::string& name) const {
    const std::string s = slug(name);
    if (s.empty() || !there(s)) return s;
    for (int n = 2;; ++n) if (!there(s + "-" + std::to_string(n))) return s + "-" + std::to_string(n);
}

}  // namespace ww
