// Windows onto one place at different times (docs/when.md).
#ifndef WW_WHEN_WINDOW_H
#define WW_WHEN_WINDOW_H

#include <map>
#include <string>

class TRect;
class TWindow;

TWindow* createWhenWindow(const TRect& bounds);

namespace when {
extern void (*heard)(const std::string& what);      // "leave WORD AGE", "turn AGE", "meet AGE AGE", "part", "cat AGE"
extern const char* const kNoAge;
bool isAge(const std::string& age);
const char* setAge(TWindow* w, const std::string& age);     // an error or nullptr
void lookAt(TWindow* w, int dx, int dy);                    // that many cells along the place, and down, from where the window stands
std::string command(const std::string& name, const std::map<std::string, std::string>& kv);
}

#endif
