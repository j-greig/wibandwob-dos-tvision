// One line that is typed in: the text, the caret and the keys. What Enter and Tab do is the caller's.
#pragma once

#define Uses_TEvent
#define Uses_TKeys
#include <tvision/tv.h>

#include <algorithm>
#include <string>

namespace ww {

struct LineEdit {
    std::string text;
    int caret = 0;                            // in bytes, never inside a letter
    size_t most = 500;

    void put(const std::string& t) { text = t; caret = (int)t.size(); }
    // True when the key was for the line. A paste arrives as many keys (paste_keys.h).
    bool key(const KeyDownEvent& k) {
        const int size = (int)text.size();
        caret = std::max(0, std::min(caret, size));
        const TStringView t = k.getText();
        if (k.keyCode == kbLeft) caret = before(caret);
        else if (k.keyCode == kbRight) caret = after(caret);
        else if (k.keyCode == kbHome) caret = 0;
        else if (k.keyCode == kbEnd) caret = size;
        else if (k.keyCode == kbBack) { const int p = before(caret); text.erase((size_t)p, (size_t)(caret - p)); caret = p; }
        else if (k.keyCode == kbDel) { if (caret < size) text.erase((size_t)caret, (size_t)(after(caret) - caret)); }
        else if (!t.empty() && (unsigned char)t[0] >= ' ' && t[0] != 0x7f) { if (text.size() + t.size() <= most) { text.insert((size_t)caret, t.data(), t.size()); caret += (int)t.size(); } }
        else return false;
        return true;
    }
    // Draws it in room cells from cell; colours are the line's and the caret's.
    void draw(TScreenCell* cell, int room, TColorAttr line, TColorAttr at, bool focused) const {
        for (int i = 0; i < room; ++i) cell[i] = TScreenCell(' ', line);
        if (room < 2) return;
        const int to = std::max(0, std::min(caret, (int)text.size())), cells = focused ? strwidth(TStringView(text.data(), (size_t)to)) : 0, skip = std::max(0, cells - room + 1);
        TText::drawStr(TSpan<TScreenCell>(cell, (size_t)room), 0, text, skip, line);
        if (focused) cell[cells - skip].attribute = at;
    }

private:
    bool within(int p) const { return p > 0 && p < (int)text.size() && ((unsigned char)text[(size_t)p] & 0xC0) == 0x80; }
    int before(int p) const { if (p > 0) --p; while (within(p)) --p; return p; }
    int after(int p) const { if (p < (int)text.size()) ++p; while (within(p)) ++p; return p; }
};

}  // namespace ww
