#include "paint_wwp_codec.h"

#include "paint_canvas.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

std::string buildWwpJson(TPaintCanvasView* cv)
{
    int cols = cv->getCols(), rows = cv->getRows();
    std::ostringstream os;
    os << "{\n  \"version\": 1,\n";
    os << "  \"cols\": " << cols << ",\n";
    os << "  \"rows\": " << rows << ",\n";
    os << "  \"cells\": [\n";
    bool first = true;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            const auto& c = cv->cellAt(x, y);
            if (!c.uOn && !c.lOn && c.qMask == 0 && c.textChar == 0)
                continue;
            if (!first) os << ",\n";
            first = false;
            os << "    { \"x\": " << x << ", \"y\": " << y;
            if (c.uOn)  os << ", \"uOn\": true, \"uFg\": " << (int)c.uFg;
            if (c.lOn)  os << ", \"lOn\": true, \"lFg\": " << (int)c.lFg;
            if (c.qMask) os << ", \"qMask\": " << (int)c.qMask << ", \"qFg\": " << (int)c.qFg;
            if (c.textChar) os << (c.textChar < 128 ? ", \"textChar\": " : ", \"letter\": ") << c.textChar
                              << ", \"textFg\": " << (int)c.textFg
                              << ", \"textBg\": " << (int)c.textBg;
            os << " }";
        }
    }
    os << "\n  ]\n}\n";
    return os.str();
}

bool saveWwpFile(const std::string& path, const std::string& json)
{
    std::string tmp = path + ".tmp";
    std::ofstream out(tmp, std::ios::out | std::ios::trunc);
    if (!out) return false;
    out << json;
    out.close();
    if (!out.good()) {
        std::remove(tmp.c_str());
        return false;
    }
    std::remove(path.c_str());
    std::rename(tmp.c_str(), path.c_str());
    return true;
}

// Where the value of a key starts, the first one after pos.
static size_t valueOf(const std::string& s, size_t pos, const char* key)
{
    for (const char* colon : {"\":", "\" :"}) {
        const std::string name = std::string("\"") + key + colon;
        const size_t k = s.find(name, pos);
        if (k != std::string::npos) return k + name.size();
    }
    return std::string::npos;
}

int parseIntAfter(const std::string& s, size_t pos, const char* key)
{
    const size_t v = s.find_first_of("-0123456789", valueOf(s, pos, key));
    return v == std::string::npos ? -1 : std::atoi(s.c_str() + v);
}

bool parseBoolAfter(const std::string& s, size_t pos, const char* key)
{
    const size_t v = s.find_first_not_of(' ', valueOf(s, pos, key));
    return v != std::string::npos && s[v] == 't';
}

bool loadWwpFromString(const std::string& data, TPaintCanvasView* cv)
{
    if (!cv) return false;

    int fileCols = parseIntAfter(data, 0, "cols");
    int fileRows = parseIntAfter(data, 0, "rows");
    if (fileCols <= 0 || fileRows <= 0) return false;

    cv->clear();

    size_t cellsArr = data.find("\"cells\"");
    if (cellsArr == std::string::npos) return false;
    size_t pos = data.find('[', cellsArr);
    size_t arrEnd = data.find(']', pos);
    if (pos == std::string::npos || arrEnd == std::string::npos) return false;

    while (pos < arrEnd) {
        size_t objStart = data.find('{', pos);
        if (objStart == std::string::npos || objStart >= arrEnd) break;
        size_t objEnd = data.find('}', objStart);
        if (objEnd == std::string::npos) break;
        const std::string one = data.substr(objStart, objEnd - objStart);   // what a cell does not say, it does not have

        int cx = parseIntAfter(one, 0, "x");
        int cy = parseIntAfter(one, 0, "y");
        if (cx >= 0 && cy >= 0 && cx < cv->getCols() && cy < cv->getRows()) {
            PaintCell& cell = cv->cellAt(cx, cy);
            cell.uOn = parseBoolAfter(one, 0, "uOn");
            cell.lOn = parseBoolAfter(one, 0, "lOn");
            auto number = [&](const char* key, uint8_t& to) {
                const int v = parseIntAfter(one, 0, key);
                if (v >= 0) to = (uint8_t)v;
            };
            number("uFg", cell.uFg);
            number("lFg", cell.lFg);
            number("qMask", cell.qMask);
            number("qFg", cell.qFg);
            if (const int v = parseIntAfter(one, 0, "letter"); v > 0) cell.textChar = (uint32_t)v;
            else if (const int old = parseIntAfter(one, 0, "textChar"); old > 0) cell.textChar = letterOfByte((unsigned char)old);
            number("textFg", cell.textFg);
            number("textBg", cell.textBg);
        }
        pos = objEnd + 1;
    }

    return true;
}
