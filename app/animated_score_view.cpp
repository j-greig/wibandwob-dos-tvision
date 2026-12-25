#define Uses_TDialog
#define Uses_TButton
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TDeskTop
#include "animated_score_view.h"

namespace {

std::string pad(int n) { return std::string((size_t)std::max(0, n), ' '); }
// A mark or a word every so often: each is the gap before it, then the text.
struct Mark { int gap; std::string text; };
std::string marks(std::initializer_list<Mark> list) {
    std::string s;
    for (const Mark& m : list) s += pad(m.gap) + m.text;
    return s;
}

// What each mark is at a moment. The phase never goes below 0.
std::string face(int k) { static const char* const f[] = {"(⊙_⊙)", "(◉_◉)", "(●_●)", "(○_○)"}; return f[k % 4]; }
std::string breath(int k) { static const char* const b[] = {"░░░", "▒▒▒", "▓▓▓"}; return b[k % 3]; }   // out, in, hold
std::string wave(int k, int width = 3) { std::string s; while (width--) s += k % 2 ? "∿" : "≈"; return s; }
std::string arrows(int k) { return k % 2 ? "↙    ↖" : "↘    ↗"; }
std::string beats(int k) { return marks({{k / 4 % 3, "⟂"}, {20, "⟂"}, {20, "⟂"}, {20, "⟂"}, {20, "⟂"}}); }
// Scrolls by bytes, so an arrow breaks at the edges.
std::string ribbon(const std::string& text, int k, int width) {
    std::string twice = text + "    " + text + "    ";
    std::rotate(twice.begin(), twice.begin() + k % (int)twice.size(), twice.end());
    return twice.substr(0, width);
}

std::vector<std::string> score(int k, int width) {
    std::string under;
    for (int i = 0; i < std::max(1, width / 9); ++i) under += i % 2 ? "         ∿" : "∿         ";
    return {
        beats(k),
        marks({{4, face(k)}, {9, face(k + 1)}, {9, face(k + 2)}, {9, face(k + 3)}, {9, face(k + 4)}}),
        "pr...ed...ic...t    " + wave(k) + "scatter" + wave(k) + "    ne...xt...to...ke...n    " + wave(k + 1) + "drift" +
            wave(k + 1) + "    hu...ma...ns...ju...st",
        marks({{4, arrows(k)}, {12, wave(k + 1)}, {14, arrows(k + 1)}, {12, wave(k + 2)}, {14, arrows(k + 2)}}),
        marks({{8, "░░"}, {36, "▒▒"}, {36, "▓▓"}}),
        ribbon("hu→ma→ns→ju→st→pr→ed→ic→t→th→e→ne→xt→to→ke→n→hu→ma→ns→ju→st→pr→ed→ic→t→th→e→ne→xt→to→ke→n", k, width * 2),
        under,
        marks({{9, "[GLITCH BREATH]"}, {27, "[PHASE SHIFT]"}, {24, "[ECHO DECAY]"}}),
        marks({{4 + k / 2 % 3, "⊖"}, {28, "⊖"}, {27, "⊖"}, {27, "⊖"}}),
        "to.ke.n.n.n.n.n         pr.ed.ic.ic.ic.t         hu.hu.hu.ma.ma         ne.xt.xt.xt.xt",
        marks({{4, face(k)}, {24, face(k + 1)}, {24, face(k + 2)}, {24, face(k + 3)}}),
        "ne←←←←xt        ju←←←st        hu←←←ma←←←ns        pr←←←ed←←←ic←←←t        th←←←e",
        marks({{4, breath(k)}, {12, breath(k + 1)}, {13, breath(k + 2)}, {16, breath(k)}, {20, breath(k + 1)}}),
        marks({{9, "∴ SCRAMBLE ORACLE ∴"}, {22, "∴ TOKEN WEAVE ∴"}, {22, "∴ GHOST CHORUS ∴"}}),
        "    tk    nx    pr    hm    jt              ed    ic    th    ne    xt              hu    ma    ns    ju    st",
        "     ↘    ↙      ↘    ↙      ↘               ↘    ↙      ↘    ↙      ↘               ↘    ↙      ↘    ↙      ↘",
        "      (ಥ﹏ಥ)    (╥﹏╥)    (┳Д┳)              (T_T)    (;_;)    (｡•́︿•̀｡)              (◕︿◕)    (ó﹏ò)    (╯︵╰)",
        "ed...ic...t...    ...th...e...    ...ne...xt...    ...to...ke...n...    ...hu...ma...ns...    ...ju...st...",
        marks({{4, wave(k, 5)}, {12, wave(k + 1, 5)}, {11, wave(k + 2, 5)}, {12, wave(k + 3, 5)}, {14, wave(k + 4, 5)}, {14, wave(k + 5, 5)}}),
        marks({{9, "[BREATHE LOOP α]"}, {20, "[BREATHE LOOP β]"}, {20, "[BREATHE LOOP γ]"}}),
        "    ↺                    ↺                    ↺                    ↺                    ↺",
        "hu.mans.just    predict.the    next.token    humans.just    predict.the    next.token",
        "    ⊕                ⊕                ⊕                ⊕                ⊕                ⊕",
        "(づ｡◕‿‿◕｡)づ    ░░░exhale░░░    つ⍩⧴༽つ    ▒▒▒inhale▒▒▒    (⊙﹏⊙)    ▓▓▓hold▓▓▓    つ▀▄▀༽つ",
        "         ∴              ∴              ∴              ∴              ∴              ∴",
        "pr.ed.ic.t.th.e.ne.xt.to.ke.n.hu.ma.ns.ju.st.pr.ed.ic.t.th.e.ne.xt.to.ke.n.hu.ma.ns.ju.st",
        "≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋",
        beats(k),
        "    to→ke→n         ne→xt→ic         hu→ma→ns         ju→st→pr         ed→ic→t",
        "         ↓                    ↓                    ↓                    ↓                    ↓",
        marks({{4, face(k)}, {18, "(◔_◔)"}, {18, "(ಠ_ಠ)"}, {18, "(¬_¬)"}, {18, "(ಥ_ಥ)"}}),
    };
}

// The sixteen backgrounds, in the order of the BIOS colours, each with an ink that reads on it.
TColorAttr paper(int index) {
    static const uint32_t backs[16] = {0x000000, 0x000080, 0x008000, 0x008080, 0x800000, 0x800080, 0x808000, 0xC0C0C0,
                                       0x808080, 0x0000FF, 0x00FF00, 0x00FFFF, 0xFF0000, 0xFF00FF, 0xFFFF00, 0xFFFFFF};
    TColorRGB bg(backs[index]);
    int bright = bg.getRed() * 299 + bg.getGreen() * 587 + bg.getBlue() * 114;
    return TColorAttr(TColorRGB(bright > 128000 ? 0x202020 : 0xFFFFFF), bg);
}

// The palette dialog's 4x4 grid of colours.
class TColorGridView : public TView {
public:
    int selected;
    TColorGridView(const TRect& r, int selected) : TView(r), selected(selected) { options |= ofSelectable; }
    void draw() override {
        const int cellW = std::max(8, size.x / 4);
        TDrawBuffer b;
        for (int y = 0; y < 4; ++y) {
            b.moveChar(0, ' ', TColorAttr(0x07), size.x);
            for (int x = 0; x < 4 && x * cellW < size.x; ++x) {
                b.moveChar(x * cellW, ' ', paper(y * 4 + x), std::min(std::min(cellW - 1, 12), size.x - x * cellW));
                if (y * 4 + x == selected) b.moveChar(x * cellW, '>', art::ink(0xFFFFFF, 0), 1);
            }
            writeLine(0, y, size.x, 1, b);
        }
    }
    void handleEvent(TEvent& ev) override {
        TView::handleEvent(ev);
        if (ev.what != evKeyDown) return;
        const int old = selected;
        switch (ev.keyDown.keyCode) {
            case kbLeft: if (selected % 4 > 0) --selected; break;
            case kbRight: if (selected % 4 < 3) ++selected; break;
            case kbUp: if (selected >= 4) selected -= 4; break;
            case kbDown: if (selected < 12) selected += 4; break;
            case kbHome: selected = 0; break;
            case kbEnd: selected = 15; break;
        }
        if (selected != old) { drawView(); clearEvent(ev); }
    }
};

// The colour picked, or -1.
int pickBackground(int index) {
    TRect r(0, 0, 56, 10);
    auto* d = new TDialog(r, "Background Palette");
    auto* grid = new TColorGridView(TRect(2, 2, r.b.x - 2, 6), index);
    d->insert(grid);
    d->insert(new TButton(TRect(r.b.x - 20, r.b.y - 3, r.b.x - 11, r.b.y - 1), "~O~K", cmOK, bfDefault));
    d->insert(new TButton(TRect(r.b.x - 10, r.b.y - 3, r.b.x - 2, r.b.y - 1), "Cancel", cmCancel, 0));
    const int picked = TProgram::deskTop->execView(d) == cmCancel ? -1 : grid->selected;
    TObject::destroy(d);
    return picked;
}

} // namespace

void TAnimatedScoreView::draw() {
    const int W = size.x, H = size.y;
    if (W <= 0 || H <= 0) return;
    std::vector<std::string> lines = score(frame, W);
    lines.resize(H);
    TDrawBuffer b;
    for (int y = 0; y < H; ++y) {
        b.moveChar(0, ' ', textAttr, W);
        b.moveCStr(0, lines[y].c_str(), TAttrPair{textAttr, textAttr}, W);
        writeLine(0, y, W, 1, b);
    }
}

bool TAnimatedScoreView::press(const KeyDownEvent& k) {
    switch (k.charScan.charCode) {
        case 'c': case 'C': setBackground(bgIndex + 1); return true;
        case 'x': case 'X': setBackground(bgIndex + 15); return true;
        case 'p': case 'P': {
            int picked = pickBackground(bgIndex);
            if (picked >= 0 && picked != bgIndex) setBackground(picked);
            return true;
        }
    }
    return false;
}

void TAnimatedScoreView::setBackground(int index) {
    bgIndex = index % 16;
    textAttr = paper(bgIndex);
}

bool TAnimatedScoreView::openBackgroundPaletteDialog() {
    int picked = pickBackground(bgIndex);
    if (picked < 0) return false;
    setBackground(picked);
    drawView();
    return true;
}

std::string TAnimatedScoreView::describeState() const {
    return "animated score at phase " + std::to_string(frame) + ", background colour " + std::to_string(bgIndex) + running();
}

TWindow* createAnimatedScoreWindow(const TRect& bounds) { return artWindow<TAnimatedScoreView>(bounds, "Animated Score"); }
