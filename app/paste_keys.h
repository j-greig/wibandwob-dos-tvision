// Pasted text reaches a view as one evKeyDown per character with kbPaste set, keyCode 0 and
// charCode 0: the character is only in keyDown.text. A view that reads charCode drops it, so a
// paste (or a phone's compose drawer, which sends a whole line in one write) types nothing.
// normalisePaste turns such an event into the key a person would have pressed.
#pragma once
#define Uses_TEvent
#define Uses_TKeys
#include <tvision/tv.h>

namespace ww {

inline void normalisePaste(TEvent& ev) {
    if (ev.what != evKeyDown || !(ev.keyDown.controlKeyState & kbPaste) || ev.keyDown.textLength != 1)
        return;
    unsigned char c = (unsigned char) ev.keyDown.text[0];
    if (c == '\n') {
        ev.keyDown.keyCode = kbEnter;
    } else if (c == '\t') {
        ev.keyDown.keyCode = kbTab;
    } else if (c >= 32 && c < 127) {
        ev.keyDown.charScan.charCode = (char) c;
    }
}

}  // namespace ww
