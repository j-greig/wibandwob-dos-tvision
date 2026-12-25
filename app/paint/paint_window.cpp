#define Uses_TMenuBar
#define Uses_TSubMenu
#define Uses_TMenuItem
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TFileDialog
#define Uses_MsgBox
#define Uses_TClipboard
#include "paint_window.h"

#include "../core/files.h"
#include "../figlet_utils.h"
#include "figlet_stamp_dialog.h"
#include "paint_panels.h"
#include "paint_wwp_codec.h"

#include <iterator>
#include <sys/stat.h>

namespace {

// From 600, clear of tvterm's (500 to 503).
enum : ushort {
    cmPaintClose = 600, cmPaintSave, cmPaintSaveAs, cmPaintOpen, cmPaintExportAnsi,
    cmPaintClear = 610, cmPaintCopyText,
    cmPaintMode = 620,          // and the next four: a PixelMode each
    cmPaintStampFiglet = 630
};

const int kToolsWidth = 16, kPaletteWidth = 20;

void say(const std::string& text) { messageBox(text, mfInformation | mfOKButton); }
void fail(const std::string& text) { messageBox(text, mfError | mfOKButton); }

// Asks for a file in paintings/; "" when the person cancels.
std::string askFile(const char* pattern, const std::string& start, const char* title, ushort button) {
    mkdir("paintings", 0755);
    char name[MAXPATH];
    snprintf(name, sizeof(name), "%s", (start.empty() ? pattern : start).c_str());
    auto* dialog = new TFileDialog(pattern, title, "~N~ame", button, 100);
    return TProgram::application->executeDialog(dialog, name) == cmCancel ? "" : name;
}

std::string withEnding(const std::string& path, const char* ending) {
    return path.empty() || ww::endsWith(path, ending) ? path : path + ending;
}

} // namespace

TPaintWindow::TPaintWindow(const TRect& bounds) : TWindowInit(&TWindow::initFrame), TTileWindow(bounds, "Paint") {
    buildLayout();
}

// The views are made again for every new size, all but the canvas: the painting, the tool, the inks and the
// mode are its own.
void TPaintWindow::buildLayout() {
    if (canvas) canvas->statusView = nullptr;
    std::vector<TView*> old;
    for (TView* v = first(); v; v = v->nextView()) if (v != frame) old.push_back(v);
    for (TView* v : old) { remove(v); if (v != canvas) destroy(v); }
    auto placeCanvas = [this](const TRect& r) {
        if (canvas) canvas->changeBounds(r); else canvas = new TPaintCanvasView(r);
        insert(canvas);
    };

    TRect r = inside();
    if (bare) {
        placeCanvas(r);
        canvas->select();
        return;
    }

    insert(new TMenuBar(TRect(r.a.x, r.a.y, r.b.x, r.a.y + 1),
        *new TSubMenu("~F~ile", kbAltF) +
            *new TMenuItem("~S~ave", cmPaintSave, kbNoKey) +
            *new TMenuItem("Save ~A~s...", cmPaintSaveAs, kbNoKey) +
            *new TMenuItem("~O~pen...", cmPaintOpen, kbNoKey) +
            newLine() +
            *new TMenuItem("E~x~port ANSI...", cmPaintExportAnsi, kbNoKey) +
            newLine() +
            *new TMenuItem("~C~lose", cmPaintClose, kbNoKey) +
        *new TSubMenu("~E~dit", kbAltE) +
            *new TMenuItem("C~l~ear Canvas", cmPaintClear, kbNoKey) +
            *new TMenuItem("~C~opy as Text", cmPaintCopyText, kbCtrlIns) +
            newLine() +
            *new TMenuItem("Stamp ~F~IGlet...", cmPaintStampFiglet, kbNoKey) +
        *new TSubMenu("~M~ode", kbAltM) +
            *new TMenuItem("~F~ull Block", cmPaintMode + (int)PixelMode::Full, kbNoKey) +
            *new TMenuItem("Half ~Y~", cmPaintMode + (int)PixelMode::HalfY, kbNoKey) +
            *new TMenuItem("Half ~X~", cmPaintMode + (int)PixelMode::HalfX, kbNoKey) +
            *new TMenuItem("~Q~uarter", cmPaintMode + (int)PixelMode::Quarter, kbNoKey) +
            *new TMenuItem("~T~ext", cmPaintMode + (int)PixelMode::Text, kbNoKey)));

    const TRect status(r.a.x, r.b.y - 1, r.b.x, r.b.y);
    ++r.a.y;
    --r.b.y;
    TRect tools = r, palette = r;
    r.a.x = tools.b.x = std::min(r.a.x + kToolsWidth, r.b.x);
    r.b.x = palette.a.x = std::max(r.b.x - kPaletteWidth, r.a.x);
    placeCanvas(r);
    insert(new TPaintToolPanel(tools, canvas));
    insert(new TPaintPaletteView(palette, canvas));
    insert(canvas->statusView = new TPaintStatusView(status, canvas));
    canvas->select();
}

void TPaintWindow::changeBounds(const TRect& bounds) {
    const TPoint was = size;
    TWindow::changeBounds(bounds);
    if (size != was) buildLayout();
}

void TPaintWindow::handleEvent(TEvent& event) {
    TWindow::handleEvent(event);
    if (event.what != evCommand) return;
    const ushort command = event.message.command;
    if (command >= cmPaintMode && command <= cmPaintMode + (int)PixelMode::Text)
        canvas->setPixelMode(PixelMode(command - cmPaintMode));
    else switch (command) {
        case cmPaintClose:       close(); break;
        case cmPaintSave:        if (filePath.empty()) saveAs(); else save(filePath); break;
        case cmPaintSaveAs:      saveAs(); break;
        case cmPaintOpen:        open(); break;
        case cmPaintExportAnsi:  exportAnsi(); break;
        case cmPaintStampFiglet: stampFiglet(); break;
        case cmPaintClear:
            if (messageBox("Clear entire canvas?", mfConfirmation | mfYesButton | mfNoButton) == cmYes) canvas->clear();
            break;
        case cmPaintCopyText:
            TClipboard::setText(canvas->exportText());
            say("Canvas copied to clipboard as text.");
            break;
        default: return;
    }
    clearEvent(event);
}

void TPaintWindow::updateTitle() {
    std::string t = "Paint";
    if (!filePath.empty()) t += " \xC4 " + filePath.substr(filePath.find_last_of("/\\") + 1);
    setTitle(t + (changed ? " *" : ""));
}

void TPaintWindow::save(const std::string& path) {
    if (!saveWwpFile(path, buildWwpJson(canvas))) return fail("Error saving file.");
    setFilePath(path);
    say("Saved.");
}

void TPaintWindow::saveAs() {
    const std::string path = withEnding(askFile("paintings/*.wwp", filePath, "Save Paint As", fdOKButton), ".wwp");
    if (!path.empty()) save(path);
}

void TPaintWindow::open() {
    const std::string path = askFile("paintings/*.wwp", "", "Open Paint File", fdOpenButton);
    if (path.empty()) return;
    std::ifstream in(path);
    if (!in) return fail("Cannot open: " + path);
    const std::string data {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const int cols = parseIntAfter(data, 0, "cols"), rows = parseIntAfter(data, 0, "rows");
    if (cols <= 0 || rows <= 0) return fail("Invalid .wwp file (missing cols/rows).");
    if (cols != canvas->getCols() || rows != canvas->getRows()) {       // a window that fits it, or the desk
        const TPoint room = owner ? owner->size : TPoint {120, 40};
        const int w = std::min(cols + kToolsWidth + kPaletteWidth + 2, (int)room.x), h = std::min(rows + 4, (int)room.y);
        changeBounds(TRect(origin.x, origin.y, origin.x + w, origin.y + h));
    }
    if (!loadWwpFromString(data, canvas)) return fail("Invalid .wwp file (missing cells).");
    setFilePath(path);
    canvas->drawView();
}

void TPaintWindow::exportAnsi() {
    std::string start = filePath;
    if (ww::endsWith(start, ".wwp")) start.replace(start.size() - 4, 4, ".ans");
    const std::string path = withEnding(askFile("paintings/*.ans", start, "Export ANSI", fdOKButton), ".ans");
    if (path.empty()) return;
    std::ofstream out(path);
    if (!out) return fail("Error writing file.");
    out << canvas->exportAnsi();
    say("Exported to " + path);
}

void TPaintWindow::stampFiglet() {
    auto* dialog = new TFigletStampDialog(figletText, figletFont);
    const bool ok = TProgram::application->execView(dialog) == cmOK;
    const std::string text = dialog->text(), font = dialog->font;
    destroy(dialog);
    if (!ok || text.empty()) return;

    const auto lines = figlet::renderLines(text, font, canvas->getCols());
    if (lines.empty()) return fail("FIGlet render failed (bad font name?).");
    // Its blanks let what is under them show.
    for (int y = 0; y < (int)lines.size() && canvas->getY() + y < canvas->getRows(); ++y)
        for (int x = 0; x < (int)lines[y].size() && canvas->getX() + x < canvas->getCols(); ++x) {
            if (lines[y][x] == ' ') continue;
            PaintCell& c = canvas->cellAt(canvas->getX() + x, canvas->getY() + y);
            c.textChar = lines[y][x];
            c.textFg = canvas->getFg();
            c.textBg = canvas->getBg();
        }
    figletText = text;
    figletFont = font;
    changed = true;
    canvas->drawView();
}

TWindow* createPaintWindow(const TRect& bounds) { return new TPaintWindow(bounds); }

std::string TPaintWindow::describeState() const {
    int inked = 0;
    for (auto& s : ww::splitText(canvas->exportText())) for (char ch : s) inked += ch != ' ';
    return "paint canvas " + std::to_string(canvas->getCols()) + "x" + std::to_string(canvas->getRows()) + " with " +
           std::to_string(inked) + " cells inked" + (filePath.empty() ? ", not saved" : ", file " + filePath) +
           (changed ? ", changed since saved" : "");
}
bool TPaintWindow::describeText(std::vector<std::string>& out) const {
    out = ww::splitText(canvas->exportText());
    return true;
}
