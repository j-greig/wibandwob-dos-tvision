// A row of tabs along the top of a window, one chosen. A click chooses, and tells the window.
#ifndef APP_UI_TAB_BAR_H
#define APP_UI_TAB_BAR_H

#include "../art_view.h"

class TTabBar : public TView {
public:
    struct Look { TColorAttr plain, chosen, number, chosenNumber; };
    // Tabs are numbered 1: 2: when look.number is not look.plain.
    TTabBar(const TRect& r, std::vector<std::string> labels, const Look& look, ushort command)
        : TView(r), labels(std::move(labels)), look(look), command(command) {}

    int count() const { return (int)labels.size(); }
    void choose(int tab) { selected = tab; drawView(); }
    void draw() override {
        art::Canvas c(*this, look.plain);
        int x = 1;
        for (int i = 0; i < count(); ++i, ++x) {
            const TColorAttr colour = i == selected ? chosenColour(i) : look.plain;
            x = c.text(x, 0, " ", colour);
            if (numbered()) {
                x = c.text(x, 0, std::to_string(i + 1), i == selected ? look.chosenNumber : look.number);
                x = c.text(x, 0, ":", colour);
            }
            x = c.text(x, 0, labels[i] + " ", colour);
        }
        c.show();
    }
    // The tab at a column, or -1.
    int tabAt(int column) const {
        for (int i = 0, x = 1; i < count(); ++i) {
            const int width = (int)labels[i].size() + (numbered() ? 4 : 2);
            if (column >= x && column < x + width) return i;
            x += width + 1;
        }
        return -1;
    }
    void handleEvent(TEvent& ev) override {
        if (ev.what != evMouseDown) return;
        const int tab = tabAt(column(ev.mouse.where));
        if (tab < 0) return;
        clearEvent(ev);
        if (tab == selected) return;
        choose(tab);
        message(owner, evCommand, command, this);
    }

    int selected {0};

protected:
    virtual int column(TPoint where) { return makeLocal(where).x; }
    virtual TColorAttr chosenColour(int) const { return look.chosen; }

private:
    bool numbered() const { return look.number != look.plain; }
    const std::vector<std::string> labels;
    const Look look;
    const ushort command;
};

#endif
