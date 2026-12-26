// The page around the browser desktop (page_bridge.h).
#include "page_bridge.h"

#include "../core/base64_util.h"

#include <emscripten.h>
#include <sys/stat.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

// Text crosses as one malloc'd string: fields separated by \x1f. 0 when there is nothing.
EM_JS(char*, ww_page_next, (), {
    var q = Module.wwdosCommands;
    if (!q || !q.length) return 0;
    var c = q.shift(), out = c[0];
    for (var k in (c[1] || {})) out += '\x1f' + k + '\x1f' + String(c[1][k]);
    var n = lengthBytesUTF8(out) + 1, p = _malloc(n);
    stringToUTF8(out, p, n);
    return p;
});
EM_JS(char*, ww_page_files, (), {
    var f = Module.wwdosFiles, out = [];
    for (var k in (f || {})) out.push(k, String(f[k]));
    if (!out.length) return 0;
    var s = out.join('\x1f'), n = lengthBytesUTF8(s) + 1, p = _malloc(n);
    stringToUTF8(s, p, n);
    return p;
});
EM_JS(int, ww_page_empty, (), { return Module.wwdosOpts && Module.wwdosOpts.empty ? 1 : 0; });
EM_JS(void, ww_page_answer, (const char* name, const char* text), {
    if (Module.wwdosAnswer) Module.wwdosAnswer(UTF8ToString(name), UTF8ToString(text));
});
EM_JS(void, ww_page_heard, (const char* what), { if (Module.wwdosHeard) Module.wwdosHeard(UTF8ToString(what)); });

namespace page {

namespace {
std::vector<std::string> fields(char* p) {
    std::vector<std::string> out;
    if (!p) return out;
    std::string cur;
    for (const char* c = p; *c; ++c) { if (*c == '\x1f') { out.push_back(cur); cur.clear(); } else cur += *c; }
    out.push_back(cur);
    std::free(p);
    return out;
}
}  // namespace

bool startsEmpty() { return ww_page_empty() != 0; }

static void write(const std::string& path, std::string text) {
    if (text.rfind("base64:", 0) == 0) text = ww::base64Decode(text.substr(7));   // bytes, such as a picture
    for (size_t s = path.find('/', 1); s != std::string::npos; s = path.find('/', s + 1)) ::mkdir(path.substr(0, s).c_str(), 0755);
    std::ofstream(path, std::ios::binary) << text;
}

void takeFiles() {
    auto f = fields(ww_page_files());
    for (size_t i = 0; i + 1 < f.size(); i += 2) write(f[i], f[i + 1]);
}

void poll(const std::function<std::string(const std::string&, const std::map<std::string, std::string>&)>& run) {
    while (char* p = ww_page_next()) {
        auto f = fields(p);
        std::map<std::string, std::string> kv;
        for (size_t i = 1; i + 1 < f.size(); i += 2) kv[f[i]] = f[i + 1];
        std::string answer;
        if (f[0] == "@read") { std::ostringstream o; o << std::ifstream(kv["path"]).rdbuf(); answer = o.str(); }
        else if (f[0] == "@write") write(kv["path"], kv["text"]);
        else answer = run(f[0], kv);
        ww_page_answer(f[0].c_str(), answer.c_str());
    }
}

void heard(const std::string& what) { ww_page_heard(what.c_str()); }

}  // namespace page
