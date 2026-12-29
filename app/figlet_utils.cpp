#define Uses_TMenuItem
#define Uses_TMenu
#define Uses_TKeys
#include "figlet_utils.h"
#include "figlet_letters.h"
#include <tvision/tv.h>

#include "core/files.h"
#include "llm/base/command_pipe.h"

#include <cstdio>
#include <iterator>
#include <sstream>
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

// The catalogue knows fonts that may not be on this machine, and those open an empty window. Not asked without
// figlet, when all of them are drawn as "letters", nor when its fonts cannot be found.
void keepInstalled(FontCatalogue& cat) {
    const std::vector<std::string> here = listFonts();
    if (std::all_of(here.begin(), here.end(), builtIn)) return;
    std::map<std::string, int> heights;
    for (const auto& font : here) heights[font] = cat.heights.count(font) ? cat.heights[font] : 0;
    cat.heights = heights;
    for (auto& c : cat.categories)
        c.fonts.erase(std::remove_if(c.fonts.begin(), c.fonts.end(), [&](const std::string& f) { return !heights.count(f); }), c.fonts.end());
    cat.categories.erase(std::remove_if(cat.categories.begin(), cat.categories.end(), [](const FontCategory& c) { return c.fonts.empty(); }), cat.categories.end());
}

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
    for (const char* own : {"letters", "letters-big"}) cat.heights[own] = 5;
    if (cat.categories.empty()) cat.categories.push_back({"Favourites", kCommonFonts});
    if (isAvailable()) keepInstalled(cat);
    else fprintf(stderr, "[figlet] Loaded font catalogue: %zu categories, %zu fonts\n", cat.categories.size(), cat.heights.size());
    return cat;
}

// The built-in letters, 3 cells wide and 5 high (big: 6 wide), folded between words at width.
std::string letters(const std::string& text, bool big, int width) {
    static const char* const quarters[16] = {" ", "\u2598", "\u259d", "\u2580", "\u2596", "\u258c", "\u259e", "\u259b",
                                             "\u2597", "\u259a", "\u2590", "\u259c", "\u2584", "\u2599", "\u259f", "\u2588"};
    const size_t room = width > 0 ? std::max(1, width / (big ? 6 : 3)) : std::string::npos;
    std::vector<std::string> folded;
    std::istringstream all(text);
    for (std::string line; std::getline(all, line);) {
        while (line.size() > room) {
            size_t cut = line.rfind(' ', room);
            const bool between = cut != std::string::npos && cut > 0;
            if (!between) cut = room;
            folded.push_back(line.substr(0, cut));
            line.erase(0, cut + between);
        }
        folded.push_back(line);
    }
    std::string out;
    for (const std::string& line : folded) for (int y = 0; y < 10; y += 2) {
        for (const char c : line) {
            const bool known = c > ' ' && c < 127;
            for (int x = 0; x < 6; x += big ? 1 : 2) {
                int bits = 0;
                for (int dy = 0; dy < 2 && known; ++dy) for (int dx = 0; dx < 2; ++dx)
                    if (kLetters[c - '!'][y + dy] >> (x + (big ? 0 : dx)) & 1) bits |= 1 << (dx + 2 * dy);
                out += quarters[bits];
            }
        }
        out += '\n';
    }
    return out;
}

} // namespace

bool isAvailable() {
    static const bool found = [] {
        bool ok;
        return !output("figlet -v </dev/null 2>/dev/null", &ok).empty() && ok;
    }();
    return found;
}

bool builtIn(const std::string& font) { return font == "letters" || font == "letters-big"; }

std::string render(const std::string& text, const std::string& font, int width) {
    if (builtIn(font) || !isAvailable()) return letters(text, font == "letters-big", width);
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
    if (!fonts.empty()) fonts.insert(fonts.end(), {"letters", "letters-big"});
    std::sort(fonts.begin(), fonts.end());                  // again: "a-b.flf" is before "a.flf"
    fonts.erase(std::unique(fonts.begin(), fonts.end()), fonts.end());      // some collections have a "letters" too
    return fonts.empty() ? std::vector<std::string>{"letters", "letters-big"} : fonts;      // no figlet: those are all there is
}

const FontCatalogue& catalogue() {
    static const FontCatalogue cat = readCatalogue();
    return cat;
}

const std::vector<std::string>& allFontsSorted() {
    static const std::vector<std::string> sorted = [] {
        std::vector<std::string> names;
        for (const auto& kv : catalogue().heights) names.push_back(kv.first);
        return names;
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
