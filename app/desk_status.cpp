// The desk's own OSC 7501 reports (and its OSC 7577 resume report). See desk_status.h.
#include "desk_status.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sstream>
#ifndef __EMSCRIPTEN__
#include <climits>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace deskstatus {

namespace {

std::function<void(Live&)> g_probe;
std::function<void(const char*, const std::string&)> g_publish;
std::map<std::string, pstatus::Record> g_reported;   // from desk_status / report()
std::map<std::string, pstatus::Record> g_written;    // what the terminal holds now
std::chrono::steady_clock::time_point g_lastWrite{};
int g_mode = -1;   // -1 unknown, 0 off, 1 on
bool g_resumeSent = false;

bool enabled() {
#ifdef __EMSCRIPTEN__
    return false;
#else
    if (g_mode < 0) {
        const char* e = std::getenv("WWDOS_STATUS_OSC");
        if (e && *e == '0') g_mode = 0;
        else if (e && *e == '1') g_mode = 1;
        else g_mode = isatty(STDOUT_FILENO) ? 1 : 0;
    }
    return g_mode == 1;
#endif
}

void emit(const std::string& bytes) {
#ifndef __EMSCRIPTEN__
    size_t off = 0;
    while (off < bytes.size()) {
        ssize_t n = ::write(STDOUT_FILENO, bytes.data() + off, bytes.size() - off);
        if (n <= 0) return;
        off += (size_t) n;
    }
#else
    (void) bytes;
#endif
}

#ifndef __EMSCRIPTEN__
// ---- SHA-256 for the OSC 7577 mac (a plain hash of body ":" token, as the spec asks).
struct Sha256 {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    static uint32_t ror(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void block(const unsigned char* p) {
        static const uint32_t k[64] = {
            0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,
            0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,
            0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,
            0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
            0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,
            0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
            0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = (p[4*i] << 24) | (p[4*i+1] << 16) | (p[4*i+2] << 8) | p[4*i+3];
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = ror(w[i-15], 7) ^ ror(w[i-15], 18) ^ (w[i-15] >> 3);
            uint32_t s1 = ror(w[i-2], 17) ^ ror(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = hh + (ror(e,6)^ror(e,11)^ror(e,25)) + ((e&f)^(~e&g)) + k[i] + w[i];
            uint32_t t2 = (ror(a,2)^ror(a,13)^ror(a,22)) + ((a&b)^(a&c)^(b&c));
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }
    std::string hex(const std::string& msg) {
        std::string m = msg;
        uint64_t bits = (uint64_t) msg.size() * 8;
        m += (char) 0x80;
        while (m.size() % 64 != 56) m += (char) 0;
        for (int i = 7; i >= 0; --i) m += (char) ((bits >> (8 * i)) & 0xff);
        for (size_t i = 0; i < m.size(); i += 64) block((const unsigned char*) m.data() + i);
        char out[65];
        for (int i = 0; i < 8; ++i) snprintf(out + 8 * i, 9, "%08x", h[i]);
        return std::string(out, 64);
    }
};

std::string selfPath() {
    char buf[PATH_MAX] = {0};
#ifdef __APPLE__
    uint32_t n = sizeof buf;
    char raw[PATH_MAX];
    if (_NSGetExecutablePath(raw, &n) != 0 || !realpath(raw, buf)) return "";
#else
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n <= 0) return "";
    buf[n] = 0;
#endif
    return buf;
}

// OSC 7577: tells a terminal that supports it (Rex) how to start the desk again after a restart.
// Only with a token from the terminal; the person's resume rule decides whether it is used.
void sendResume(bool clear) {
    const char* tok = std::getenv("OSC7577_TOKEN");
    if (!tok || !*tok) return;
    const char* off = std::getenv("WWDOS_RESUME");
    if (off && *off == '0') return;
    std::string exe = selfPath();
    char cwd[PATH_MAX];
    if (exe.empty() || !getcwd(cwd, sizeof cwd)) return;
    std::string body = "pid=" + std::to_string((long) getpid()) + ":time=" + std::to_string((long long) time(nullptr));
    if (clear) body += ":clear=1";
    else body += ":argv=" + pstatus::base64Encode(exe) + ":cwd=" + pstatus::base64Encode(cwd);
    std::string mac = Sha256().hex(body + ":" + tok);
    emit("\x1b]7577;" + body + ":mac=" + mac + "\x1b\\");
}
#endif

pstatus::Record rootFor(const Live& live, const std::map<std::string, pstatus::Record>& kids) {
    pstatus::Record root;
    root.app = "wibwob";
    root.title = "WibWob-DOS";
    auto rootReported = g_reported.find("");
    // blocked beats working beats a done/error the person has not seen beats idle.
    const pstatus::Record* blocked = nullptr; const pstatus::Record* working = nullptr; const pstatus::Record* told = nullptr;
    int nWorking = 0;
    for (auto& kv : kids) {
        const pstatus::Record& r = kv.second;
        if (r.state == "blocked" && (!blocked || r.seq > blocked->seq)) blocked = &r;
        if (r.state == "working") { ++nWorking; if (!working) working = &r; }
        if ((r.state == "done" || r.state == "error") && (!told || r.seq > told->seq)) told = &r;
    }
    auto line = [](const pstatus::Record& r) { return pstatus::sentence(r, r.app.empty() ? "wibwob" : r.app); };
    if (blocked) {
        root.state = "blocked";
        root.kind = blocked->kind;
        root.msg = line(*blocked);
    } else if (working) {
        root.state = "working";
        root.msg = nWorking > 1 ? std::to_string(nWorking) + " jobs; " + line(*working) : line(*working);
    } else if (rootReported != g_reported.end()) {
        root = rootReported->second;
        if (root.app.empty()) root.app = "wibwob";
    } else if (told) {
        root.state = told->state;
        root.msg = line(*told);
    } else {
        root.state = "idle";
        root.msg = live.asleep ? "The residents are asleep" : "The residents are awake";
    }
    return root;
}

void writeChanges(const std::map<std::string, pstatus::Record>& want) {
    std::string out;
    for (auto& kv : g_written)
        if (!want.count(kv.first)) {
            pstatus::Record c; c.state = "clear"; c.id = kv.first;
            if (!kv.first.empty()) out += pstatus::encode(c);
        }
    for (auto& kv : want) {
        auto it = g_written.find(kv.first);
        if (it == g_written.end() || it->second != kv.second) out += pstatus::encode(kv.second);
    }
    if (out.empty()) return;
    if (enabled()) emit(out);
    std::string j = "{\"records\":[";
    bool first = true;
    for (auto& kv : want) {
        if (!first) j += ",";
        first = false;
        j += pstatus::toJson(kv.second, kv.second.app.empty() ? "wibwob" : kv.second.app);
    }
    j += "]}";
    g_written = want;
    publish("desk_status", j);
}

uint64_t g_seq = 0;

}  // namespace

void setProbe(std::function<void(Live&)> probe) { g_probe = std::move(probe); }
void setPublish(std::function<void(const char*, const std::string&)> pub) { g_publish = std::move(pub); }
void publish(const char* type, const std::string& json) { if (g_publish) g_publish(type, json); }

void report(const pstatus::Record& r) {
    if (r.state == "clear") {
        for (auto it = g_reported.begin(); it != g_reported.end();)
            if (r.id.empty() || it->first == r.id || it->first.rfind(r.id + "/", 0) == 0) it = g_reported.erase(it);
            else ++it;
        return;
    }
    pstatus::Record c = r;
    c.seq = ++g_seq;
    g_reported[r.id] = c;
}

void personSeen() {
    for (auto it = g_reported.begin(); it != g_reported.end();)
        if (it->second.state == "done" || it->second.state == "error") it = g_reported.erase(it);
        else ++it;
}

void tick() {
#ifndef __EMSCRIPTEN__
    if (!g_resumeSent) { g_resumeSent = true; if (enabled()) sendResume(false); }
#endif
    auto now = std::chrono::steady_clock::now();
    if (now - g_lastWrite < std::chrono::milliseconds(200)) return;
    Live live;
    if (g_probe) g_probe(live);
    std::map<std::string, pstatus::Record> kids;
    for (auto& kv : g_reported) if (!kv.first.empty()) kids[kv.first] = kv.second;
    for (auto& j : live.jobs) {
        if (j.id.empty()) continue;
        pstatus::Record r = j;
        auto old = g_written.find(r.id);
        // keep the order things started in: a job keeps its seq while it runs
        r.seq = (old != g_written.end() && old->second.state == r.state) ? old->second.seq : ++g_seq;
        kids[r.id] = r;
    }
    std::map<std::string, pstatus::Record> want = kids;
    want[""] = rootFor(live, kids);
    // seq is bookkeeping, not part of the record: compare without it
    for (auto& kv : want) { auto it = g_written.find(kv.first); if (it != g_written.end() && it->second == kv.second) kv.second.seq = it->second.seq; }
    g_lastWrite = now;
    writeChanges(want);
}

void shutdown(const std::string& how) {
    if (!g_written.empty() && enabled()) {
        pstatus::Record c; c.state = "clear";
        emit(pstatus::encode(c));
    }
    g_written.clear();
#ifndef __EMSCRIPTEN__
    // A clean Exit should not be resumed; SIGTERM/SIGHUP (a reboot, Rex stopping) leaves the record.
    if (enabled() && how == "Exit") sendResume(true);
#else
    (void) how;
#endif
}

const std::map<std::string, pstatus::Record>& written() { return g_written; }

std::string command(const std::map<std::string, std::string>& kv) {
    auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    std::string state = get("state");
    if (!state.empty()) {
        pstatus::Record r;
        r.state = state;
        r.id = get("id");
        if (state != "idle" && state != "working" && state != "done" && state != "blocked" && state != "error" && state != "clear")
            return "err state is idle, working, done, blocked, error or clear";
        if (r.id.empty() && state != "clear" && state != "done" && state != "error" && state != "idle")
            return "err working and blocked need id= (the root record sums up the children)";
        r.kind = get("kind");
        r.app = get("app");
        r.title = get("title");
        r.msg = get("msg");
        std::string p = get("progress");
        if (!p.empty()) r.progress = std::max(0, std::min(100, std::atoi(p.c_str())));
        // Run the record through the protocol's own rules (id grammar, app set, control chars).
        std::string seq = pstatus::encode(r);
        pstatus::Report rep;
        if (!pstatus::parseBody(seq.substr(7, seq.size() - 9), rep)) return "err the record breaks the protocol's rules";
        report(rep.rec);
        g_lastWrite = {};
        tick();
    }
    std::ostringstream os;
    os << "{\"osc\":" << (enabled() ? "true" : "false") << ",\"records\":[";
    bool first = true;
    for (auto& w : g_written) {
        if (!first) os << ",";
        first = false;
        os << pstatus::toJson(w.second, w.second.app.empty() ? "wibwob" : w.second.app);
    }
    os << "]}";
    return os.str();
}

}  // namespace deskstatus
