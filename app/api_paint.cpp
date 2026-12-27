// The api_paint_* functions: open a paint window and draw in it by id. command_registry.cpp declares them.

#include "desk_feature.h"
#include "wwdos_app.h"

#include "core/file_text.h"
#include "figlet_utils.h"
#include "paint/paint_window.h"
#include "paint/paint_wwp_codec.h"

#include <algorithm>

void api_spawn_paint(TWwdosApp& app, const TRect* bounds)
{
    const TRect desk = app.deskTop->getBounds();
    const int w = (desk.b.x - desk.a.x) * 9 / 10, h = (desk.b.y - desk.a.y) * 9 / 10;
    app.openOnDesk(createPaintWindow(bounds ? *bounds : ww::centred(desk, w, h)));
}

std::string api_spawn_paint_with_file(TWwdosApp& app, const std::string& path, const TRect* bounds)
{
    std::string data;
    if (!readFileText(path, data)) return "err cannot open " + path;
    if (parseIntAfter(data, 0, "cols") <= 0 || parseIntAfter(data, 0, "rows") <= 0) return "err " + path + " is not a .wwp picture (no cols and rows)";
    api_spawn_paint(app, bounds);
    auto* pw = ww::frontWindow<TPaintWindow>();   // the new one is in front
    if (!pw || !pw->getCanvas() || !loadWwpFromString(data, pw->getCanvas())) return "err " + path + " has no cells that can be read";
    pw->setFilePath(path);
    pw->getCanvas()->drawView();
    return "ok";
}

static const char* const kNoPaint = "err paint window not found";

std::string api_paint_bare(TWwdosApp& app, const std::string& id, bool on)
{
    auto* pw = dynamic_cast<TPaintWindow*>(app.findWindowById(id));
    if (!pw) return kNoPaint;
    pw->setBare(on);
    return "ok";
}

TPaintCanvasView* api_find_paint_canvas(TWwdosApp& app, const std::string& id)
{
    TWindow* w = app.findWindowById(id);
    if (auto* host = dynamic_cast<ww::CanvasHost*>(w)) return host->paintCanvas();   // a window that embeds a canvas
    auto* pw = dynamic_cast<TPaintWindow*>(w);
    return pw ? pw->getCanvas() : nullptr;
}

// Runs `draw` on the window's canvas; it answers "ok" unless it returns something else.
template <class F> static std::string onCanvas(TWwdosApp& app, const std::string& id, F draw)
{
    auto* canvas = api_find_paint_canvas(app, id);
    return canvas ? draw(*canvas) : std::string(kNoPaint);
}

// Moves a point onto the canvas; false when the canvas has no cells.
static bool clampXY(const TPaintCanvasView& c, int& x, int& y)
{
    x = std::min(std::max(x, 0), c.getCols() - 1);
    y = std::min(std::max(y, 0), c.getRows() - 1);
    return c.getCols() > 0 && c.getRows() > 0;
}
static const char* const kNoCells = "err canvas has zero size";

std::string api_paint_cell(TWwdosApp& app, const std::string& id, int x, int y, uint8_t fg, uint8_t bg)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (!clampXY(c, x, y)) return kNoCells;
        c.putCell(x, y, fg, bg);
        return "ok";
    });
}

std::string api_paint_text(TWwdosApp& app, const std::string& id, int x, int y, const std::string& text, uint8_t fg, uint8_t bg)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (!clampXY(c, x, y)) return kNoCells;
        c.putText(x, y, text, fg, bg);
        return "ok";
    });
}

std::string api_paint_grid(TWwdosApp& app, const std::string& id, int x, int y, int w, int h,
                           const std::string& chars, const std::string& attrs)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (w <= 0 || h <= 0) return "err w and h must be positive";
        const size_t cells = static_cast<size_t>(w) * h;
        if (chars.size() < cells || attrs.size() < cells) return "err chars and attrs need w*h bytes each";
        return "ok " + std::to_string(c.putGrid(x, y, w, h, chars, attrs));
    });
}

std::string api_paint_line(TWwdosApp& app, const std::string& id, int x0, int y0, int x1, int y1, bool erase)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (!clampXY(c, x0, y0) || !clampXY(c, x1, y1)) return kNoCells;
        c.putLine(x0, y0, x1, y1, erase);
        return "ok";
    });
}

std::string api_paint_rect(TWwdosApp& app, const std::string& id, int x0, int y0, int x1, int y1, bool erase)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (!clampXY(c, x0, y0) || !clampXY(c, x1, y1)) return kNoCells;
        c.putRect(x0, y0, x1, y1, erase);
        return "ok";
    });
}

std::string api_paint_clear(TWwdosApp& app, const std::string& id)
{
    return onCanvas(app, id, [](TPaintCanvasView& c) -> std::string {
        c.clear();
        c.drawView();
        return "ok";
    });
}

std::string api_paint_export(TWwdosApp& app, const std::string& id)
{
    return onCanvas(app, id, [](TPaintCanvasView& c) { return c.exportText(); });
}

std::string api_paint_save(TWwdosApp& app, const std::string& id, const std::string& path)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (path.empty()) return "err path required";
        return saveWwpFile(path, buildWwpJson(&c)) ? "ok saved " + path : "err cannot write file";
    });
}

std::string api_paint_load(TWwdosApp& app, const std::string& id, const std::string& path)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        std::string data;
        if (path.empty()) return "err path required";
        if (!readFileText(path, data)) return "err cannot open " + path;
        if (parseIntAfter(data, 0, "cols") <= 0 || parseIntAfter(data, 0, "rows") <= 0) return "err invalid wwp (missing cols/rows)";
        if (!loadWwpFromString(data, &c)) return "err invalid wwp (missing cells)";
        c.drawView();
        return "ok loaded " + path;
    });
}

std::string api_paint_stamp_figlet(TWwdosApp& app, const std::string& id, const std::string& text,
                                   const std::string& font, int x, int y, uint8_t fg, uint8_t bg)
{
    return onCanvas(app, id, [&](TPaintCanvasView& c) -> std::string {
        if (text.empty()) return "err text required";
        const auto lines = figlet::renderLines(text, font.empty() ? "standard" : font, c.getCols());
        if (lines.empty()) return "err figlet render failed";
        int stamped = 0;
        for (int row = 0; row < (int) lines.size(); row++) {
            const int cy = y + row;
            if (cy < 0 || cy >= c.getRows()) continue;
            for (int col = 0; col < (int) lines[row].size(); col++) {
                const char ch = lines[row][col];
                const int cx = x + col;
                if (ch == ' ' || ch == '\0' || cx < 0 || cx >= c.getCols()) continue;
                PaintCell& cell = c.cellAt(cx, cy);
                cell.textChar = ch;
                cell.textFg = fg;
                cell.textBg = bg;
                stamped++;
            }
        }
        c.drawView();
        return "ok stamped " + std::to_string(stamped) + " chars (" + std::to_string(lines.size()) + " lines)";
    });
}
