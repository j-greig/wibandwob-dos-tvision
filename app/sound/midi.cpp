#include "midi.h"

#include "synth.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <sstream>

#ifdef __APPLE__
#include <CoreMIDI/CoreMIDI.h>
#include <mach/mach_time.h>
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
// The browser's own MIDI (Web MIDI). The browser asks the person before it lets a page have it, so the desk only asks
// when somebody clicks for it or says `midi action=connect`; once allowed, later visits connect by themselves.
// Messages wait in a queue the desk empties each time round, each with how long ago it came.
EM_JS(int, ww_midi_start, (int ask), {
    if (typeof navigator === 'undefined' || !navigator.requestMIDIAccess) return 0;
    var M = Module.wwdosMidi || (Module.wwdosMidi = { state: 'waiting', q: [], sources: 0, outs: false });
    function listen() {
        M.sources = 0;
        M.access.inputs.forEach(function (p) {
            if (p.state !== 'connected') return;
            M.sources++;
            p.onmidimessage = function (e) {
                if (!e.data || !e.data.length || e.data[0] === 0xF0 || e.data[0] === 0xFE) return;
                if (M.q.length < 1024) M.q.push([e.timeStamp || performance.now(), Array.from(e.data), p.name || 'keyboard']);
            };
        });
    }
    function open() {
        if (M.access || M.state === 'asking') return;
        M.state = 'asking';
        navigator.requestMIDIAccess().then(function (a) {
            M.access = a; M.state = 'on'; listen(); a.onstatechange = listen;
        }, function () { M.state = 'refused'; });
    }
    if (ask) open();
    else if (navigator.permissions) navigator.permissions.query({ name: 'midi' }).then(
        function (p) { if (p.state === 'granted') open(); }, function () {});
    return 1;
});
EM_JS(char*, ww_midi_next, (), {
    var M = Module.wwdosMidi;
    if (!M || !M.q.length) return 0;
    var m = M.q.shift(), hex = m[1].map(function (b) { return b.toString(16); }).join(' ');
    var out = Math.max(0, performance.now() - m[0]).toFixed(3) + '|' + hex + '|' + m[2];
    var n = lengthBytesUTF8(out) + 1, p = _malloc(n);
    stringToUTF8(out, p, n);
    return p;
});
EM_JS(int, ww_midi_sources, (), { return Module.wwdosMidi ? Module.wwdosMidi.sources : 0; });
// 0 the browser has none, 1 not asked yet, 2 asking, 3 on, 4 refused
EM_JS(int, ww_midi_state, (), {
    var M = Module.wwdosMidi;
    return !M ? 0 : ({ waiting: 1, asking: 2, on: 3, refused: 4 })[M.state];
});
EM_JS(void, ww_midi_outs, (int on), { if (Module.wwdosMidi) Module.wwdosMidi.outs = !!on; });
EM_JS(void, ww_midi_send, (const uint8_t* b, int n, double aheadMs), {
    var M = Module.wwdosMidi;
    if (!M || !M.access || !M.outs) return;
    var d = Array.from(HEAPU8.subarray(b, b + n));
    M.access.outputs.forEach(function (p) { try { p.send(d, performance.now() + aheadMs); } catch (e) {} });
});
#endif

namespace sound {

double clockMs();   // sound_host.cpp
double leadMs();    // stream.cpp

namespace midi {

static std::mutex g_mu;
static std::deque<Msg> g_in, g_log;
static long g_inCount = 0, g_outCount = 0;
static std::atomic<int> g_kind{0};   // 0 off, 1 null, 2 coremidi
static std::atomic<int> g_sources{0};
static std::atomic<bool> g_clockOut{true};
static void (*g_wake)() = nullptr;

void setWake(void (*fn)()) { g_wake = fn; }
#ifdef __EMSCRIPTEN__
const char* device() {
    static const char* names[] = {"none", "web, not asked for yet", "web, waiting for the person to allow it", "web", "web, refused"};
    return names[ww_midi_state()];
}
int sourcesConnected() { return ww_midi_sources(); }
std::string connect(bool outs) {
    if (!ww_midi_start(1)) return "err this browser has no MIDI (Chrome, Edge and Firefox have it)";
    ww_midi_outs(outs);
    return "";
}
#else
const char* device() { return g_kind == 2 ? "coremidi" : g_kind == 1 ? "null" : "off"; }
int sourcesConnected() { return g_sources.load(); }
std::string connect(bool) { start(); return ""; }
#endif
bool clockOut() { return g_clockOut.load(); }
void setClockOut(bool on) { g_clockOut.store(on); }
long inCount() { std::lock_guard<std::mutex> lk(g_mu); return g_inCount; }
long outCount() { std::lock_guard<std::mutex> lk(g_mu); return g_outCount; }

int gmDrum(int v) {
    static const int map[16] = {36, 38, 43, 47, 50, 37, 56, 39, 70, 75, 49, 46, 42, 64, 63, 62};
    return (v >= 0 && v < 16) ? map[v] : 36;
}

std::string hex(const std::vector<uint8_t>& b) {
    std::string s;
    char t[4];
    for (size_t i = 0; i < b.size(); ++i) { std::snprintf(t, sizeof(t), "%02X", b[i]); s += (i ? " " : "") + std::string(t); }
    return s;
}

bool parseHex(const std::string& s, std::vector<uint8_t>& out) {
    out.clear();
    std::istringstream is(s);
    for (std::string w; is >> w;) {
        if (w.size() > 2) return false;
        char* end = nullptr;
        long v = std::strtol(w.c_str(), &end, 16);
        if (!end || *end || v < 0 || v > 255) return false;
        out.push_back((uint8_t)v);
    }
    return !out.empty() && out.size() <= 64;
}

std::string describe(const std::vector<uint8_t>& b) {
    if (b.empty()) return "";
    const uint8_t st = b[0];
    if (st == 0xF8) return "clock";
    if (st == 0xFA) return "start";
    if (st == 0xFB) return "continue";
    if (st == 0xFC) return "stop";
    const int ch = (st & 0x0F) + 1;
    const int kind = st & 0xF0;
    char t[64];
    if ((kind == 0x90 || kind == 0x80) && b.size() >= 3) {
        const bool on = kind == 0x90 && b[2] > 0;
        if (on) std::snprintf(t, sizeof(t), "note on %s v%d ch%d", noteName(b[1]).c_str(), b[2], ch);
        else std::snprintf(t, sizeof(t), "note off %s ch%d", noteName(b[1]).c_str(), ch);
        return t;
    }
    if (kind == 0xB0 && b.size() >= 3) { std::snprintf(t, sizeof(t), "cc %d=%d ch%d", b[1], b[2], ch); return t; }
    if (kind == 0xC0 && b.size() >= 2) { std::snprintf(t, sizeof(t), "program %d ch%d", b[1], ch); return t; }
    if (kind == 0xE0 && b.size() >= 3) { std::snprintf(t, sizeof(t), "pitch bend %d ch%d", (b[2] << 7 | b[1]) - 8192, ch); return t; }
    return hex(b);
}

static void logMsg(const Msg& m) {
    g_log.push_back(m);
    while (g_log.size() > 1024) g_log.pop_front();
}

void inject(const std::vector<uint8_t>& bytes, const std::string& from) { injectAt(bytes, from, clockMs()); }

void injectAt(const std::vector<uint8_t>& bytes, const std::string& from, double atMs) {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        Msg m;
        m.ms = atMs;
        m.out = false;
        m.bytes = bytes;
        m.from = from;
        g_in.push_back(m);
        while (g_in.size() > 1024) g_in.pop_front();
        logMsg(m);
        ++g_inCount;
    }
    if (g_wake) g_wake();
}

std::vector<Msg> takeIn() {
#ifdef __EMSCRIPTEN__
    while (char* p = ww_midi_next()) {
        const std::string t = p;
        std::free(p);
        const size_t a = t.find('|'), b = t.find('|', a + 1);
        std::vector<uint8_t> bytes;
        if (b != std::string::npos && parseHex(t.substr(a + 1, b - a - 1), bytes)) injectAt(bytes, t.substr(b + 1), clockMs() - std::atof(t.c_str()));
    }
#endif
    std::lock_guard<std::mutex> lk(g_mu);
    std::vector<Msg> out(g_in.begin(), g_in.end());
    g_in.clear();
    return out;
}

std::vector<Msg> recent(size_t n) {
    std::lock_guard<std::mutex> lk(g_mu);
    const size_t k = std::min(n, g_log.size());
    std::vector<Msg> out(g_log.end() - (long)k, g_log.end());
    std::stable_sort(out.begin(), out.end(), [](const Msg& a, const Msg& b) { return a.ms < b.ms; });
    return out;
}

#ifdef __APPLE__
static MIDIClientRef g_client = 0;
static MIDIPortRef g_inPort = 0;
static MIDIEndpointRef g_src = 0, g_dst = 0;
static double g_nsPerTick = 1.0;

// Splits a packet into messages (running status kept within the packet).
static void readPackets(const MIDIPacketList* list, const std::string& from) {
    const MIDIPacket* p = &list->packet[0];
    for (UInt32 i = 0; i < list->numPackets; ++i) {
        uint8_t status = 0;
        size_t k = 0;
        while (k < p->length) {
            uint8_t b = p->data[k];
            if (b >= 0xF8) { inject({b}, from); ++k; continue; }   // real time
            if (b == 0xF0) { while (k < p->length && p->data[k] != 0xF7) ++k; ++k; continue; }   // sysex: skipped
            if (b & 0x80) { status = b; ++k; }
            if (!status) { ++k; continue; }
            const int kind = status & 0xF0;
            const size_t need = (kind == 0xC0 || kind == 0xD0) ? 1 : 2;
            if (k + need > p->length) break;
            std::vector<uint8_t> m{status};
            for (size_t j = 0; j < need; ++j) m.push_back(p->data[k + j]);
            k += need;
            inject(m, from);
        }
        p = MIDIPacketNext(p);
    }
}

static void readProc(const MIDIPacketList* list, void*, void* srcConn) {
    const char* name = static_cast<const char*>(srcConn);
    readPackets(list, name ? name : "midi");
}

// Connects the input port to every source (a keyboard plugged in later too: called on setup changes).
static void connectAll() {
    if (!g_inPort) return;
    const ItemCount n = MIDIGetNumberOfSources();
    int connected = 0;
    for (ItemCount i = 0; i < n; ++i) {
        MIDIEndpointRef e = MIDIGetSource(i);
        if (e == g_src) continue;
        MIDIPortDisconnectSource(g_inPort, e);
        if (MIDIPortConnectSource(g_inPort, e, (void*)"keyboard") == noErr) ++connected;
    }
    g_sources = connected;
}

static void notifyProc(const MIDINotification* n, void*) {
    if (n && n->messageID == kMIDIMsgSetupChanged) connectAll();
}

static bool startCoreMidi() {
    mach_timebase_info_data_t tb;
    mach_timebase_info(&tb);
    g_nsPerTick = (double)tb.numer / tb.denom;
    if (MIDIClientCreate(CFSTR("WibWob-DOS"), notifyProc, nullptr, &g_client) != noErr) return false;
    MIDISourceCreate(g_client, CFSTR("WibWob-DOS"), &g_src);
    MIDIDestinationCreate(g_client, CFSTR("WibWob-DOS"), readProc, (void*)"virtual", &g_dst);
    if (MIDIInputPortCreate(g_client, CFSTR("in"), readProc, nullptr, &g_inPort) != noErr) return true;
    connectAll();
    return true;
}
#endif

void start() {
    static std::once_flag once;
    std::call_once(once, [] {
        std::string want = "coremidi";
        if (const char* e = std::getenv("WWDOS_MIDI")) if (*e) want = e;
#ifndef __APPLE__
        if (want == "coremidi") want = "null";
#endif
        if (want == "off") return;
#ifdef __APPLE__
        if (want == "coremidi" && startCoreMidi()) { g_kind = 2; return; }
#endif
#ifdef __EMSCRIPTEN__
        ww_midi_start(0);
#endif
        g_kind = 1;
    });
}

void send(const std::vector<uint8_t>& bytes, double atClockMs, const std::string& from) {
    if (g_kind == 0 || bytes.empty()) return;
    const double due = atClockMs + leadMs();
    {
        std::lock_guard<std::mutex> lk(g_mu);
        Msg m;
        m.ms = due;
        m.out = true;
        m.bytes = bytes;
        m.from = from;
        logMsg(m);
        ++g_outCount;
    }
#ifdef __APPLE__
    if (g_kind == 2 && g_src) {
        const double aheadMs = std::max(0.0, due - clockMs());
        const MIDITimeStamp ts = mach_absolute_time() + (MIDITimeStamp)(aheadMs * 1e6 / g_nsPerTick);
        Byte buf[256];
        MIDIPacketList* list = reinterpret_cast<MIDIPacketList*>(buf);
        MIDIPacket* pk = MIDIPacketListInit(list);
        pk = MIDIPacketListAdd(list, sizeof(buf), pk, ts, bytes.size(), bytes.data());
        if (pk) MIDIReceived(g_src, list);
    }
#endif
#ifdef __EMSCRIPTEN__
    ww_midi_send(bytes.data(), (int)bytes.size(), std::max(0.0, due - clockMs()));
#endif
}

}  // namespace midi
}  // namespace sound
