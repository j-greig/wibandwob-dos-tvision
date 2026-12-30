/*---------------------------------------------------------*/
/*  text_wrap.cpp - Shared word-wrapping utility          */
/*---------------------------------------------------------*/

#define Uses_TText
#include <tvision/tv.h>

#include "text_wrap.h"

#include <algorithm>

std::vector<std::string> wrapText(const std::string& text, int width)
{
    std::vector<std::string> lines;
    if (width <= 0) {
        lines.emplace_back("");
        return lines;
    }

    // Split on newlines first, then wrap each segment
    size_t lineStart = 0;
    const size_t length = text.size();

    while (lineStart <= length) {
        size_t newlinePos = text.find('\n', lineStart);
        std::string segment;
        if (newlinePos == std::string::npos) {
            segment = text.substr(lineStart);
        } else {
            segment = text.substr(lineStart, newlinePos - lineStart);
        }

        // Strip trailing \r
        if (!segment.empty() && segment.back() == '\r')
            segment.pop_back();

        if (segment.empty()) {
            lines.emplace_back("");
        } else {
            // Measured in cells, not bytes: a box character is three bytes and one cell, and is never cut.
            size_t pos = 0;
            while (pos < segment.size()) {
                const std::string rest = segment.substr(pos);
                size_t slice = rest.size();
                if ((int)TText::width(rest) > width) {
                    slice = TText::scroll(rest, width, False);
                    if (!slice) slice = std::max<size_t>(1, TText::next(rest));      // wider than the line on its own
                    const size_t gap = rest.find_last_of(" \t", slice - 1);
                    if (gap != std::string::npos && gap > 0) {
                        lines.push_back(rest.substr(0, gap));
                        pos += gap;
                        while (pos < segment.size() && segment[pos] == ' ') ++pos;
                        continue;
                    }
                }
                lines.push_back(rest.substr(0, slice));
                pos += slice;
            }
        }

        if (newlinePos == std::string::npos)
            break;
        lineStart = newlinePos + 1;
    }

    if (lines.empty())
        lines.emplace_back("");

    return lines;
}
