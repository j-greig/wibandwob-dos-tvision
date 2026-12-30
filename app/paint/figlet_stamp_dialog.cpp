#define Uses_TScrollBar
#define Uses_TButton
#define Uses_TLabel
#define Uses_TStringCollection
#define Uses_TProgram
#define Uses_TDeskTop
#include "figlet_stamp_dialog.h"

#include "../figlet_utils.h"
#include "../ui/ui_helpers.h"
#include "../ui/input_text.h"

#include <algorithm>

class TFigletPreview : public TView {
public:
    explicit TFigletPreview(const TRect& bounds) : TView(bounds) { growMode = gfGrowHiX | gfGrowHiY; }
    void draw() override {
        for (int y = 0; y < size.y; ++y) {
            TDrawBuffer b;
            b.moveChar(0, ' ', 0x1F, size.x);
            if (y < (int)lines.size()) b.moveStr(0, TStringView(lines[y]).substr(0, size.x), 0x1F);
            writeLine(0, y, size.x, 1, b);
        }
    }
    std::vector<std::string> lines;
};

// Most of the desk, in its middle.
static TRect stampDialogBounds() {
    const TPoint desk = TProgram::deskTop->size;
    const int w = std::max(60, (int)(desk.x * 0.85)), h = std::max(18, (int)(desk.y * 0.85));
    const int x = (desk.x - w) / 2, y = (desk.y - h) / 2;
    return TRect(x, y, x + w, y + h);
}

TFigletStampDialog::TFigletStampDialog(const std::string& initialText, const std::string& initialFont)
    : TWindowInit(&TDialog::initFrame), TDialog(stampDialogBounds(), "Stamp FIGlet Text"),
      font(initialFont), shownText(initialText) {
    const int w = size.x, h = size.y, top = 3, bottom = h - 4;

    insert(input = new TInputLine(TRect(8, 1, w - 2, 2), 255));
    insert(new TLabel(TRect(2, 1, 7, 2), "~T~ext", input));
    if (!initialText.empty()) ww::setInput(input, shownText);

    auto* bar = new TScrollBar(TRect(23, top, 24, bottom));
    insert(bar);
    insert(fonts = new TListBox(TRect(2, top, 23, bottom), 1, bar));
    insert(new TLabel(TRect(2, 2, 10, 3), "~F~onts", fonts));
    fonts->newList(makeStringCollection(figlet::allFontsSorted()));

    insert(preview = new TFigletPreview(TRect(25, top, w - 2, bottom)));
    insert(new TButton(TRect(w - 26, h - 3, w - 16, h - 1), "~O~K", cmOK, bfDefault));
    insert(new TButton(TRect(w - 14, h - 3, w - 2, h - 1), "Cancel", cmCancel, bfNormal));
    updatePreview();
    input->select();
}

std::string TFigletStampDialog::text() const {
    char typed[256] = {};
    input->getData(typed);
    return typed;
}

void TFigletStampDialog::updatePreview() {
    preview->lines = figlet::renderLines(shownText.empty() ? "Preview" : shownText, font, preview->size.x);
    if (preview->lines.empty()) preview->lines = {"(no preview)"};
    preview->drawView();
}

void TFigletStampDialog::handleEvent(TEvent& event) {
    TDialog::handleEvent(event);
    const std::string now = text();
    if (fonts->focused == shownFont && now == shownText) return;
    if (fonts->focused != shownFont) font = figlet::fontByIndex(shownFont = fonts->focused);
    shownText = now;
    updatePreview();
}
