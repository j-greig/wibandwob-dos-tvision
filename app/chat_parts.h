// What the chat windows, the room chat, Scramble's chat and the browser share: a pane of lines that scrolls,
// rows painted with one blank behind them, a typed line, and a blinking mark.
#ifndef CHAT_PARTS_H
#define CHAT_PARTS_H

#define Uses_TText
#define Uses_TView
#define Uses_TScroller
#define Uses_TScrollBar
#define Uses_TDrawBuffer
#define Uses_TEvent
#define Uses_TKeys
#include <tvision/tv.h>

#include "paste_keys.h"

#include <algorithm>
#include <string>

namespace ww {

// Paints a view's rows from line `first` of `total`: each row is blanked, then row(line, buffer) draws on it.
template <class Row>
void paintRows(TView& v, int first, int total, TColorAttr blank, Row row)
{
    TDrawBuffer b;
    for (int y = 0; y < v.size.y; ++y) {
        b.moveChar(0, ' ', blank, v.size.x);
        const int line = first + y;
        if (line >= 0 && line < total) row(line, b);
        v.writeLine(0, y, v.size.x, 1, b);
    }
}

// A pane of wrapped lines: it wraps them again when its size changes. rebuild() makes the lines from the
// text and calls setLineCount.
class LinePane : public TScroller {
public:
    LinePane(const TRect& bounds, TScrollBar* hScroll, TScrollBar* vScroll) : TScroller(bounds, hScroll, vScroll)
    {
        growMode = gfGrowHiX | gfGrowHiY;
        options |= ofSelectable;
    }

    void changeBounds(const TRect& bounds) override
    {
        TScroller::changeBounds(bounds);
        rebuild();
    }

    void scrollToTop() { scrollTo(0, 0); }
    void scrollToBottom() { scrollTo(0, lastTop()); }
    void scrollLines(int n) { scrollTo(delta.x, std::max(0, std::min(lastTop(), delta.y + n))); }

    // The keys that move through the text; false for any other key.
    bool scrollKey(ushort key)
    {
        switch (key) {
            case kbUp: scrollLines(-1); return true;
            case kbDown: scrollLines(1); return true;
            case kbPgUp: scrollLines(-size.y); return true;
            case kbPgDn: scrollLines(size.y); return true;
            case kbHome: scrollToTop(); return true;
            case kbEnd: scrollToBottom(); return true;
            default: return false;
        }
    }

protected:
    virtual void rebuild() = 0;

    void setLineCount(size_t n)
    {
        setLimit(std::max(1, (int) size.x), static_cast<int>(n));
        if (vScrollBar) vScrollBar->drawView();   // a new limit alone does not redraw the bar
    }

private:
    int lastTop() const { return std::max(0, limit.y - size.y); }
};

// A line being typed. The view draws it, and clears the event when key() says it was used.
class LineEdit {
public:
    enum Result { NotMine, Used, Submit };

    std::string text;
    int cursor = 0;

    // `moves`: the arrows, Home, End and Del act on this line (a chat that scrolls keeps them for its text).
    Result key(TEvent& ev, bool moves = false)
    {
        normalisePaste(ev);
        if (ev.what != evKeyDown) return NotMine;
        const int end = static_cast<int>(text.size());
        switch (ev.keyDown.keyCode) {
            case kbEnter: return Submit;
            case kbBack:
                if (cursor > 0) { const int back = (int) TText::prev(text, cursor); text.erase(cursor -= back, back); }
                return Used;
            case kbDel: case kbLeft: case kbRight: case kbHome: case kbEnd:
                if (!moves) break;
                if (ev.keyDown.keyCode == kbDel) { if (cursor < end) text.erase(cursor, TText::next(TStringView(text).substr(cursor))); }
                else if (ev.keyDown.keyCode == kbLeft) cursor -= cursor > 0 ? (int) TText::prev(text, cursor) : 0;
                else if (ev.keyDown.keyCode == kbRight) cursor += cursor < end ? (int) TText::next(TStringView(text).substr(cursor)) : 0;
                else cursor = ev.keyDown.keyCode == kbHome ? 0 : end;
                return Used;
        }
        if (ev.keyDown.textLength > 1) {                        // Ã¤: a letter of several bytes
            text.insert(cursor, ev.keyDown.text, ev.keyDown.textLength);
            cursor += ev.keyDown.textLength;
            return Used;
        }
        const char ch = ev.keyDown.charScan.charCode;
        if (ch < 32 || ch >= 127) return NotMine;
        text.insert(text.begin() + cursor++, ch);
        return Used;
    }

    // The line, leaving an empty one.
    std::string take()
    {
        std::string line;
        line.swap(text);
        cursor = 0;
        return line;
    }
};

// Half a second on, half a second off, while started.
class Blink {
public:
    explicit Blink(TView& v) : view(v) {}
    ~Blink() { stop(); }

    bool on = true;

    void start() { if (!timer) timer = view.setTimer(500, 500); }
    void stop()
    {
        if (timer) view.killTimer(timer);
        timer = 0;
    }
    // True when the event was this timer's: `on` has turned over.
    bool tick(const TEvent& ev)
    {
        if (!timer || ev.what != evBroadcast || ev.message.command != cmTimerExpired || ev.message.infoPtr != timer)
            return false;
        on = !on;
        return true;
    }

private:
    TView& view;
    TTimerId timer = 0;
};

}  // namespace ww

#endif // CHAT_PARTS_H
