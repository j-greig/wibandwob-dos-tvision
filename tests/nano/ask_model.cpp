// The small model by itself: a sentence a line in, its program out, or "bad: why" for a program ("=" before it) the language does not take.
#include "../../app/nano/model.h"

#include <cstdio>
#include <iostream>

int main() {
    const auto& m = nano::builtIn();
    if (!m.ready()) { std::puts("no model"); return 1; }
    for (std::string line; std::getline(std::cin, line);) {
        if (line[0] == '=') { const auto w = nano::wrong(m.table(), nano::split(line.substr(1))); std::puts(w.empty() ? "good" : ("bad: " + w).c_str()); continue; }
        double sure = 0;
        std::string out;
        for (const auto& w : m.program(line, &sure)) out += (out.empty() ? "" : " ") + w;
        std::printf("%.3f\t%s\n", sure, out.c_str());
    }
}
