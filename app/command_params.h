// The parameters of a command ("id=w1 x=3 on=true"), read one way by the command registry, the socket's own
// verbs and the window types.
#pragma once

#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#define Uses_TRect
#include <tvision/tv.h>

struct Params {
    const std::map<std::string, std::string>& kv;

    explicit Params(const std::map<std::string, std::string>& kv) : kv(kv) {}

    bool has(const char* key) const { return kv.count(key) != 0; }
    std::string str(const char* key, const char* otherwise = "") const {
        auto it = kv.find(key);
        return it == kv.end() ? std::string(otherwise) : it->second;
    }
    // Anything that is not a number reads as 0, as atoi has it.
    int num(const char* key, int otherwise = 0) const {
        auto it = kv.find(key);
        return it == kv.end() ? otherwise : std::atoi(it->second.c_str());
    }
    bool on(const char* key, bool otherwise = false) const {   // "1" or "true"
        auto it = kv.find(key);
        return it == kv.end() ? otherwise : it->second == "1" || it->second == "true";
    }
    // How wide and how tall, by either name: w or width, h or height.
    bool sized() const { return has("w") || has("width") || has("h") || has("height"); }
    int wide(int otherwise = 0) const { return num("w", num("width", otherwise)); }
    int high(int otherwise = 0) const { return num("h", num("height", otherwise)); }
    // x, y, w and h as a rectangle in box, or nullptr unless all four are given.
    const TRect* bounds(TRect& box) const {
        if (!has("x") || !has("y") || !has("w") || !has("h")) return nullptr;
        int x = num("x"), y = num("y");
        box = TRect(x, y, x + num("w"), y + num("h"));
        return &box;
    }

    // What a command needs, in the words of its own refusal: "id/x/y" and "id or on" want every name in them,
    // "id, path" is two refusals in turn, "text!" refuses an empty value as well as none.
    // Returns "" or "err missing <words>".
    std::string missing(const char* needs) const {
        std::string words, word;
        bool lacks = false;
        for (const char* p = needs;; ++p) {
            if (*p && !std::strchr("/ ,!", *p)) { word += *p; words += *p; continue; }
            if (!word.empty() && word != "or" && word != "param") {
                auto it = kv.find(word);
                if (it == kv.end() || (*p == '!' && it->second.empty())) lacks = true;
            }
            word.clear();
            if (!*p || *p == ',') {
                if (lacks) return "err missing " + words;
                words.clear();
                if (!*p) return "";
                ++p;   // the space after the comma
            } else if (*p != '!') {
                words += *p;
            }
        }
    }
};
