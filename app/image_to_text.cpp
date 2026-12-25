#include "image_to_text.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_THREAD_LOCALS
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
extern "C" {
#include "stb_image.h"
}

namespace {

const float kColours[16][3] = {
    {0, 0, 0}, {0.8f, 0, 0}, {0, 0.8f, 0}, {0.8f, 0.8f, 0}, {0, 0, 0.8f}, {0.8f, 0, 0.8f}, {0, 0.8f, 0.8f}, {0.75f, 0.75f, 0.75f},
    {0.4f, 0.4f, 0.4f}, {1, 0.3f, 0.3f}, {0.3f, 1, 0.3f}, {1, 1, 0.3f}, {0.3f, 0.3f, 1}, {1, 0.3f, 1}, {0.3f, 1, 1}, {1, 1, 1}};
const int kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

int nearestColour(const float (&rgb)[3]) {
    int nearest = 0;
    float best = 1e9f;
    for (int i = 0; i < 16; ++i) {
        const float r = rgb[0] - kColours[i][0], g = rgb[1] - kColours[i][1], b = rgb[2] - kColours[i][2];
        const float distance = r * r + g * g + b * b;
        if (distance < best) { best = distance; nearest = i; }
    }
    return nearest;
}

// Dark to light.
std::string glyphFor(float brightness, TextImage::Ramp ramp) {
    static const char* const blocks[] = {" ", "░", "▒", "▓", "█"};
    if (ramp == TextImage::Blocks) return blocks[std::lround(brightness * 4)];
    static const std::string unicode = " .'`^,:;Il!i~+_-?][}{1)(|\\/tfjrxnuvczXYUJCLQ0OZmwqpdbkhao*#MW&8%B@$", ascii = " .:-=+*#%@";
    const std::string& glyphs = ramp == TextImage::Unicode ? unicode : ascii;
    return std::string(1, glyphs[std::lround(brightness * (glyphs.size() - 1))]);
}

} // namespace

TextImage::TextImage(const std::string& path) {
    int channels;
    stbi_uc* data = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!data) {
        const char* reason = stbi_failure_reason();
        throw std::runtime_error("Failed to load image: " + path + (reason ? std::string(" (") + reason + ")" : ""));
    }
    pixels.assign(data, data + (size_t)width * height * 4);
    stbi_image_free(data);
}

std::vector<TextImage::Cell> TextImage::cells(int cols, int rows) const {
    std::vector<Cell> out((size_t)cols * rows);
    // The part of the picture that is seen, in pixels: as large as fits, with the cells' proportions.
    const float tall = rows * (cellHeight / std::max(1.f, cellWidth));
    const float scale = std::min((float)width / cols, (float)height / std::max(1.f, tall));
    const float seenW = cols * scale, seenH = tall * scale;
    const float left = (width - seenW) * 0.5f, top = (height - seenH) * 0.5f, w = seenW / cols, h = seenH / rows;

    // The pixels from a to b, at least one.
    auto range = [](float a, float b, int size, int& from, int& to) {
        from = std::max(0, std::min(size, (int)std::floor(a)));
        to = std::max(0, std::min(size, (int)std::ceil(b)));
        if (to <= from) to = std::min(from + 1, size);
    };
    for (int row = 0; row < rows; ++row)
        for (int col = 0; col < cols; ++col) {
            int x0, x1, y0, y1;
            range(left + col * w, left + (col + 1) * w, width, x0, x1);
            range(top + row * h, top + (row + 1) * h, height, y0, y1);
            double sum[3] = {};
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) {
                    const uint8_t* p = &pixels[((size_t)y * width + x) * 4];
                    for (int k = 0; k < 3; ++k) sum[k] += (p[k] / 255.f) * (p[3] / 255.f);     // on black
                }
            float rgb[3];
            for (int k = 0; k < 3; ++k) rgb[k] = (float)(sum[k] / std::max(1, (x1 - x0) * (y1 - y0)));
            float brightness = 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2];
            if (dither) brightness += ((kBayer[row & 3][col & 3] + 0.5f) / 16.f - 0.5f) * 0.12f;
            out[(size_t)row * cols + col] = {glyphFor(std::max(0.f, std::min(1.f, brightness)), ramp), nearestColour(rgb)};
        }
    return out;
}
