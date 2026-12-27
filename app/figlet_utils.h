// FIGlet lettering: the figlet command line, and the font list in modules/wibwob-figlet-fonts/fonts.json.
#ifndef FIGLET_UTILS_H
#define FIGLET_UTILS_H

#include <map>
#include <string>
#include <vector>

class TMenuItem;

namespace figlet {

// The lettering, wrapped at width when it is over 0. "letters" and "letters-big" are our own and need no figlet; without figlet
// every font is "letters". Empty when figlet has no such font.
std::string render(const std::string& text, const std::string& font = "standard", int width = 0);
bool isAvailable();                       // is figlet, a program of its own, on this machine
bool builtIn(const std::string& font);
std::vector<std::string> renderLines(const std::string& text, const std::string& font = "standard", int width = 0);

// Every font in figlet's own directory, or a short list of common ones when it cannot be read.
std::vector<std::string> listFonts();

struct FontCategory {
    std::string name;
    std::vector<std::string> fonts;
};
struct FontCatalogue {
    std::vector<FontCategory> categories;
    std::map<std::string, int> heights;     // rows a line of text takes, 0 when unknown; of every font that can be used here
};
const FontCatalogue& catalogue();           // read once

// The catalogue's fonts by name. The order is fixed, so a menu command can carry an index into it.
const std::vector<std::string>& allFontsSorted();
const std::string& fontByIndex(int index);  // "" when out of range
int fontIndex(const std::string& name);     // -1 when unknown
int fontHeight(const std::string& name);    // 0 when unknown

// A category's fonts as menu items with the commands cmBase + fontIndex(), the current one ticked.
TMenuItem* buildCategoryMenuItems(const FontCategory& cat, unsigned short cmBase, const std::string& currentFont);

} // namespace figlet

#endif // FIGLET_UTILS_H
