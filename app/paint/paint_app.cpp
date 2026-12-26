// paint_tui: the paint window on a desk of its own.
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TStatusLine
#define Uses_TStatusDef
#define Uses_TStatusItem
#define Uses_TKeys
#include "paint_window.h"

class PaintApp : public TApplication {
public:
    PaintApp() : TProgInit(&PaintApp::initStatusLine, &PaintApp::initMenuBar, &PaintApp::initDeskTop) { open(); }

    static TStatusLine* initStatusLine(TRect r) {
        r.a.y = r.b.y - 1;
        return new TStatusLine(r, *new TStatusDef(0, 0xFFFF) +
            *new TStatusItem("~F10~ Menu", kbF10, cmMenu) +
            *new TStatusItem("~Alt-X~ Exit", kbAltX, cmQuit));
    }
    static TMenuBar* initMenuBar(TRect r) {
        r.b.y = r.a.y + 1;
        return new TMenuBar(r, *new TSubMenu("~P~aint", kbAltP) +
            *new TMenuItem("~N~ew", cmNew, kbCtrlN) +
            *new TMenuItem("E~x~it", cmQuit, kbAltX, hcNoContext, "Alt-X"));
    }
    void handleEvent(TEvent& ev) override {
        TApplication::handleEvent(ev);
        if (ev.what != evCommand || ev.message.command != cmNew) return;
        open();
        clearEvent(ev);
    }

private:
    void open() { deskTop->insert(createPaintWindow(TRect(2, 1, 82, 26))); }
};

int main() {
    PaintApp().run();
    return 0;
}
