// Where demo_corpus and demo_golem find their drawings.
// The drawings are Wib&Wob's own and are not in this public repository. They are in the private
// repository `wibwob`: $WIBWOB_REPO if set, else a checkout named `wibwob` beside this one.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

inline std::string wibwobArt(const std::string& file) {   // file: "<work>/<name>.txt"
    const char* r = std::getenv("WIBWOB_REPO");
    const std::string repo = r && *r ? std::string(r) : std::string(DEMOS_DIR) + "/../../../wibwob";
    return repo + "/record/works/" + file;
}

// Call before the screen opens. Prints each drawing that is missing; false when any is.
inline bool wibwobArtReady(const char* demo, const std::vector<std::string>& files) {
    bool ok = true;
    for (const auto& f : files) {
        const std::string p = wibwobArt(f);
        if (std::ifstream(p)) continue;
        if (ok) std::fprintf(stderr, "%s: these drawings are missing:\n", demo);
        std::fprintf(stderr, "  %s\n", p.c_str());
        ok = false;
    }
    if (!ok) std::fprintf(stderr,
        "They are in the private repository wibwob. Put its checkout beside this one, or set WIBWOB_REPO to its path.\n");
    return ok;
}
