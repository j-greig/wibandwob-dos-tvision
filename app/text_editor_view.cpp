#define Uses_TKeys
#define Uses_TText
#include "text_editor_view.h"

#include "figlet_utils.h"
#include "paste_keys.h"

#include <sstream>

TTextEditorView::TTextEditorView(const TRect& bounds, TScrollBar* bar) : TView(bounds), bar(bar) {
    options |= ofSelectable;
    showCursor();
    growMode = gfGrowHiX | gfGrowHiY;
    eventMask |= evBroadcast | evKeyboard;
    rebuildRows();
}

void TTextEditorView::rebuildRows() {
    rows.clear();
    const size_t width = size.x > 0 ? size.x : 80;
    for (size_t li = 0; li < lines.size(); ++li) {
        size_t pos = 0;
        do {
            const TStringView rest = TStringView(lines[li]).substr(pos);
            size_t len = TText::scroll(rest, (int)width, False);        // whole letters: some take two bytes, some two cells
            if (!len && !rest.empty()) len = TText::next(rest);
            rows.push_back({li, pos, len});
            pos += len;
        } while (pos < lines[li].size());
    }
}

// At a break the cursor belongs to the start of the next row.
size_t TTextEditorView::cursorRow() const {
    for (size_t i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        if (r.line != cursorLine || cursorCol < r.start || cursorCol > r.start + r.len) continue;
        if (cursorCol == r.start + r.len && i + 1 < rows.size() && rows[i + 1].line == cursorLine) continue;
        return i;
    }
    return rows.size() - 1;
}

void TTextEditorView::moveRows(int by) {
    const size_t from = cursorRow();
    const int col = strwidth(TStringView(lines[cursorLine]).substr(rows[from].start, cursorCol - rows[from].start));
    const Row& r = rows[std::max(0, std::min((int)rows.size() - 1, (int)from + by))];
    cursorLine = r.line;
    cursorCol = r.start + TText::scroll(TStringView(lines[r.line]).substr(r.start, r.len), col, False);
}

void TTextEditorView::draw() {
    // Window colour (API) or the EGA theme's Turbo Pascal blue (yellow text).
    TColorAttr colour = TColorAttr(TColorRGB(220, 220, 220), TColorRGB(0, 0, 0));
    ww::contentAttr(this, 14, colour);

    for (int y = 0; y < size.y; ++y) {
        TDrawBuffer b;
        b.moveChar(0, ' ', colour, size.x);
        if (scrollTop + y < rows.size()) {
            const Row& r = rows[scrollTop + y];
            b.moveStr(0, TStringView(lines[r.line]).substr(r.start, r.len), colour, size.x);
        }
        writeLine(0, y, size.x, 1, b);
    }

    if (state & sfFocused) {
        const size_t row = cursorRow();
        const int x = strwidth(TStringView(lines[cursorLine]).substr(rows[row].start, cursorCol - rows[row].start)), y = (int)row - (int)scrollTop;
        if (x < size.x && y >= 0 && y < size.y) setCursor(x, y);
    }
}

void TTextEditorView::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (bar && ev.what == evBroadcast && ev.message.command == cmScrollBarChanged && ev.message.infoPtr == bar) {
        if ((int)scrollTop != bar->value) { scrollTop = (size_t)std::max(0, bar->value); drawView(); }
        return;
    }
    ww::normalisePaste(ev);
    if (ev.what != evKeyDown) return;

    std::string& line = lines[cursorLine];
    const bool lastLine = cursorLine + 1 == lines.size();
    switch (ev.keyDown.keyCode) {
        case kbUp:   moveRows(-1); break;
        case kbDown: moveRows(1); break;
        case kbPgUp: moveRows(-size.y); break;
        case kbPgDn: moveRows(size.y); break;
        case kbHome: cursorCol = rows[cursorRow()].start; break;
        case kbEnd: {
            const Row& r = rows[cursorRow()];
            cursorCol = r.start + r.len;
            break;
        }
        case kbLeft:
            if (cursorCol > 0) cursorCol -= TText::prev(line, cursorCol);
            else if (cursorLine > 0) cursorCol = lines[--cursorLine].size();
            break;
        case kbRight:
            if (cursorCol < line.size()) cursorCol += TText::next(TStringView(line).substr(cursorCol));
            else if (!lastLine) { ++cursorLine; cursorCol = 0; }
            break;
        case kbEnter: {
            const std::string rest = line.substr(cursorCol);
            line.erase(cursorCol);
            lines.insert(lines.begin() + ++cursorLine, rest);
            cursorCol = 0;
            break;
        }
        case kbBack:
            if (cursorCol > 0) {
                const size_t back = TText::prev(line, cursorCol);
                line.erase(cursorCol -= back, back);
            } else if (cursorLine > 0) {
                std::string& above = lines[cursorLine - 1];
                cursorCol = above.size();
                above += line;
                lines.erase(lines.begin() + cursorLine--);
            }
            break;
        case kbDel:
            if (cursorCol < line.size()) {
                line.erase(cursorCol, TText::next(TStringView(line).substr(cursorCol)));
            } else if (!lastLine) {
                line += lines[cursorLine + 1];
                lines.erase(lines.begin() + cursorLine + 1);
            }
            break;
        default: {
            if (ev.keyDown.textLength > 1) {                    // Ã¤, â, ã¤: a letter of several bytes
                line.insert(cursorCol, ev.keyDown.text, ev.keyDown.textLength);
                cursorCol += ev.keyDown.textLength;
                break;
            }
            const uchar ch = ev.keyDown.charScan.charCode;
            if (ch < 32 || ch >= 127) return;
            line.insert(cursorCol++, 1, (char)ch);
        }
    }
    rebuildRows();
    scrollToCursor();
    drawView();
    clearEvent(ev);
}

void TTextEditorView::scrollToCursor() {
    const size_t row = cursorRow();
    if (row < scrollTop) scrollTop = row;
    else if (row >= scrollTop + size.y) scrollTop = row - size.y + 1;
    if (bar) bar->setParams((int)scrollTop, 0, std::max(0, (int)rows.size() - size.y), size.y - 1, 1);
}

void TTextEditorView::sendText(const std::string& content, const std::string& mode, const std::string& position) {
    if (mode == "replace") {
        lines = {""};
        insertText(content, 0, 0);
        cursorLine = cursorCol = scrollTop = 0;
    } else if (mode == "insert" && position == "cursor") {
        insertText(content, cursorLine, cursorCol);
    } else if (mode == "insert" && position == "start") {
        insertText(content, 0, 0);
    } else if (mode == "append" || mode == "insert") {
        insertText(content, lines.size() - 1, lines.back().size());
    }
    rebuildRows();
    scrollToCursor();
    drawView();
}

// Leaves the cursor after what went in.
void TTextEditorView::insertText(const std::string& content, size_t line, size_t col) {
    const std::string rest = lines[line].substr(col);
    lines[line].erase(col);
    std::istringstream in(content);
    std::string s;
    for (bool first = true; std::getline(in, s); first = false) {
        if (!first) lines.insert(lines.begin() + ++line, std::string());
        lines[line] += s;
    }
    cursorLine = line;
    cursorCol = lines[line].size();
    lines[line] += rest;
}

void TTextEditorView::setState(ushort s, Boolean en) {
    TView::setState(s, en);
    if (s & sfFocused) drawView();
}

void TTextEditorView::changeBounds(const TRect& b) {
    TView::changeBounds(b);
    rebuildRows();
    scrollToCursor();
    drawView();
}

void TTextEditorView::sendFigletText(const std::string& text, const std::string& font, int width, const std::string& mode) {
    std::string lettering = figlet::render(text, font, width > 0 ? width : size.x - 2);
    sendText(lettering.empty() ? "[ " + text + " ]\n" : lettering, mode, "end");
}

std::string TTextEditorView::describeState() const {
    size_t chars = 0;
    std::string top;
    for (auto& s : lines) {
        chars += s.size();
        if (top.empty()) top = ww::clipText(s, 40);
    }
    return "text editor holding " + std::to_string(lines.size()) + " lines, " + std::to_string(chars) + " characters" +
           (top.empty() ? "" : "; first line: \"" + top + "\"") + "; cursor at line " + std::to_string(cursorLine + 1) +
           ", column " + std::to_string(cursorCol + 1);
}
bool TTextEditorView::describeText(std::vector<std::string>& out) const {
    out = lines;
    return true;
}

TTextEditorWindow::TTextEditorWindow(const TRect& r, const char* title)
    : TWindowInit(&TWindow::initFrame), TTileWindow(r, title ? title : "Text Editor") {}

void TTextEditorWindow::setup() {
    TRect r = inside();
    TScrollBar* bar = sideBar(r);
    insert(editorView = new TTextEditorView(r, bar));
}

TWindow* createTextEditorWindow(const TRect& bounds, const char* title) {
    auto* w = new TTextEditorWindow(bounds, title);
    w->setup();
    return w;
}
