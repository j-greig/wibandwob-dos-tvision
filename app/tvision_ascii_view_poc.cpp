// The image viewer by itself, as two programs (ASCII_IMAGE_VIEWER.md):
//   tv_ascii_view <image.(png|jpg)>              ascii_image_view.cpp filling the screen
//   ascii_dump <image.(png|jpg)> [cols rows]     the picture on stdout; built without TVISION_AVAILABLE
#ifdef TVISION_AVAILABLE
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TMenuBar
#define Uses_TStatusLine
#define Uses_MsgBox
#include "ascii_image_view.h"
#else
#include "image_to_text.h"
#endif

#include <algorithm>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <sys/ioctl.h>
#include <unistd.h>

#ifdef TVISION_AVAILABLE
class TAsciiApp : public TApplication {
public:
    TAsciiApp(const std::string& path) : TProgInit(&initStatusLine, &initMenuBar, &TAsciiApp::initDeskTop) {
        TView* view = createAsciiImageView(deskTop->getExtent(), path);
        insert(view);
        view->select();
        messageBox("Keys: +/- zoom  |  d toggle dither  |  g cycle glyph set", mfInformation | mfOKButton);
    }
    static TMenuBar* initMenuBar(TRect) { return nullptr; }
    static TStatusLine* initStatusLine(TRect) { return nullptr; }
};

static void run(const std::string& path, int, char**) { TAsciiApp(path).run(); }
#else
// The size asked for, or the terminal's, or 80x24.
static void run(const std::string& path, int argc, char** argv) {
    int cols = 80, rows = 24;
    if (argc >= 4) {
        cols = std::max(8, std::atoi(argv[2]));
        rows = std::max(4, std::atoi(argv[3]));
    } else {
        if (const char* c = getenv("COLUMNS")) cols = std::max(8, atoi(c));
        if (const char* r = getenv("LINES")) rows = std::max(4, atoi(r));
        struct winsize ws;
        if (isatty(STDOUT_FILENO) && ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != -1) {
            if (ws.ws_col > 0) cols = ws.ws_col;
            if (ws.ws_row > 0) rows = ws.ws_row;
        }
    }
    const std::vector<TextImage::Cell> cells = TextImage(path).cells(cols, rows);
    for (size_t i = 0; i < cells.size(); ++i) {
        const int c = cells[i].colour;
        std::printf("\x1b[%dm%s%s", c < 8 ? 30 + c : 82 + c, cells[i].glyph.c_str(), (i + 1) % cols ? "" : "\x1b[0m\n");
    }
    std::printf("\x1b[0m");
}
#endif

int main(int argc, char** argv) {
    setlocale(LC_ALL, "");
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <image.(png|jpg)> [cols rows]\n";
        return 1;
    }
    try {
        run(argv[1], argc, argv);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
