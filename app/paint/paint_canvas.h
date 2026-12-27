// The painting: a grid of cells, each a text character or blocks in halves or quarters, with a
// cursor, a pixel mode and two inks. The keys and the mouse draw on it, and so do the paint commands.
#ifndef TVISION_PAINT_CANVAS_H
#define TVISION_PAINT_CANVAS_H

#define Uses_TView
#define Uses_TRect
#define Uses_TDrawBuffer
#define Uses_TEvent
#define Uses_TColorAttr
#define Uses_TKeys
#include <tvision/tv.h>

#include <string>
#include <vector>

enum class PaintTool { Pencil, Eraser, Line, Rect, Text };
enum class PixelMode { Full, HalfY, HalfX, Quarter, Text };

struct PaintCell {
    bool uOn = false, lOn = false;          // the upper and lower halves, each with its colour
    uint8_t uFg = 0, lFg = 0;
    uint8_t qMask = 0, qFg = 0;             // quarters: 1 top left, 2 top right, 4 bottom left, 8 bottom right
    uint32_t textChar = 0;                  // a letter by its Unicode number; 0 is none, kRest the other half of a wide one
    static constexpr uint32_t kRest = 0x110000;
    uint8_t textFg = 7, textBg = 0;
};

uint32_t letterOfByte(unsigned char c);    // the DOS character set (CP437), which putGrid and old files use

class TPaintCanvasView : public TView {
public:
    explicit TPaintCanvasView(const TRect& bounds);

    void draw() override;
    void handleEvent(TEvent& ev) override;
    void changeBounds(const TRect& bounds) override;
    void sizeLimits(TPoint& min, TPoint& max) override;
    void setState(ushort aState, Boolean enable) override;

    void clear();
    void setPixelMode(PixelMode m) { mode = m; drawView(); }
    PixelMode getPixelMode() const { return mode; }
    void setFg(uint8_t c) { fg = c & 0x0F; }
    void setBg(uint8_t c) { bg = c & 0x0F; }
    uint8_t getFg() const { return fg; }
    uint8_t getBg() const { return bg; }
    int getX() const { return curX; }
    int getY() const { return curY; }
    int getXSub() const { return xSub; }
    int getYSub() const { return ySub; }

    // For commands, which draw anywhere: what falls outside is skipped.
    void putCell(int x, int y, uint8_t fgColor, uint8_t bgColor);
    void putText(int x, int y, const std::string& text, uint8_t fgColor, uint8_t bgColor);
    // Lettering, whose blanks let what is under them show; returns the cells written.
    int stamp(int x, int y, const std::vector<std::string>& lines, uint8_t fgColor, uint8_t bgColor);
    // A w x h rectangle of text cells in one call and one redraw. chars and attrs hold w*h bytes, row by row;
    // an attr byte is fg | bg << 4. Returns the number of cells written.
    int putGrid(int x, int y, int w, int h, const std::string& chars, const std::string& attrs);
    void putLine(int x0, int y0, int x1, int y1, bool erase = false);
    void putRect(int x0, int y0, int x1, int y1, bool erase = false);
    std::string exportText() const;
    std::string exportAnsi() const;
    int getCols() const { return cols; }
    int getRows() const { return rows; }
    PaintCell& cellAt(int x, int y) { return cells[y * stride + x]; }
    const PaintCell& cellAt(int x, int y) const { return cells[y * stride + x]; }

    PaintTool tool = PaintTool::Pencil;
    TView* statusView = nullptr;            // redrawn with the canvas

private:
    bool onCanvas(int x, int y) const { return x >= 0 && x < cols && y >= 0 && y < rows; }
    void moveCursor(int x, int y);
    uint8_t quarters() const;               // the ones the half and quarter modes draw at the cursor
    void put(int x, int y, bool on);
    int letter(int x, int y, uint32_t code, uint8_t fgColor, uint8_t bgColor);      // over what is there; returns how many cells it takes
    void toggle();
    bool typed(const KeyDownEvent& key);

    int cols, rows;
    int stride;                             // the cells of a row, seen or hidden by a smaller size
    std::vector<PaintCell> cells;
    int curX = 0, curY = 0;
    int xSub = 0, ySub = 0;                 // which half or quarter of the cell: 1 is right, lower
    PixelMode mode = PixelMode::Full;
    uint8_t fg = 15, bg = 0;
    bool dragging = false, eraseDrag = false;
    int fromX = 0, fromY = 0;               // where a line or rectangle started
};

#endif
