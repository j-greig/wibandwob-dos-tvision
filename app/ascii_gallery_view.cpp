#define Uses_TKeys
#define Uses_TProgram
#include "ascii_gallery_view.h"

#include "core/files.h"
#include "ui/tab_bar.h"
#include "core/words.h"
#include "ui/input_text.h"

#include <cctype>
#include <sys/stat.h>

using art::ink;

namespace {

const ushort cmGalleryTabChanged = 9910, cmGalleryFileChanged = 9911, cmGalleryOpenFile = 9912;
const ushort cmOpenAnimation = 109;                         // wwdos_app.cpp: opens the file named in infoPtr

const int kFind = 5;                                        // the tab that searches
const char kFirst[] = "admnt", kLast[] = "clmsz";           // the letters under the other tabs

bool underTab(int tab, char first) {
    const int c = std::tolower((unsigned char)first);
    return std::isdigit(c) ? tab == 0 : c >= kFirst[tab] && c <= kLast[tab];
}

using core::lower;

struct TGalleryTabs : TTabBar {
    using TTabBar::TTabBar;
    TColorAttr chosenColour(int tab) const override { return tab == kFind ? ink(0xFFCC00, 0x007070) : TTabBar::chosenColour(tab); }
};

// The primers of the first module that has some.
std::string primerDirectory() {
    struct stat st;
    auto isDir = [&](const std::string& path) { return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode); };
    for (const std::string base : {"modules-private", "modules"})
        for (const std::string& name : ww::entriesOf(base)) {
            const std::string dir = base + "/" + name + "/primers";
            if (name[0] != '.' && isDir(dir)) return dir;
        }
    return isDir("app/primers") ? "app/primers" : "primers";
}

} // namespace

TGalleryPane::TGalleryPane(const TRect& bounds, TScrollBar* bar) : TView(bounds), bar(bar) {
    options |= ofSelectable | ofFirstClick;
    eventMask |= evMouseDown | evKeyDown | evBroadcast;
}

void TGalleryPane::showRows(std::vector<std::string> newRows) {
    rows = std::move(newRows);
    top = 0;
    syncBar();
    drawView();
}

void TGalleryPane::syncBar() {
    if (bar) bar->setParams(top, 0, std::max(0, (int)rows.size() - size.y), size.y - 1, 1);
}

void TGalleryPane::handleEvent(TEvent& event) {
    TView::handleEvent(event);
    if (event.what == evMouseDown) {
        select();
        clicked(event);
    } else if (event.what == evKeyDown) {
        const ushort code = event.keyDown.keyCode;
        if (code != kbUp && code != kbDown && code != kbPgUp && code != kbPgDn && code != kbHome && code != kbEnd) return;
        if (!rows.empty()) key(code);
    } else if (event.what == evBroadcast && event.message.command == cmScrollBarChanged && bar && event.message.infoPtr == bar) {
        top = bar->value;
        drawView();
    } else return;
    clearEvent(event);
}

void TGalleryFileList::draw() {
    for (int y = 0; y < size.y; ++y) {
        const int row = top + y;
        const TColorAttr colour = row == focused && !rows.empty() ? ink(0xFFFFFF, 0x005080) : ink(0xCCCCCC, 0x101010);
        TDrawBuffer b;
        b.moveChar(0, ' ', colour, size.x);
        if (row < (int)rows.size()) b.moveStr(1, TStringView(rows[row]).substr(0, std::max(0, size.x - 2)), colour);
        writeLine(0, y, size.x, 1, b);
    }
}

void TGalleryFileList::handleEvent(TEvent& event) {
    TGalleryPane::handleEvent(event);
    if (event.what != evKeyDown || event.keyDown.keyCode != kbEnter) return;
    if (!rows.empty()) message(owner, evCommand, cmGalleryOpenFile, this);
    clearEvent(event);
}

void TGalleryFileList::clicked(TEvent& event) {
    const int row = top + makeLocal(event.mouse.where).y;
    if (row < 0 || row >= (int)rows.size()) return;
    focusOn(row);
    if (event.mouse.eventFlags & meDoubleClick) message(owner, evCommand, cmGalleryOpenFile, this);
}

// Up from the first goes to the last, and down from the last to the first.
void TGalleryFileList::key(ushort code) {
    if (rows.empty()) return;
    const int last = (int)rows.size() - 1;
    int row = focused;
    switch (code) {
        case kbUp:   row = row > 0 ? row - 1 : last; break;
        case kbDown: row = row < last ? row + 1 : 0; break;
        case kbPgUp: row = std::max(0, row - size.y); break;
        case kbPgDn: row = std::min(last, row + size.y); break;
        case kbHome: row = 0; break;
        case kbEnd:  row = last; break;
    }
    if (row != focused) focusOn(row);
}

void TGalleryFileList::focusOn(int row) {
    focused = row;
    if (focused < top) top = focused;
    else if (focused >= top + size.y) top = focused - size.y + 1;
    syncBar();
    drawView();
    message(owner, evCommand, cmGalleryFileChanged, this);
}

void TGalleryPreview::loadFile(const std::string& newPath) {
    if (newPath == path) return;
    path = newPath;
    std::vector<std::string> lines;
    std::ifstream in(path);
    if (!in) lines.push_back("(cannot open file)");
    for (std::string line; lines.size() < 2000 && std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (lines.empty() && (line.rfind("FPS=", 0) == 0 || line == "----")) continue;      // an animation: its first picture
        if (line == "----") break;
        lines.push_back(line);
    }
    showRows(lines);
}

void TGalleryPreview::draw() {
    for (int y = 0; y < size.y; ++y) {
        const bool hint = rows.empty() && y == size.y / 2;
        const TColorAttr colour = hint ? ink(0x404040, 0) : ink(0xDDDDDD, 0);
        TDrawBuffer b;
        b.moveChar(0, ' ', colour, size.x);
        if (hint) b.moveStr(std::max(0, (size.x - 24) / 2), "Select a file to preview", colour);
        else if (top + y < (int)rows.size()) b.moveStr(0, rows[top + y], colour);
        writeLine(0, y, size.x, 1, b);
    }
}

void TGalleryPreview::key(ushort code) {
    const int last = std::max(0, (int)rows.size() - size.y);
    switch (code) {
        case kbUp:   top = std::max(0, top - 1); break;
        case kbDown: top = std::min(last, top + 1); break;
        case kbPgUp: top = std::max(0, top - size.y); break;
        case kbPgDn: top = std::min(last, top + size.y); break;
        case kbHome: top = 0; break;
        case kbEnd:  top = last; break;
    }
    syncBar();
    drawView();
}

TGalleryWindow::TGalleryWindow(const TRect& bounds, const std::string& primerDir)
    : TWindowInit(&TWindow::initFrame), TWindow(bounds, "ASCII Gallery", wnNoNumber), primerDir(primerDir) {
    options |= ofTileable;
    TRect r = getExtent();
    r.grow(-1, -1);
    const int top = r.a.y + 1, list = r.a.x + std::min(32, r.b.x / 3) - 1;     // the list's own bar is at this column

    insert(tabBar = new TGalleryTabs(TRect(r.a.x, r.a.y, r.b.x, top), {"#-C", "D-L", "M", "N-S", "T-Z", "Find"},
        {ink(0xAAAAAA, 0x202020), ink(0xFFFFFF, 0x007070), ink(0xFFFF00, 0x202020), ink(0xFFFF00, 0x007070)}, cmGalleryTabChanged));
    insert(searchInput = new TInputLine(TRect(r.a.x, top, list, top + 1), 128));
    searchInput->hide();
    insert(listBar = new TScrollBar(TRect(list, top, list + 1, r.b.y)));
    insert(fileList = new TGalleryFileList(TRect(r.a.x, top, list, r.b.y), listBar));
    auto* previewBar = new TScrollBar(TRect(r.b.x - 1, top, r.b.x, r.b.y));
    insert(previewBar);
    insert(preview = new TGalleryPreview(TRect(list + 1, top, r.b.x - 1, r.b.y), previewBar));

    for (const std::string& name : ww::namesIn(primerDir, ".txt")) if (name[0] != '.') allFiles.push_back(name);
    applyFilter();
}

int TGalleryWindow::getSelected() const { return tabBar->selected; }
bool TGalleryWindow::finding() const { return tabBar->selected == kFind; }

void TGalleryWindow::setSelected(int tab) {
    tabBar->choose(std::max(0, std::min(tabBar->count() - 1, tab)));
    chosen();
}

// The search line takes the list's first row while the Find tab is chosen.
void TGalleryWindow::chosen() {
    if (finding()) searchInput->show(); else searchInput->hide();
    TRect r = getExtent();
    r.grow(-1, -1);
    const int top = r.a.y + (finding() ? 2 : 1), list = r.a.x + std::min(32, r.b.x / 3) - 1;
    fileList->changeBounds(TRect(r.a.x, top, list, r.b.y));
    listBar->changeBounds(TRect(list, top, list + 1, r.b.y));
    applyFilter();
    if (finding()) searchInput->select();
}

void TGalleryWindow::setSearchText(const std::string& text) {
    lastSearchText = text;
    ww::setInput(searchInput, text);
    if (finding()) applyFilter();
}

void TGalleryWindow::applyFilter() {
    const std::string wanted = lower(searchInput->data);
    std::vector<std::string> files;
    for (const std::string& name : allFiles)
        if (finding() ? lower(name).find(wanted) != std::string::npos : underTab(tabBar->selected, name[0])) files.push_back(name);
    fileList->setFiles(files);
    if (!finding()) fileList->select();
    updatePreview();
}

void TGalleryWindow::updatePreview() {
    const std::string file = fileList->focusedFile();
    if (file.empty()) preview->clear();
    else preview->loadFile(primerDir + "/" + file);
}

// Tab goes round the list, the preview and, while it shows, the search line.
void TGalleryWindow::cycleFocus(int step) {
    TView* const order[] = {fileList, preview, searchInput};
    const int count = finding() ? 3 : 2;
    int at = 0;
    while (at < count && order[at] != current) ++at;
    order[at == count ? 0 : (at + step + count) % count]->select();
}

void TGalleryWindow::handleEvent(TEvent& event) {
    // Tab before the window's own focus cycle takes it.
    if (event.what == evKeyDown && (event.keyDown.keyCode == kbTab || event.keyDown.keyCode == kbShiftTab)) {
        cycleFocus(event.keyDown.keyCode == kbTab ? 1 : -1);
        clearEvent(event);
        return;
    }
    const bool key = event.what == evKeyDown;
    TWindow::handleEvent(event);                               // it may have closed the window: after anything but a key, nothing of it is read

    if (event.what == evCommand) {
        const ushort command = event.message.command;
        if (command == cmGalleryTabChanged) chosen();
        else if (command == cmGalleryFileChanged) updatePreview();
        else if (command == cmGalleryOpenFile) {
            const std::string path = primerDir + "/" + fileList->focusedFile();
            message(TProgram::application, evCommand, cmOpenAnimation, (void*)path.c_str());
        } else return;
        clearEvent(event);
    } else if (event.what == evKeyDown) {
        const int tab = event.keyDown.charScan.charCode - '1';
        const bool typing = finding() && current == searchInput;
        if (typing && (event.keyDown.keyCode == kbEsc || event.keyDown.keyCode == kbEnter)) fileList->select();
        else if (!typing && tab >= 0 && tab < tabBar->count()) { if (tab != tabBar->selected) setSelected(tab); }
        else return;
        clearEvent(event);
    }

    if (key && finding() && lastSearchText != searchInput->data) {     // the search follows the typing
        lastSearchText = searchInput->data;
        applyFilter();
    }
}

std::string TGalleryWindow::describeState() const {
    return "primer gallery on tab " + std::to_string(getSelected()) + " with " + std::to_string(allFiles.size()) + " files" +
           (lastSearchText.empty() ? "" : "; search \"" + ww::clipText(lastSearchText, 30) + "\"");
}
bool TGalleryWindow::describeText(std::vector<std::string>& out) const {
    out = allFiles;
    return true;
}

TWindow* createAsciiGalleryWindow(const TRect& bounds) { return new TGalleryWindow(bounds, primerDirectory()); }
