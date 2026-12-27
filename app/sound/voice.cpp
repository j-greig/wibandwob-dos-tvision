#include "voice.h"

#include "synth.h"
#include "../llm/base/command_pipe.h"
#include "../llm/base/path_search.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>

#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

extern char** environ;

namespace sound {
namespace voice {

static std::mutex g_mu;
static long g_renders = 0;

#ifdef __EMSCRIPTEN__
// The page's voice (tools/voice/small_voice.js, linked in as WWSmallVoice): from the file built into the page
// when there is one, else read from Base the first time somebody speaks. A PDF has no WebAssembly and no voice.
EM_JS(void, ww_voice_load, (), {
    var V = Module.wwVoice = Module.wwVoice || { state: 0, why: '', from: '', at: 0 };
    if (V.state || (V.at && Date.now() - V.at < 10000)) return;   // loading or ready, or it failed just now
    if (typeof WWSmallVoice === 'undefined' || typeof WebAssembly === 'undefined') { V.why = 'this page has no voice'; return; }
    V.state = 1;
    V.at = Date.now();
    var got;
    try { got = FS.readFile('/voice/wibwob-voice.bin'); V.from = 'page'; } catch (e) { V.from = 'Base'; }
    (got ? Promise.resolve(got) : WWSmallVoice.fromChain()).then(WWSmallVoice.start).then(
        function (speak) { V.speak = speak; V.state = 2; V.why = ''; },
        function (e) { V.state = 0; V.at = Date.now(); V.why = String(e && e.message || e); });
});
EM_JS(int, ww_voice_state, (), { return Module.wwVoice ? Module.wwVoice.state : 0; });
EM_JS(char*, ww_voice_text, (int which), {
    var V = Module.wwVoice || {}, s = (which ? V.from : V.why) || '', n = lengthBytesUTF8(s) + 1, p = _malloc(n);
    stringToUTF8(s, p, n);
    return p;
});
// Speaks into a malloc'd block of samples; their number goes to *count.
EM_JS(int16_t*, ww_voice_speak, (const char* who, const char* words, int* count), {
    var a = Module.wwVoice.speak(UTF8ToString(who), UTF8ToString(words)), p = _malloc(a.length * 2 + 2);
    HEAP16.set(a, p >> 1);
    HEAP32[count >> 2] = a.length;
    return p;
});
static std::string pageText(int which) {
    char* p = ww_voice_text(which);
    std::string s = p;
    std::free(p);
    return s;
}
std::string sayPath() { return ""; }
Ready ready() { const int s = ww_voice_state(); return s == 2 ? Ready::Yes : s == 1 ? Ready::Loading : Ready::No; }
void prepare() { ww_voice_load(); }
std::string engine() { return "small"; }
std::string whyNot() {
    const std::string why = pageText(0);
    return ready() == Ready::Loading ? "the voice is on its way; ask again in a moment" : why.empty() ? "the voice is not loaded yet" : why;
}
#else
// The small voice through node, for a machine without `say`; "" when it has no node or no voice file.
static std::string smallSay() {
    static const std::string path = [] {
        const char* repo = std::getenv("WWDOS_REPO");
        const char* file = std::getenv("WWDOS_VOICE_FILE");
        for (const std::string& root : {std::string(repo ? repo : ""), std::string("."), std::string(WWDOS_SOURCE_DIR)}) {
            if (root.empty()) continue;
            const std::string say = root + "/tools/voice/small_say.mjs";
            if (access(say.c_str(), X_OK) == 0 && !ww_find_on_path("node").empty() &&
                ww_file_readable(file && *file ? std::string(file) : root + "/voice/wibwob-voice.bin")) return say;
        }
        return std::string();
    }();
    return path;
}
std::string sayPath() {
    if (const char* e = std::getenv("WWDOS_SAY")) if (*e) return e;
    static const bool mac = access("/usr/bin/say", X_OK) == 0;
    const char* want = std::getenv("WWDOS_VOICE");
    if ((!mac || (want && std::string(want) == "small")) && !smallSay().empty()) return smallSay();
    return "/usr/bin/say";
}
Ready ready() { return access(sayPath().c_str(), X_OK) == 0 ? Ready::Yes : Ready::No; }
void prepare() {}
std::string engine() { return ready() == Ready::No ? "none" : sayPath() == smallSay() ? "small" : "say"; }
std::string whyNot() {
    return "this machine has no voice: it needs macOS say, or node and the small voice (node tools/voice/fetch_voice.mjs)";
}
#endif

long renders() { std::lock_guard<std::mutex> lk(g_mu); return g_renders; }

bool validWord(const std::string& w) {
    if (w.empty() || w.size() > 24) return false;
    bool letter = false;
    for (char c : w) {
        if (std::isalpha((unsigned char)c)) letter = true;
        else if (c != '\'' && c != '-' && c != ' ') return false;
    }
    return letter;
}

// The voices 'say' has, read once ("say -v ?": one voice a line, its name before the locale).
static const std::vector<std::string>& installed() {
#ifdef __EMSCRIPTEN__
    static const std::vector<std::string> names = {"Sandy (English (UK))", "Grandpa (English (UK))"};
#else
    static std::vector<std::string> names = [] {
        std::vector<std::string> out;
        const std::string cmd = shell_quote(sayPath()) + " -v '?' 2>/dev/null";
        if (FILE* p = popen(cmd.c_str(), "r")) {
            char buf[512];
            while (fgets(buf, sizeof buf, p)) {
                // "Eddy (English (UK)) en_GB    # Hello!": the name, then the locale, then a sample line
                std::string l = buf;
                l = l.substr(0, l.find('#'));
                while (!l.empty() && std::isspace((unsigned char)l.back())) l.pop_back();
                size_t k = l.find_last_of(' ');
                if (k == std::string::npos) continue;
                std::string name = l.substr(0, k);
                while (!name.empty() && name.back() == ' ') name.pop_back();
                if (!name.empty()) out.push_back(name);
            }
            pclose(p);
        }
        return out;
    }();
#endif
    return names;
}

Singer singer(const std::string& who0) {
    const std::string who = who0 == "wob" ? "wob" : "wib";
    static const std::vector<std::string> wibVoices = {"Sandy (English (UK))", "Flo (English (UK))", "Kate", "Serena", "Daniel"};
    static const std::vector<std::string> wobVoices = {"Grandpa (English (UK))", "Reed (English (UK))", "Daniel", "Eddy (English (UK))", "Oliver"};
    const auto& want = who == "wob" ? wobVoices : wibVoices;
    Singer s;
    s.who = who;
    s.gain = who == "wob" ? 1.45 : 1.0;   // Grandpa runs under Sandy (voices.py's loudness match)
    const auto& have = installed();
    for (size_t i = 0; i < want.size(); ++i)
        if (std::find(have.begin(), have.end(), want[i]) != have.end()) {
            s.voice = want[i];
            s.fallback = i > 0;
            return s;
        }
    s.voice = want[0];   // none found: ask for the house voice and let 'say' choose
    s.fallback = true;
    return s;
}

#ifndef __EMSCRIPTEN__
static std::vector<int16_t> readWav(const std::string& path) {
    std::vector<int16_t> out;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return out;
    unsigned char h[12];
    if (std::fread(h, 1, 12, f) != 12 || std::memcmp(h, "RIFF", 4) || std::memcmp(h + 8, "WAVE", 4)) { std::fclose(f); return out; }
    int channels = 1, bits = 16;
    unsigned char ck[8];
    while (std::fread(ck, 1, 8, f) == 8) {
        const uint32_t len = ck[4] | (ck[5] << 8) | (ck[6] << 16) | ((uint32_t)ck[7] << 24);
        if (!std::memcmp(ck, "fmt ", 4)) {
            std::vector<unsigned char> fm(len);
            if (std::fread(fm.data(), 1, len, f) != len) break;
            if (len >= 16) { channels = fm[2] | (fm[3] << 8); bits = fm[14] | (fm[15] << 8); }
        } else if (!std::memcmp(ck, "data", 4)) {
            if (bits != 16 || channels < 1) break;
            std::vector<int16_t> raw(len / 2);
            raw.resize(std::fread(raw.data(), 2, raw.size(), f));
            for (size_t i = 0; i + (size_t)channels <= raw.size(); i += (size_t)channels) out.push_back(raw[i]);
            break;
        } else {
            std::fseek(f, (long)len + (len & 1), SEEK_CUR);
        }
    }
    std::fclose(f);
    return out;
}

static std::string cacheDir() {
    static const std::string d = [] {
        const char* t = std::getenv("TMPDIR");
        std::string base = (t && *t) ? t : "/tmp";
        if (!base.empty() && base.back() == '/') base.pop_back();
        std::string dir = base + "/wwdos-voice";
        ::mkdir(dir.c_str(), 0700);
        return dir;
    }();
    return d;
}

static uint64_t fnvStr(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

// Runs say (no shell: the word is one argument) to a 16-bit 22050 Hz WAV.
static bool runSay(const std::string& voiceName, const std::string& word, const std::string& out, std::string& err) {
    const std::string sayp = sayPath();
    const std::string fmt = "--file-format=WAVE";
    const std::string data = "--data-format=LEI16@22050";
    const char* argv[] = {sayp.c_str(), "-v", voiceName.c_str(), "-o", out.c_str(), fmt.c_str(), data.c_str(), word.c_str(), nullptr};
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    // The app blocks and ignores some signals; 'say' stalls mid-file with them, so it starts
    // with an empty mask and every signal at its default.
    posix_spawnattr_t at;
    posix_spawnattr_init(&at);
    sigset_t none, all;
    sigemptyset(&none);
    sigfillset(&all);
    posix_spawnattr_setsigmask(&at, &none);
    posix_spawnattr_setsigdefault(&at, &all);
    posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
    pid_t pid = 0;
    const int rc = posix_spawn(&pid, sayp.c_str(), &fa, &at, const_cast<char* const*>(argv), environ);
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&at);
    if (rc != 0) { err = "cannot run " + sayp; return false; }
    int st = 0;
    pid_t r;
    while ((r = ::waitpid(pid, &st, 0)) < 0 && errno == EINTR) {}
    if (r < 0) {
        // The app may ignore SIGCHLD, and then children are reaped for it and waitpid has no
        // status to give: wait for the process to go, then judge by the file.
        while (::kill(pid, 0) == 0) ::usleep(5000);
        struct stat fs;
        if (::stat(out.c_str(), &fs) != 0 || fs.st_size <= 44) { err = sayp + " wrote nothing for \"" + word + "\""; return false; }
        return true;
    }
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) { err = sayp + " failed for \"" + word + "\""; return false; }
    return true;
}

// True once the WAV is whole: its RIFF length matches the file's size. 'say' can return before
// the speech service has finished writing the file.
static bool wavComplete(const std::string& path) {
    struct stat fs;
    if (::stat(path.c_str(), &fs) != 0 || fs.st_size <= 44) return false;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char h[8];
    const bool ok = std::fread(h, 1, 8, f) == 8 && !std::memcmp(h, "RIFF", 4) &&
                    (long long)(h[4] | (h[5] << 8) | (h[6] << 16) | ((uint32_t)h[7] << 24)) + 8 == (long long)fs.st_size;
    std::fclose(f);
    return ok;
}

#endif

// What the voice says for words, silence trimmed; nullptr and why in err when it says nothing. keep leaves the
// WAV in the cache for the next run of the app.
static Pcm render(const std::string& who, const std::string& voiceName, const std::string& words, bool keep, std::string* err) {
    std::vector<int16_t> pcm;
#ifdef __EMSCRIPTEN__
    (void)voiceName; (void)keep;
    prepare();
    if (ready() != Ready::Yes) { if (err) *err = whyNot(); return nullptr; }
    int n = 0;
    int16_t* p = ww_voice_speak(who == "wob" ? "wob" : "wib", words.c_str(), &n);
    pcm.assign(p, p + n);
    std::free(p);
    { std::lock_guard<std::mutex> lk(g_mu); ++g_renders; }
#else
    (void)who;
    char name[40];
    std::snprintf(name, sizeof(name), "/%016llx.wav", (unsigned long long)fnvStr(voiceName + "|" + words + "|" + sayPath()));
    const std::string path = cacheDir() + name;
    struct stat st;
    if (::stat(path.c_str(), &st) != 0) {
        std::string e;
        // Written under a name of this desk's own and given its own when it is whole: several desks speak the same line at once.
        const std::string mine = path + "." + std::to_string(::getpid()) + ".wav";
        if (!runSay(voiceName, words, mine, e)) { ::unlink(mine.c_str()); if (err) *err = e; return nullptr; }
        // 'say' can return while the speech service is still writing the file (its header grows
        // with it): wait until the file is whole and has not grown for 100 ms (at most 3 s).
        // The small voice renames a whole file into place.
        long long last = -1;
        int still = engine() == "small" ? 5 : 0;
        for (int i = 0; i < 150 && still < 5; ++i) {
            struct stat fs;
            const long long sz = ::stat(mine.c_str(), &fs) == 0 ? (long long)fs.st_size : -1;
            still = (sz == last && wavComplete(mine)) ? still + 1 : 0;
            last = sz;
            ::usleep(20000);
        }
        ::rename(mine.c_str(), path.c_str());
        std::lock_guard<std::mutex> lk(g_mu);
        ++g_renders;
    }
    pcm = readWav(path);
    if (!keep || pcm.empty()) ::unlink(path.c_str());
#endif
    if (pcm.empty()) {
        // Seen when the app runs under a tmux server started outside the login (GUI) session:
        // 'say' exits 0 having written only a header.
        if (err) *err = "say wrote no speech for \"" + words + "\" (is the app outside the GUI session, under a detached tmux?)";
        return nullptr;
    }
    // trim the silence 'say' leaves before and after the word
    size_t a = 0, b = pcm.size();
    while (a < b && std::abs((int)pcm[a]) < 300) ++a;
    while (b > a && std::abs((int)pcm[b - 1]) < 300) --b;
    return std::make_shared<std::vector<int16_t>>(pcm.begin() + (long)a, pcm.begin() + (long)b);
}

Pcm spoken(const std::string& who, const std::string& word, std::string* err) {
    if (!validWord(word)) { if (err) *err = "a word is letters, ' - and spaces, at most 24"; return nullptr; }
    const Singer s = singer(who);
    const std::string key = s.voice + "|" + word;
    static std::map<std::string, Pcm> cache;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    Pcm pcm = render(s.who, s.voice, word, true, err);
    if (!pcm) return nullptr;
    std::lock_guard<std::mutex> lk(g_mu);
    cache[key] = pcm;
    return pcm;
}

static const char* const kScramble = "Good News";

bool canSpeak(const std::string& who) {
    if (who == "wib" || who == "wob") return true;
    const auto& have = installed();
    return who == "scramble" && std::find(have.begin(), have.end(), kScramble) != have.end();
}

Pcm speech(const std::string& who, const std::string& words, std::string* err) {
    // say reads a leading - as an option.
    size_t from = 0;
    while (from < words.size() && !std::isalnum((unsigned char)words[from])) ++from;
    if (from == words.size()) { if (err) *err = "nothing to say"; return nullptr; }
    return render(who, who == "scramble" ? kScramble : singer(who).voice, words.substr(from), false, err);
}

double pitchOf(const std::vector<int16_t>& pcm) {
    const int frame = 1024, hop = 512;
    const int minLag = kRate / 500, maxLag = kRate / 70;
    std::vector<double> f0s;
    for (size_t at = 0; at + frame + maxLag < pcm.size(); at += hop) {
        double energy = 0;
        for (int i = 0; i < frame; ++i) energy += (double)pcm[at + i] * pcm[at + i];
        if (energy / frame < 500.0 * 500.0) continue;   // too quiet to be voiced
        std::vector<double> rs(maxLag + 2, 0.0);
        double best = 0;
        for (int lag = minLag; lag <= maxLag + 1; ++lag) {
            double num = 0, d1 = 0, d2 = 0;
            for (int i = 0; i < frame; ++i) {
                const double x = pcm[at + i], y = pcm[at + i + lag];
                num += x * y;
                d1 += x * x;
                d2 += y * y;
            }
            rs[lag] = num / std::sqrt(d1 * d2 + 1e-9);
            if (lag <= maxLag) best = std::max(best, rs[lag]);
        }
        if (best < 0.6) continue;
        // The first peak close to the best (an octave below scores as well as the true period),
        // refined between samples by a parabola.
        int bestLag = 0;
        for (int lag = minLag + 1; lag < maxLag; ++lag)
            if (rs[lag] >= 0.9 * best && rs[lag] >= rs[lag - 1] && rs[lag] >= rs[lag + 1]) { bestLag = lag; break; }
        if (!bestLag) continue;
        const double a = rs[bestLag - 1], b = rs[bestLag], c = rs[bestLag + 1];
        const double den = a - 2 * b + c;
        const double lag = bestLag + (std::fabs(den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
        f0s.push_back((double)kRate / lag);
    }
    if (f0s.empty()) return 0;
    std::sort(f0s.begin(), f0s.end());
    return f0s[f0s.size() / 2];
}

// The same voice at the same pitch, k times as long: pieces of 30 ms laid half over each other, each taken where it fits the one before best.
static Pcm slower(const std::vector<int16_t>& in, double k) {
    const int piece = kRate * 30 / 1000, half = piece / 2, look = kRate * 8 / 1000;
    const int n = (int)in.size();
    if (n < piece + 2 * look) return std::make_shared<std::vector<int16_t>>(in);
    std::vector<int16_t> out(in.begin(), in.begin() + piece);
    int from = 0;
    while (true) {
        const int start = (int)out.size() - half;                      // where the next piece begins
        const int want = (int)(start / k), next = from + half;         // next: what would have followed the last piece
        if (want + piece + look >= n || next + half >= n) break;
        int best = want;
        double most = -1e300;
        for (int c = std::max(0, want - look); c <= want + look; ++c) {
            double fit = 0, size = 1;
            for (int i = 0; i < half; i += 2) { fit += (double)in[next + i] * in[c + i]; size += (double)in[c + i] * in[c + i]; }
            fit /= std::sqrt(size);
            if (fit > most) { most = fit; best = c; }
        }
        for (int i = 0; i < half; ++i) {
            const double up = (double)i / half;
            out[start + i] = (int16_t)std::lrint(out[start + i] * (1 - up) + in[best + i] * up);
        }
        out.insert(out.end(), in.begin() + best + half, in.begin() + best + piece);
        from = best;
    }
    out.insert(out.end(), in.begin() + std::min(n, from + piece), in.end());
    return std::make_shared<std::vector<int16_t>>(std::move(out));
}

// The same word, longer by its loudest part, which is a vowel: what comes before and after keeps its pace.
static Pcm held(const Pcm& in, size_t samples) {
    const int hop = kRate / 100, n = (int)in->size() / hop;
    std::vector<double> loud(n);
    for (int i = 0; i < n; ++i) for (int k = 0; k < hop; ++k) { const double v = (*in)[i * hop + k]; loud[i] += v * v; }
    const int top = int(std::max_element(loud.begin(), loud.end()) - loud.begin());
    int a = top, b = top + 1;
    while (a > 0 && loud[a - 1] > loud[top] * .25) --a;               // half as loud and more
    while (b < n && loud[b] > loud[top] * .25) ++b;
    if (b - a < 8) { a = std::max(0, top - 6); b = std::min(n, top + 7); }
    if (b - a < 8) return slower(*in, (double)samples / in->size());
    const std::vector<int16_t> vowel(in->begin() + a * hop, in->begin() + b * hop);
    const size_t want = samples - in->size() + vowel.size();
    Pcm more;
    double k = (double)want / vowel.size();
    for (int i = 0; i < 4 && (!more || more->size() < want); ++i, k *= 1.01 * want / more->size()) more = slower(vowel, k);      // it stops a piece before the end
    auto out = std::make_shared<std::vector<int16_t>>(in->begin(), in->begin() + a * hop);
    out->insert(out->end(), more->begin(), more->end());
    out->insert(out->end(), in->begin() + b * hop, in->end());
    return out;
}

Pcm sung(const std::string& who, const std::string& word, int midi, double durMs, std::string* err, bool stretch) {
    Pcm src = spoken(who, word, err);
    if (!src) return nullptr;
    const std::string key = singer(who).voice + "|" + word + "|" + std::to_string(midi) + "|" + std::to_string((long)durMs) + (stretch ? "|s" : "");
    static std::map<std::string, Pcm> cache;
    static std::map<const std::vector<int16_t>*, double> pitches;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    double f0;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        auto it = pitches.find(src.get());
        f0 = it != pitches.end() ? it->second : -1;
    }
    if (f0 < 0) {
        f0 = pitchOf(*src);
        std::lock_guard<std::mutex> lk(g_mu);
        pitches[src.get()] = f0;
    }
    // Resample: reading the word faster raises its pitch to the note's (and shortens it).
    const double ratio = f0 > 0 ? noteHz(midi) / f0 : 1.0;
    const size_t maxOut = (size_t)std::max(1.0, durMs * kRate / 1000.0);
    if (const double want = maxOut * ratio; stretch && !src->empty() && want > src->size() * 1.02) src = held(src, (size_t)want + kRate / 50);
    auto out = std::make_shared<std::vector<int16_t>>();
    for (size_t i = 0;; ++i) {
        const double pos = i * ratio;
        const size_t k = (size_t)pos;
        if (k + 1 >= src->size() || out->size() >= maxOut) break;
        const double fr = pos - k;
        out->push_back((int16_t)std::lrint((*src)[k] * (1 - fr) + (*src)[k + 1] * fr));
    }
    const size_t fade = std::min(out->size(), (size_t)(kRate / 100));
    for (size_t i = 0; i < fade; ++i) {
        auto& v = (*out)[out->size() - 1 - i];
        v = (int16_t)std::lrint(v * (double)i / fade);
    }
    std::lock_guard<std::mutex> lk(g_mu);
    cache[key] = out;
    return out;
}

}  // namespace voice
}  // namespace sound
