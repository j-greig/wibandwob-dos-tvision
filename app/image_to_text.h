// A PNG or JPEG as coloured characters: the brightness of a cell picks a glyph, its colour one of 16.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct TextImage {
    enum Ramp { Blocks, Unicode, Ascii };
    struct Cell { std::string glyph {" "}; int colour {0}; };      // ANSI: 1 is red, 4 is blue

    // Throws std::runtime_error when the file is not a picture.
    explicit TextImage(const std::string& path);
    // Row by row. The picture is cut to the shape of the cells, on its middle.
    std::vector<Cell> cells(int cols, int rows) const;

    Ramp ramp {Blocks};
    bool dither {true};
    float cellWidth {1}, cellHeight {2};        // the shape of a cell

private:
    int width, height;
    std::vector<uint8_t> pixels;                // RGBA
};
