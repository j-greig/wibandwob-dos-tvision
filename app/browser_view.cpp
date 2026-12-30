/*---------------------------------------------------------*/
/*                                                         */
/*   browser_view.cpp - TUI Browser Window Implementation  */
/*   Fetches URLs via Python API, renders markdown text    */
/*                                                         */
/*---------------------------------------------------------*/

#include "browser_view.h"
#include "core/json_utils.h"
#include "ui/input_text.h"

#define Uses_TInputLine
#define Uses_TDialog
#define Uses_TButton
#define Uses_TLabel
#define Uses_THardwareInfo
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TText
#include <tvision/tv.h>

#include <sstream>
#include <algorithm>
#include <array>
#include <set>

/*---------------------------------------------------------*/
/*  TBrowserContentView Implementation                     */
/*---------------------------------------------------------*/

TBrowserContentView::TBrowserContentView(const TRect& bounds, TScrollBar* hScroll, TScrollBar* vScroll)
    : LinePane(bounds, hScroll, vScroll)
{
}

namespace {

struct AnsiRgbState {
    TColorRGB fg {255, 255, 255};
    TColorRGB bg {0, 0, 0};
    TColorRGB defaultFg {255, 255, 255};
    TColorRGB defaultBg {0, 0, 0};
    bool bold {false};
};

static const std::array<TColorRGB, 16> kAnsi16 = {
    TColorRGB(0x00,0x00,0x00), TColorRGB(0x80,0x00,0x00), TColorRGB(0x00,0x80,0x00), TColorRGB(0x80,0x80,0x00),
    TColorRGB(0x00,0x00,0x80), TColorRGB(0x80,0x00,0x80), TColorRGB(0x00,0x80,0x80), TColorRGB(0xC0,0xC0,0xC0),
    TColorRGB(0x80,0x80,0x80), TColorRGB(0xFF,0x00,0x00), TColorRGB(0x00,0xFF,0x00), TColorRGB(0xFF,0xFF,0x00),
    TColorRGB(0x00,0x00,0xFF), TColorRGB(0xFF,0x00,0xFF), TColorRGB(0x00,0xFF,0xFF), TColorRGB(0xFF,0xFF,0xFF)
};

static TColorRGB xtermToRgb(int idx) {
    if (idx < 0) idx = 0;
    if (idx > 255) idx = 255;
    if (idx < 16) return kAnsi16[(size_t) idx];
    if (idx >= 232) {
        int v = 8 + (idx - 232) * 10;
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        return TColorRGB((uint8_t) v, (uint8_t) v, (uint8_t) v);
    }
    int n = idx - 16;
    int r = n / 36;
    int g = (n / 6) % 6;
    int b = n % 6;
    auto level = [] (int c) -> uint8_t {
        return c == 0 ? 0 : (uint8_t) (55 + c * 40);
    };
    return TColorRGB(level(r), level(g), level(b));
}

static void appendStyled(
    TBrowserContentView::StyledLine &line,
    std::string &buf,
    const AnsiRgbState &state
) {
    if (buf.empty()) return;
    TColorRGB fg = state.fg;
    if (state.bold) {
        fg = TColorRGB(
            (uint8_t) std::min(255, (int) fg.getRed() + 32),
            (uint8_t) std::min(255, (int) fg.getGreen() + 32),
            (uint8_t) std::min(255, (int) fg.getBlue() + 32)
        );
    }
    TColorAttr attr(fg, state.bg);
    if (!line.segs.empty() && line.segs.back().attr == attr) {
        line.segs.back().text += buf;
    } else {
        line.segs.push_back({buf, attr});
    }
    line.length += (int) buf.size();
    buf.clear();
}

static void applySgr(const std::vector<int> &params, AnsiRgbState &state) {
    if (params.empty()) {
        state.fg = state.defaultFg;
        state.bg = state.defaultBg;
        state.bold = false;
        return;
    }
    for (size_t i = 0; i < params.size(); ++i) {
        int p = params[i];
        if (p == 0) {
            state.fg = state.defaultFg;
            state.bg = state.defaultBg;
            state.bold = false;
        } else if (p == 1) {
            state.bold = true;
        } else if (p == 22) {
            state.bold = false;
        } else if (p >= 30 && p <= 37) {
            state.fg = kAnsi16[(size_t) (p - 30)];
        } else if (p >= 90 && p <= 97) {
            state.fg = kAnsi16[(size_t) (p - 90 + 8)];
        } else if (p >= 40 && p <= 47) {
            state.bg = kAnsi16[(size_t) (p - 40)];
        } else if (p >= 100 && p <= 107) {
            state.bg = kAnsi16[(size_t) (p - 100 + 8)];
        } else if (p == 39) {
            state.fg = state.defaultFg;
            state.bold = false;
        } else if (p == 49) {
            state.bg = state.defaultBg;
        } else if ((p == 38 || p == 48) && i + 1 < params.size()) {
            bool isFg = (p == 38);
            int mode = params[++i];
            if (mode == 2 && i + 3 < params.size()) {
                uint8_t r = (uint8_t) std::max(0, std::min(255, params[++i]));
                uint8_t g = (uint8_t) std::max(0, std::min(255, params[++i]));
                uint8_t b = (uint8_t) std::max(0, std::min(255, params[++i]));
                if (isFg) state.fg = TColorRGB(r, g, b);
                else state.bg = TColorRGB(r, g, b);
            } else if (mode == 5 && i + 1 < params.size()) {
                int idx = params[++i];
                TColorRGB rgb = xtermToRgb(idx);
                if (isFg) state.fg = rgb;
                else state.bg = rgb;
            }
        }
    }
}

static TBrowserContentView::StyledLine parseAnsiLine(const std::string &text, TColorAttr defaultAttr) {
    TBrowserContentView::StyledLine line;
    AnsiRgbState state;
    uint8_t bios = (uint8_t) (unsigned char) defaultAttr;
    state.defaultFg = kAnsi16[(size_t) (bios & 0x0F)];
    state.defaultBg = kAnsi16[(size_t) ((bios >> 4) & 0x0F)];
    state.fg = state.defaultFg;
    state.bg = state.defaultBg;
    std::string buf;
    size_t i = 0;
    while (i < text.size()) {
        unsigned char c = (unsigned char) text[i++];
        if (c == 0x1B && i < text.size() && text[i] == '[') {
            appendStyled(line, buf, state);
            ++i; // Skip '['
            std::vector<int> params;
            std::string num;
            char finalByte = '\0';
            while (i < text.size()) {
                char ch = text[i++];
                if (ch >= '0' && ch <= '9') {
                    num.push_back(ch);
                } else if (ch == ';') {
                    params.push_back(num.empty() ? 0 : std::atoi(num.c_str()));
                    num.clear();
                } else if (ch >= 0x40 && ch <= 0x7E) {
                    if (!num.empty()) {
                        params.push_back(std::atoi(num.c_str()));
                        num.clear();
                    }
                    finalByte = ch;
                    break;
                }
            }
            if (finalByte == 'm') {
                applySgr(params, state);
            }
            continue;
        }
        if (c != '\r')
            buf.push_back((char) c);
    }
    appendStyled(line, buf, state);
    return line;
}

static std::string trimCopyText(std::string s) {
    auto isSpace = [] (char c) -> bool {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (!s.empty() && isSpace(s.front()))
        s.erase(s.begin());
    while (!s.empty() && isSpace(s.back()))
        s.pop_back();
    return s;
}

// Convert markdown links like "[label](url)" (including multiline labels)
// into a copy-friendly plain form:
// label
// url
static std::string flattenMarkdownLinks(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    size_t i = 0;
    while (i < in.size()) {
        if (in[i] != '[') {
            out.push_back(in[i++]);
            continue;
        }

        size_t closeBracket = in.find(']', i + 1);
        if (closeBracket == std::string::npos) {
            out.push_back(in[i++]);
            continue;
        }

        size_t urlOpen = closeBracket + 1;
        while (urlOpen < in.size() &&
               (in[urlOpen] == ' ' || in[urlOpen] == '\t' || in[urlOpen] == '\r' || in[urlOpen] == '\n')) {
            ++urlOpen;
        }
        if (urlOpen >= in.size() || in[urlOpen] != '(') {
            out.push_back(in[i++]);
            continue;
        }

        size_t closeParen = in.find(')', urlOpen + 1);
        if (closeParen == std::string::npos) {
            out.push_back(in[i++]);
            continue;
        }

        std::string label = trimCopyText(in.substr(i + 1, closeBracket - (i + 1)));
        std::string url = trimCopyText(in.substr(urlOpen + 1, closeParen - (urlOpen + 1)));
        if (!label.empty() && !url.empty()) {
            out += label;
            out.push_back('\n');
            out += url;
        } else if (!label.empty()) {
            out += label;
        } else if (!url.empty()) {
            out += url;
        }
        i = closeParen + 1;
    }
    return out;
}

} // namespace

void TBrowserContentView::draw() {
    ww::paintRows(*this, delta.y, (int) styledLines.size(), getColor(1), [this](int i, TDrawBuffer& b) {
        int x = 0;
        for (const auto &seg : styledLines[i].segs) {
            if (x >= size.x) break;
            b.moveStr((ushort) x, seg.text, seg.attr);
            x += (int) TText::width(seg.text);
        }
    });
}

void TBrowserContentView::setContent(const std::vector<std::string>& newLines) {
    sourceLines = newLines;
    rebuild();
    scrollToTop();
    drawView();
}

void TBrowserContentView::clear() {
    setContent({});
}

std::string TBrowserContentView::getPlainText() const {
    std::string out;
    for (size_t i = 0; i < sourceLines.size(); ++i) {
        out += sourceLines[i];
        if (i + 1 < sourceLines.size())
            out.push_back('\n');
    }
    return out;
}

void TBrowserContentView::rebuild() {
    styledLines.clear();
    for (const auto& line : sourceLines) styledLines.push_back(parseAnsiLine(line, getColor(1)));
    setLineCount(styledLines.size());
}

/*---------------------------------------------------------*/
/*  TBrowserWindow Implementation                          */
/*---------------------------------------------------------*/

TBrowserWindow::TBrowserWindow(const TRect& bounds)
    : TWindow(bounds, "Browser", wnNoNumber),
      TWindowInit(&TBrowserWindow::initFrame)
{
    options |= ofTileable;
    eventMask |= evBroadcast;

    // Create vertical scrollbar for content
    TRect sbRect = getExtent();
    sbRect.a.x = sbRect.b.x - 1;
    sbRect.a.y = 2;   // Below URL bar row
    sbRect.b.y -= 3;  // Above status + hints rows
    vScrollBar = new TScrollBar(sbRect);
    insert(vScrollBar);

    // Create content view (interior minus URL bar, status, hints, scrollbar)
    TRect contentRect = getExtent();
    contentRect.grow(-1, -1);  // Shrink by frame
    contentRect.a.y += 1;     // Below URL bar
    contentRect.b.y -= 2;     // Above status bar + key hints
    contentRect.b.x -= 1;     // Room for scrollbar
    contentView = new TBrowserContentView(contentRect, nullptr, vScrollBar);
    insert(contentView);
}

TBrowserWindow::~TBrowserWindow() {
    cancelFetch();
    stopPollTimer();
}

TFrame* TBrowserWindow::initFrame(TRect r) {
    return new TFrame(r);
}

void TBrowserWindow::changeBounds(const TRect& bounds) {
    TWindow::changeBounds(bounds);
    layoutChildren();
    drawView();
}

void TBrowserWindow::layoutChildren() {
    if (!contentView) return;

    TRect ext = getExtent();
    ext.grow(-1, -1);

    // Scrollbar: rightmost column
    if (vScrollBar) {
        TRect sbRect = getExtent();
        sbRect.a.x = sbRect.b.x - 2;  // Inside frame, rightmost
        sbRect.b.x = sbRect.b.x - 1;
        sbRect.a.y = 2;
        sbRect.b.y = ext.b.y - 1;  // Above status + hints
        vScrollBar->changeBounds(sbRect);
    }

    // Content view
    TRect contentRect = ext;
    contentRect.a.y += 1;    // Below URL bar
    contentRect.b.y -= 2;    // Above status + hints
    contentRect.b.x -= 1;    // Room for scrollbar
    contentView->changeBounds(contentRect);
}

void TBrowserWindow::handleEvent(TEvent& event) {
    TWindow::handleEvent(event);

    // Timer-driven poll for async fetch
    if (event.what == evBroadcast && event.message.command == cmTimerExpired) {
        if (pollTimerId != 0 && event.message.infoPtr == pollTimerId) {
            pollFetch();
            clearEvent(event);
            return;
        }
    }

    if (event.what == evKeyDown && contentView->scrollKey(event.keyDown.keyCode)) {
        clearEvent(event);
        drawView();
    } else if (event.what == evKeyDown) {
        switch (event.keyDown.keyCode) {
            case kbCtrlIns:
                copyPageToClipboard();
                clearEvent(event);
                break;
            default:
                // Check for character keys
                char ch = event.keyDown.charScan.charCode;
                switch (ch) {
                    case 'g':
                    case 'G':
                        promptForUrl();
                        clearEvent(event);
                        break;
                    case 'b':
                        navigate(-1);
                        clearEvent(event);
                        break;
                    case 'f':
                        navigate(1);
                        clearEvent(event);
                        break;
                    case 'r':
                    case 'R':
                        if (!currentUrl.empty()) fetchUrl(currentUrl);
                        clearEvent(event);
                        break;
                    case 'i':
                    case 'I':
                        cycleImageMode();
                        clearEvent(event);
                        break;
                    case 'y':
                    case 'Y':
                        copyPageToClipboard();
                        clearEvent(event);
                        break;
                }
                break;
        }
        drawView();
    }

    if (event.what == evCommand && event.message.command == cmCopy) {
        copyPageToClipboard();
        clearEvent(event);
    }
}

void TBrowserWindow::draw() {
    TWindow::draw();
    drawUrlBar();
    drawStatusBar();
    drawKeyHints();
}

void TBrowserWindow::drawUrlBar() {
    TDrawBuffer buf;
    TColorAttr urlColor = getColor(1);
    TColorAttr labelColor = getColor(1);

    int w = size.x - 2;  // Interior width (minus frame)
    if (w <= 0) return;

    buf.moveChar(0, ' ', urlColor, w);

    // "URL: " prefix
    buf.moveStr(0, " URL: ", labelColor);

    // Show current URL or placeholder
    std::string display = currentUrl.empty() ? "(press g to navigate)" : currentUrl;
    if (static_cast<int>(display.size()) > w - 7) {
        display = display.substr(0, w - 10) + "...";
    }
    buf.moveStr(6, display.c_str(), urlColor);

    writeLine(1, 1, w, 1, buf);
}

void TBrowserWindow::drawStatusBar() {
    TDrawBuffer buf;
    TColorAttr statusColor = getColor(1);

    int w = size.x - 2;
    int y = size.y - 3;  // Two rows from bottom (inside frame)
    if (w <= 0 || y < 0) return;

    buf.moveChar(0, ' ', statusColor, w);

    std::string status;
    switch (fetchState) {
        case Idle:
            status = pageTitle.empty() ? "Ready" : pageTitle;
            break;
        case Fetching:
            status = "Fetching...";
            break;
        case Ready:
            status = pageTitle.empty() ? "Done" : pageTitle;
            break;
        case Error:
            status = "Error: " + errorMessage;
            break;
    }

    status += "  [images:" + imageMode + "]";
    if (static_cast<int>(status.size()) > w - 1) {
        status = status.substr(0, w - 4) + "...";
    }
    buf.moveStr(1, status.c_str(), statusColor);

    writeLine(1, y, w, 1, buf);
}

void TBrowserWindow::drawKeyHints() {
    TDrawBuffer buf;
    TColorAttr hintColor = getColor(1);

    int w = size.x - 2;
    int y = size.y - 2;  // Bottom row inside frame
    if (w <= 0 || y < 0) return;

    buf.moveChar(0, ' ', hintColor, w);
    buf.moveStr(1, "g:Go  b:Back  f:Fwd  r:Refresh  i:Images  y:Copy  PgUp/PgDn:Scroll  Esc:Close", hintColor);

    writeLine(1, y, w, 1, buf);
}

void TBrowserWindow::copyPageToClipboard() {
    std::string text = latestMarkdown.empty()
        ? (contentView ? contentView->getPlainText() : std::string())
        : latestMarkdown;
    text = flattenMarkdownLinks(text);

    if (!latestImageUrls.empty()) {
        if (!text.empty() && text.back() != '\n')
            text.push_back('\n');
        text += "\nImage URLs:\n";
        for (const auto &u : latestImageUrls) {
            text += u;
            text.push_back('\n');
        }
    }

    if (!text.empty()) {
        THardwareInfo::setClipboardText(TStringView(text.data(), text.size()));
    }
}

void TBrowserWindow::promptForUrl() {
    // Simple input dialog for URL
    TRect dlgRect(0, 0, 60, 8);
    dlgRect.move((TProgram::deskTop->size.x - 60) / 2, (TProgram::deskTop->size.y - 8) / 2);

    TDialog* dlg = new TDialog(dlgRect, "Navigate to URL");

    TRect inputRect(3, 2, 57, 3);
    TInputLine* input = new TInputLine(inputRect, 1024);
    dlg->insert(input);
    dlg->insert(new TLabel(TRect(2, 1, 57, 2), "Enter URL:", input));

    TRect okRect(15, 5, 25, 7);
    TRect cancelRect(35, 5, 45, 7);
    dlg->insert(new TButton(okRect, "~O~K", cmOK, bfDefault));
    dlg->insert(new TButton(cancelRect, "Cancel", cmCancel, bfNormal));

    // Pre-fill with current URL if any
    if (!currentUrl.empty()) {
        ww::setInput(input, currentUrl);
    }

    ushort result = TProgram::deskTop->execView(dlg);
    if (result == cmOK) {
        char urlBuf[1024];
        input->getData(urlBuf);
        std::string url(urlBuf);
        // Trim trailing whitespace/nulls
        while (!url.empty() && (url.back() == ' ' || url.back() == '\0'))
            url.pop_back();
        if (!url.empty()) {
            // Add https:// if no scheme
            if (url.find("://") == std::string::npos) {
                url = "https://" + url;
            }
            fetchUrl(url);
        }
    }
    destroy(dlg);
}

void TBrowserWindow::fetchUrl(const std::string& url) {
    pushHistory(url);
    load(url);
}

// Asks the Python API server for the page; pollFetch() takes the answer.
void TBrowserWindow::load(const std::string& url) {
    cancelFetch();
    currentUrl = url;
    fetchState = Fetching;
    pageTitle.clear();
    errorMessage.clear();
    contentView->clear();

    const int width = contentView->size.x > 0 ? std::max(20, (int) contentView->size.x) : 80;
    const std::string body = "{\"url\":\"" + json_escape(url) + "\",\"reader\":\"trafilatura\",\"format\":\"tui_bundle\","
                             "\"images\":\"" + imageMode + "\",\"width\":" + std::to_string(width) + "}";
    if (fetch.start("curl -s -X POST http://127.0.0.1:8089/browser/fetch_ext -H 'Content-Type: application/json' -d " +
                    shell_quote(body) + " 2>/dev/null")) {
        startPollTimer();
    } else {
        fetchState = Error;
        errorMessage = "Failed to start fetch";
    }
    drawView();
}

void TBrowserWindow::pollFetch() {
    if (fetch.finished()) finishFetch();
}

void TBrowserWindow::finishFetch() {
    stopPollTimer();
    const std::string& answer = fetch.output;
    auto fail = [this](const std::string& why) {
        fetchState = Error;
        errorMessage = why;
        contentView->clear();
        drawView();
    };
    if (fetch.status != 0 || answer.empty()) return fail("Fetch failed (API server running?)");

    const std::string tuiText = json_string_field(answer, "tui_text");
    const std::string plain = json_string_field(answer, "markdown");
    const std::string markdown = tuiText.empty() ? plain : tuiText;
    latestMarkdown = plain.empty() ? markdown : plain;
    latestImageUrls.clear();
    std::set<std::string> seen;
    for (size_t at = 0; at != std::string::npos;) {
        const std::string image = json_string_field(answer, "source_url", at, &at);
        if (!image.empty() && seen.insert(image).second) latestImageUrls.push_back(image);
    }
    pageTitle = json_string_field(answer, "title");

    if (markdown.empty() && pageTitle.empty()) {
        const std::string detail = json_string_field(answer, "detail");
        return fail(detail.empty() ? "Empty response from API" : detail);
    }

    // Split markdown into lines
    std::vector<std::string> lines;
    std::istringstream stream(markdown);
    std::string line;
    while (std::getline(stream, line)) {
        // Strip \r
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }

    contentView->setContent(lines);
    fetchState = Ready;

    // Update window title
    if (!pageTitle.empty()) {
        std::string winTitle = "Browser - " + pageTitle;
        if (winTitle.size() > 60) winTitle = winTitle.substr(0, 57) + "...";
        delete[] title;
        title = newStr(winTitle.c_str());
        frame->drawView();
    }

    drawView();
}

void TBrowserWindow::cancelFetch() {
    stopPollTimer();
    fetch.stop();
}

void TBrowserWindow::startPollTimer() {
    if (pollTimerId == 0)
        pollTimerId = setTimer(100, 100);
}

void TBrowserWindow::stopPollTimer() {
    if (pollTimerId != 0) {
        killTimer(pollTimerId);
        pollTimerId = 0;
    }
}

void TBrowserWindow::pushHistory(const std::string& url) {
    // If we navigated back and are now going to a new URL, truncate forward history
    if (historyIndex >= 0 && historyIndex < static_cast<int>(urlHistory.size()) - 1) {
        urlHistory.resize(historyIndex + 1);
    }
    urlHistory.push_back(url);
    historyIndex = static_cast<int>(urlHistory.size()) - 1;
}

void TBrowserWindow::navigate(int step) {
    const int to = historyIndex + step;
    if (to < 0 || to >= static_cast<int>(urlHistory.size())) return;
    historyIndex = to;
    load(urlHistory[to]);
}

void TBrowserWindow::cycleImageMode() {
    if (imageMode == "none")
        imageMode = "key-inline";
    else if (imageMode == "key-inline")
        imageMode = "all-inline";
    else if (imageMode == "all-inline")
        imageMode = "gallery";
    else
        imageMode = "none";

    if (!currentUrl.empty()) load(currentUrl);
    drawView();
}

// Factory function
TWindow* createBrowserWindow(const TRect& bounds) {
    return new TBrowserWindow(bounds);
}

std::string TBrowserWindow::describeState() const {
    static const char* states[] = {"idle", "fetching", "showing", "failed"};
    std::string s = std::string("browser ") + states[fetchState];
    if (!currentUrl.empty()) s += " " + currentUrl;
    if (!pageTitle.empty()) s += " (\"" + ww::clipText(pageTitle, 40) + "\")";
    if (fetchState == Error && !errorMessage.empty()) s += ": " + ww::clipText(errorMessage, 60);
    return s;
}
bool TBrowserWindow::describeText(std::vector<std::string>& out) const {
    out = contentView ? ww::splitText(contentView->getPlainText()) : std::vector<std::string>();
    return true;
}
