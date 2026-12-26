#ifndef APP_CORE_JSON_UTILS_H
#define APP_CORE_JSON_UTILS_H

#include <cstdint>
#include <cstdio>
#include <string>

inline std::string json_escape(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20 || c == 0x7f) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
                break;
        }
    }
    return out;
}

inline std::string json_quote(const std::string& s) { return "\"" + json_escape(s) + "\""; }

// ---- reading: enough JSON to take named strings out of an answer whose shape is known.

inline void utf8_append(std::string& out, uint32_t cp)
{
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// Four hex digits at pos; false (and value 0) when they are not all there.
inline bool json_hex4(const std::string& s, size_t pos, uint32_t& value)
{
    value = 0;
    if (pos + 4 > s.size()) return false;
    for (size_t i = pos; i < pos + 4; ++i) {
        const char h = s[i];
        uint32_t d;
        if (h >= '0' && h <= '9') d = h - '0';
        else if (h >= 'a' && h <= 'f') d = h - 'a' + 10;
        else if (h >= 'A' && h <= 'F') d = h - 'A' + 10;
        else { value = 0; return false; }
        value = value << 4 | d;
    }
    return true;
}

// The string whose opening quote is at `quote`, unescaped. `end` gets the position after the closing quote
// (the text's end when the string is cut off).
inline std::string json_read_string(const std::string& json, size_t quote, size_t* end = nullptr)
{
    std::string out;
    size_t i = quote + 1;
    for (; i < json.size() && json[i] != '"'; ++i) {
        if (json[i] != '\\' || i + 1 >= json.size()) { out += json[i]; continue; }
        const char c = json[++i];
        switch (c) {
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                uint32_t cp, low;
                if (!json_hex4(json, i + 1, cp)) { out += c; break; }
                i += 4;
                // A character outside the basic plane is written as two escapes, high half then low half.
                if (cp >= 0xD800 && cp <= 0xDBFF && json.compare(i + 1, 2, "\\u") == 0 &&
                    json_hex4(json, i + 3, low) && low >= 0xDC00 && low <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    i += 6;
                }
                utf8_append(out, cp);
                break;
            }
            default: out += c; break;   // \" \\ \/
        }
    }
    if (end) *end = i < json.size() ? i + 1 : json.size();
    return out;
}

// Where the value of the first "key": after `from` starts, or npos. A key inside a string value is not
// taken for one: its quotes are escaped there.
inline size_t json_find_value(const std::string& json, const std::string& key, size_t from = 0)
{
    const std::string quoted = "\"" + key + "\"";
    for (size_t at = json.find(quoted, from); at != std::string::npos; at = json.find(quoted, at + 1)) {
        const size_t colon = json.find_first_not_of(" \t\r\n", at + quoted.size());
        if (colon != std::string::npos && json[colon] == ':')
            return json.find_first_not_of(" \t\r\n", colon + 1);
    }
    return std::string::npos;
}

// The first "key": whose value is a string, from `from` on ("" when there is none). `end` gets the position
// after it, npos when there is none, so a caller can go on to the next.
inline std::string json_string_field(const std::string& json, const std::string& key, size_t from = 0,
                                     size_t* end = nullptr)
{
    for (size_t at = json_find_value(json, key, from); at != std::string::npos; at = json_find_value(json, key, at))
        if (json[at] == '"') return json_read_string(json, at, end);
    if (end) *end = std::string::npos;
    return "";
}

#endif
