// The screen as text: a plain or coloured picture of it, and a film of it.
//
// Reads Turbo Vision's own screen buffer, so what is saved is what is shown, sprites and mosh
// included. A film is an asciinema v2 file: open_cast plays it back in a window, and
// tools/cast_to_video.py turns it into an mp4.
#ifndef WW_SCREEN_TEXT_H
#define WW_SCREEN_TEXT_H

#define Uses_TScreen
#define Uses_TScreenCell
#define Uses_TColorAttr
#include <tvision/tv.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ww {

std::string cellText(const TScreenCell& cell);                  // UTF-8, a space for an empty cell
std::string cellsAnsi(const TScreenCell* cells, int count);     // with colours as escape codes
uint8_t ega(TColor c, bool ink);                                // the nearest of the sixteen, 0-15; the default ink is 7, paper 0
std::string screenText();                                       // rows ended by newlines
std::string screenAnsi();

// A film of the whole screen: each frame writes the rows that changed.
class ScreenCast {
public:
    ~ScreenCast() { close(); }
    std::string open(const std::string& path, const std::string& title);   // "" or an error
    void frame(double seconds);
    void note(double seconds, char kind, const std::string& what);   // a line that playback passes over; 'm' names a moment
    bool sameSize() const { return TScreen::screenWidth == width && TScreen::screenHeight == height; }
    void close();
    bool on() const { return file != nullptr; }
    long long bytes() const { return file ? (long long)std::ftell(file) : 0; }
    long frames {0};
    std::string path;

private:
    FILE* file {nullptr};
    int width {0}, height {0};
    std::vector<TScreenCell> last;
};

// The desk filming itself: the desk_record command, fed by the app's idle loop.
std::string deskRecord(const std::string& action, const std::string& file, int fps);
extern void (*beforeDeskRecord)();   // called before the first frame: a view may put away what is not for a film
void deskRecordTick();
void deskRecordMark(const std::string& what);   // does nothing unless the desk is being filmed

}  // namespace ww

#endif
