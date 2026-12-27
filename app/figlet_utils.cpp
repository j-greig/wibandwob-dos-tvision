#define Uses_TMenuItem
#define Uses_TMenu
#define Uses_TKeys
#include "figlet_utils.h"
#include <tvision/tv.h>

#include "core/files.h"
#include "llm/base/command_pipe.h"

#include <cstdio>
#include <iterator>
#include <sys/stat.h>

namespace figlet {

namespace {

// What a command prints; ok says whether it ran and ended with 0.
std::string output(const std::string& command, bool* ok = nullptr) {
    std::string out;
    FILE* pipe = popen(command.c_str(), "r");
    char buffer[4096];
    while (pipe && fgets(buffer, sizeof(buffer), pipe)) out += buffer;
    const int status = pipe ? pclose(pipe) : -1;
    if (ok) *ok = status == 0;
    return out;
}

const std::string& fontDir() {
    static const std::string dir = [] {
        std::string s = output("figlet -I2 2>/dev/null");
        return s.substr(0, s.find_first_of("\r\n"));
    }();
    return dir;
}

const std::vector<std::string> kCommonFonts = {
    "standard", "big", "banner", "block", "bubble", "digital", "doom", "gothic", "graffiti", "ivrit",
    "lean", "mini", "script", "shadow", "slant", "small", "speed", "starwars", "thick", "thin"};

// Reads fonts.json. Values it is not asked for are skipped, and it stops at the end of a broken file.
struct Reader {
    const std::string& s;
    size_t at;

    bool take(char c) {
        at = std::min(s.find_first_not_of(" \n\r\t,", at), s.size());
        return at < s.size() && s[at] == c && ++at;
    }
    std::string text() {
        std::string out;
        if (!take('"')) return out;
        for (; at < s.size() && s[at] != '"'; ++at) {
            const bool escaped = s[at] == '\\' && at + 1 < s.size() && ++at;
            out += escaped && s[at] == 'n' ? '\n' : s[at];
        }
        ++at;
        return out;
    }
    template <class Item> void list(Item item) {
        if (take('[')) while (!take(']') && at < s.size()) item();
    }
    template <class Member> void object(Member member) {
        if (take('{')) while (!take('}') && at < s.size()) {
            const std::string name = text();
            if (!take(':')) { at = s.size(); return; }
            member(name);
        }
    }
    void skip() {
        take(' ');      // to the value
        if (at >= s.size()) return;
        if (s[at] == '"') text();
        else if (s[at] == '[') list([this] { skip(); });
        else if (s[at] == '{') object([this](const std::string&) { skip(); });
        else at = std::min(s.find_first_of(",]}", at + 1), s.size());
    }
    int number() {
        take(' ');
        const int n = std::atoi(s.c_str() + std::min(at, s.size()));
        skip();
        return n;
    }
};

FontCatalogue readCatalogue() {
    FontCatalogue cat;
    for (const char* base : {"modules-private", "modules"}) {
        std::ifstream in(std::string(base) + "/wibwob-figlet-fonts/fonts.json");
        if (!in) continue;
        const std::string json {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        Reader r {json, 0};
        r.object([&](const std::string& part) {
            if (part == "categories") r.list([&] {
                FontCategory c;
                r.object([&](const std::string& key) {
                    if (key == "name") c.name = r.text();
                    else if (key == "fonts") r.list([&] { c.fonts.push_back(r.text()); });
                    else r.skip();
                });
                cat.categories.push_back(c);
            });
            else if (part == "font_metadata") r.object([&](const std::string& font) {
                int& height = cat.heights[font];
                r.object([&](const std::string& key) {
                    if (key == "height") height = r.number(); else r.skip();
                });
            });
            else r.skip();
        });
        break;
    }
    if (cat.categories.empty()) cat.categories.push_back({"Favourites", kCommonFonts});
    else fprintf(stderr, "[figlet] Loaded font catalogue: %zu categories, %zu fonts\n", cat.categories.size(), cat.heights.size());
    return cat;
}

} // namespace

const char* const kNone = "err the figlet program is not on this machine: apt-get install figlet, or brew install figlet. Large letters without it: big WORDS in an app (app_language)";

bool isAvailable() {
    static const bool found = [] {
        bool ok;
        return !output("figlet -v </dev/null 2>/dev/null", &ok).empty() && ok;
    }();
    return found;
}

std::string render(const std::string& text, const std::string& font, int width) {
    if (!isAvailable()) return {};
    return output("figlet" + (fontDir().empty() ? "" : " -d " + shell_quote(fontDir())) + " -f " + shell_quote(font) +
                  (width > 0 ? " -w " + std::to_string(width) : "") + " -- " + shell_quote(text) + " </dev/null 2>/dev/null");
}

std::vector<std::string> renderLines(const std::string& text, const std::string& font, int width) {
    const std::string raw = render(text, font, width);
    std::vector<std::string> lines;
    const size_t end = raw.find_last_not_of('\n') + 1;     // 0 when there is nothing else
    for (size_t at = 0; at < end;) {
        const size_t stop = std::min(raw.find('\n', at), end);
        lines.push_back(raw.substr(at, stop - at));
        at = stop + 1;
    }
    return lines;
}

std::vector<std::string> listFonts() {
    std::vector<std::string> fonts;
    if (!fontDir().empty()) fonts = ww::namesIn(fontDir(), ".flf");
    for (auto& f : fonts) f.resize(f.size() - 4);
    std::sort(fonts.begin(), fonts.end());                  // again: "a-b.flf" is before "a.flf"
    return fonts.empty() ? kCommonFonts : fonts;
}

const FontCatalogue& catalogue() {
    static const FontCatalogue cat = readCatalogue();
    return cat;
}

const std::vector<std::string>& allFontsSorted() {
    static const std::vector<std::string> sorted = [] {
        std::vector<std::string> names;
        for (const auto& kv : catalogue().heights) names.push_back(kv.first);
        return names.empty() ? kCommonFonts : names;
    }();
    return sorted;
}

const std::string& fontByIndex(int index) {
    static const std::string none;
    const auto& fonts = allFontsSorted();
    return index < 0 || index >= (int)fonts.size() ? none : fonts[index];
}

int fontIndex(const std::string& name) {
    const auto& fonts = allFontsSorted();
    auto it = std::lower_bound(fonts.begin(), fonts.end(), name);
    return it != fonts.end() && *it == name ? (int)(it - fonts.begin()) : -1;
}

int fontHeight(const std::string& name) {
    auto it = catalogue().heights.find(name);
    return it == catalogue().heights.end() ? 0 : std::max(0, it->second);
}

TMenuItem* buildCategoryMenuItems(const FontCategory& cat, ushort cmBase, const std::string& currentFont) {
    TMenuItem* items = nullptr;
    for (size_t i = cat.fonts.size(); i-- > 0;) {
        const std::string& font = cat.fonts[i];
        const int index = fontIndex(font);
        if (index >= 0)
            items = new TMenuItem((font == currentFont ? "\xFB " : "  ") + font, cmBase + (ushort)index,
                                  kbNoKey, hcNoContext, nullptr, items);
    }
    return items;
}

} // namespace figlet
