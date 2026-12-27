#define Uses_TMenu
#define Uses_TMenuItem
#define Uses_TMenuBox
#define Uses_TProgram
#define Uses_TDialog
#define Uses_TInputLine
#define Uses_TLabel
#define Uses_TButton
#define Uses_TListBox
#define Uses_TStringCollection
#define Uses_TKeys
#include "figlet_text_view.h"

#include "figlet_utils.h"
#include "notitle_frame.h"
#include "ui/ui_helpers.h"
#include "ui/input_text.h"

namespace {

// The values app_commands.h gives them.
const ushort cmCtxToggleShadow = 250, cmCtxClearTitle = 251, cmCtxToggleFrame = 252, cmCtxGalleryToggle = 253;

TMenuItem* item(const char* name, ushort command, TMenuItem* next = nullptr) {
    return new TMenuItem(name, command, kbNoKey, hcNoContext, nullptr, next);
}

// The command a person picks from a menu at a point, 0 for none.
ushort pick(TGroup* host, TPoint where, TMenuItem* items) {
    if (!host) return 0;
    auto* box = new TMenuBox(TRect(where, host->getExtent().b), new TMenu(*items), nullptr);
    const ushort command = host->execView(box);
    TObject::destroy(box);
    return command;
}

// Runs a dialog of these views, in their tab order, with OK and Cancel after them.
template <class Ok>
void ask(int w, int h, const char* title, int buttonsX, std::initializer_list<TView*> views, Ok onOk) {
    auto* d = new TDialog(TRect(0, 0, w, h), title);
    d->options |= ofCentered;
    for (TView* v : views) d->insert(v);
    d->insert(new TButton(TRect(buttonsX, h - 3, buttonsX + 12, h - 1), "~O~K", cmOK, bfDefault));
    d->insert(new TButton(TRect(buttonsX + 14, h - 3, buttonsX + 26, h - 1), "Cancel", cmCancel, bfNormal));
    if (TProgram::application->execView(d) == cmOK) onOk();
    TObject::destroy(d);
}

TFrame* solidFrame(TRect r) { return new TNoTitleFrame(r); }
TFrame* ghostFrame(TRect r) { return new TGhostFrame(r); }

} // namespace

TFigletTextView::TFigletTextView(const TRect& bounds, const std::string& text, const std::string& font)
    : TView(bounds), text(text), font(font) {
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evMouseDown;
    render();
}

void TFigletTextView::render() {
    lettering = figlet::renderLines(text, font, size.x);
    if (lettering.empty() && !text.empty()) lettering = {"[ " + text + " ]", "(no figlet program here)"};
    drawView();
}

void TFigletTextView::draw() {
    // Window colour (API) or the EGA theme's blue window (yellow letters); a colour set
    // through figlet_set_color keeps its own.
    TColorAttr colour;
    if (!ww::contentAttr(this, 14, colour, (uint32_t)fg == 0xFFFFFF && (uint32_t)bg == 0)) colour = TColorAttr(fg, bg);
    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', colour, size.x);
        if (y < (int)lettering.size()) b.moveStr(0, lettering[y], colour, (ushort)size.x);    // clipped by cells: a byte cut splits UTF-8 glyphs
        writeLine(0, y, size.x, 1, b);
    }
}

void TFigletTextView::handleEvent(TEvent& event) {
    TView::handleEvent(event);
    if (event.what != evMouseDown) return;
    if ((event.mouse.buttons & mbLeftButton) && (event.mouse.eventFlags & meDoubleClick)) showEditTextDialog();
    else if (event.mouse.buttons & mbRightButton) showFontMenu(event.mouse.where);
    else return;
    clearEvent(event);
}

// Every render runs figlet, so a move or a new height does not.
void TFigletTextView::changeBounds(const TRect& bounds) {
    const int width = size.x;
    TView::changeBounds(bounds);
    if (size.x != width) render(); else drawView();
}

void TFigletTextView::showEditTextDialog() {
    auto* input = new TInputLine(TRect(3, 3, 47, 4), 255);
    ww::setInput(input, text);
    ask(50, 8, "Edit FIGlet Text", 18, {input, new TLabel(TRect(3, 2, 20, 3), "~T~ext:", input)}, [&] {
        char typed[256] = {};
        input->getData(typed);
        if (!*typed || typed == text) return;
        setText(typed);
        if (auto* w = dynamic_cast<TTileWindow*>(owner)) w->setTitle(text);
    });
}

void TFigletTextView::showFontListDialog() {
    const auto& fonts = figlet::allFontsSorted();
    auto* bar = new TScrollBar(TRect(36, 2, 37, 16));
    auto* list = new TListBox(TRect(3, 2, 36, 16), 1, bar);
    list->newList(makeStringCollection(fonts));
    list->focusItem(std::max(0, figlet::fontIndex(font)));
    ask(40, 20, "All Fonts", 3, {bar, list}, [&] {
        if (list->focused < (int)fonts.size()) setFont(fonts[list->focused]);
    });
}

void TFigletTextView::showFontMenu(TPoint where) {
    const auto& categories = figlet::catalogue().categories;
    TMenuItem* fonts = &newLine();
    fonts->next = item("~M~ore Fonts...", cmFigletMoreFonts);
    for (size_t i = categories.size(); i-- > 0;)
        if (TMenuItem* items = figlet::buildCategoryMenuItems(categories[i], cmFigletCatFontBase, font))
            fonts = new TMenuItem(categories[i].name, kbNoKey, new TMenu(*items), hcNoContext, fonts);

    const ushort command = pick(owner, where, item("Edit ~T~ext...", cmFigletEditText,
        new TMenuItem("~F~ont", kbNoKey, new TMenu(*fonts), hcNoContext, nullptr)));
    if (command == cmFigletEditText) showEditTextDialog();
    else if (command == cmFigletMoreFonts) showFontListDialog();
    else if (command >= cmFigletCatFontBase) {
        const std::string& name = figlet::fontByIndex(command - cmFigletCatFontBase);
        if (!name.empty()) setFont(name);
    }
}

std::string TFigletTextView::describeState() const {
    return "FIGlet lettering of \"" + ww::clipText(text, 40) + "\" in the font " + font + ", " +
           std::to_string(lettering.size()) + " rows tall";
}
bool TFigletTextView::describeText(std::vector<std::string>& out) const {
    out = ww::splitText(text);
    return true;
}

TFigletTextWindow::TFigletTextWindow(const TRect& bounds, const std::string& text, const std::string& font,
                                     bool frameless, bool shadowless)
    : TWindowInit(frameless ? &ghostFrame : &solidFrame), TTileWindow(bounds, text.c_str()), frameless(frameless) {
    if (shadowless) state &= ~sfShadow;
    insert(figletView = new TFigletTextView(room(), text, font));
}

// A right click on the frame, or anywhere on a window without one, is for the window; inside, for the lettering.
void TFigletTextWindow::handleEvent(TEvent& event) {
    if (event.what == evMouseDown && event.mouse.buttons == mbRightButton &&
        (frameless || !inside().contains(makeLocal(event.mouse.where)))) {
        showWindowMenu(event.mouse.where);
        clearEvent(event);
        return;
    }
    TWindow::handleEvent(event);
}

void TFigletTextWindow::showWindowMenu(TPoint where) {
    const bool shadow = state & sfShadow, titled = title && *title;
    switch (pick(owner, where,
        item(shadow ? "Shadow ~O~ff" : "Shadow ~O~n", cmCtxToggleShadow,
        item(titled ? "Clear ~T~itle" : "Restore ~T~itle", cmCtxClearTitle,
        item(frameless ? "Show ~F~rame" : "Hide ~F~rame", cmCtxToggleFrame,
        item("~G~allery Mode", cmCtxGalleryToggle)))))) {
        case cmCtxToggleShadow:
            setState(sfShadow, !shadow);
            owner->drawView();
            break;
        case cmCtxClearTitle:
            if (titled) savedTitle = title;
            setTitle(titled ? "" : savedTitle);
            break;
        case cmCtxToggleFrame: {
            const TRect r = frame->getBounds();
            remove(frame);
            destroy(frame);
            frameless = !frameless;
            frame = frameless ? ghostFrame(r) : solidFrame(r);
            insertBefore(frame, nullptr);      // the last child, as TWindow puts it
            figletView->changeBounds(room());
            owner->drawView();                 // clears what the old frame left
            break;
        }
        case cmCtxGalleryToggle: {
            TEvent e {};
            e.what = evCommand;
            e.message.command = cmCtxGalleryToggle;
            putEvent(e);
        }
    }
}
