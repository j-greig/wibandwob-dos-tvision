// Any window can talk (docs/voices.md).
//
// say puts lines in a queue; one is spoken at a time, so Wib and Wob never talk over each other. A line is cut into
// sentences, so the first is heard before the last is rendered and hush is quick. The words come from
// sound::voice::speech (macOS say, or the small voice) and go onto the desk's one sound stream, where the ears hear
// them too. While a window talks a note shows in the bottom edge of its frame.
#define Uses_TProgram
#define Uses_TApplication
#define Uses_TDeskTop
#define Uses_TWindow
#define Uses_TDrawBuffer
#define Uses_TScreen
#define Uses_TEvent
#define Uses_TView
#define Uses_TGroup
#include <tvision/tv.h>

#include "speak.h"

#include "chat_speech.h"
#include "describe.h"
#include "desk_feature.h"
#include "desk_mosh.h"
#include "desk_windows.h"
#include "notitle_frame.h"
#include "resident_overlay.h"
#include "sound/ears.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "sound/voice.h"
#include "core/json_utils.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>

namespace {

using KV = std::map<std::string, std::string>;
using speak::Line;

const size_t kChunk = 200;      // characters rendered at a time
const size_t kMost = 6000;      // characters waiting, about six minutes of talk
const double kBreathMs = 180;   // between two lines

// A sentence being rendered, off the main thread where there is one.
struct Render {
    std::mutex mu;
    bool done = false;
    sound::Pcm pcm;
    std::string err;
};

struct Voice {
    bool on = true;
    std::deque<Line> waiting;
    Line now;
    std::shared_ptr<Render> rendering;
    sound::Pcm sounding;
    double startMs = 0, endMs = 0;
    long said = 0;
    std::string trouble;        // why the last line was not heard
} g;
TView* g_mark = nullptr;

// ---------------------------------------------------------------- words

// What a voice can read: ASCII, with accents taken off and kaomoji, box drawing and the like gone.
std::string plain(const std::string& in) {
    static const char* const kFold =   // U+00C0 to U+00FF
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string out;
    for (size_t i = 0; i < in.size();) {
        const unsigned char c = in[i];
        const int len = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        unsigned cp = c < 0x80 ? c : c & (0xFF >> (len + 1));
        for (int k = 1; k < len && i + k < in.size(); ++k) cp = (cp << 6) | (in[i + k] & 0x3F);
        i += len;
        char to = ' ';
        if (cp >= 0x20 && cp < 0x7F && !std::strchr("`*_|<>#~^{}[]\\", (int)cp)) to = (char)cp;
        else if (cp >= 0xC0 && cp <= 0xFF) to = kFold[cp - 0xC0];
        else if (cp == 0x2018 || cp == 0x2019) to = '\'';
        else if (cp == 0x201C || cp == 0x201D) to = '"';
        else if (cp == 0x2013 || cp == 0x2014) to = ',';
        else if (cp == 0x2026) to = '.';
        if (to != ' ' || (!out.empty() && out.back() != ' ')) out += to;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

bool hasWords(const std::string& s) {
    return std::any_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x80 && std::isalnum(c); });
}

// Sentences of at most kChunk characters, broken at a space when one is longer.
std::vector<std::string> sentences(const std::string& s) {
    std::vector<std::string> out;
    size_t from = 0;
    while (from < s.size()) {
        size_t to = std::string::npos;
        for (size_t i = from; i < s.size() && i - from < kChunk; ++i)
            if (std::strchr(".!?;", s[i]) && (i + 1 == s.size() || s[i + 1] == ' ') && (i - from > 30 || i + 1 == s.size())) { to = i + 1; break; }
        if (to == std::string::npos) {
            to = std::min(s.size(), from + kChunk);
            const size_t space = to < s.size() ? s.rfind(' ', to) : std::string::npos;
            if (space != std::string::npos && space > from) to = space;
        }
        const std::string one = s.substr(from, to - from);
        if (hasWords(one)) out.push_back(one);
        from = to;
    }
    return out;
}

// Rows of text as lines to say. A row that names Wib or Wob gives them the voice from there on, unless who is set;
// rows of one paragraph are joined, and rows that are mostly drawing are left out.
std::vector<Line> script(const std::vector<std::string>& rows, const std::string& who, const std::string& window) {
    std::vector<Line> out;
    std::string speaker = who.empty() ? "wib" : who;
    bool fresh = true;
    for (const auto& row : rows) {
        std::string words = row, named;
        speech::takeSpeaker(words, named);
        words = plain(words);
        const auto letters = std::count_if(words.begin(), words.end(), [](unsigned char c) { return std::isalnum(c); });
        if (!letters || letters * 10 < (long)words.size() * 4) { fresh = true; continue; }
        if (who.empty() && !named.empty() && named != speaker) { speaker = named; fresh = true; }
        if (fresh) out.push_back({speaker, words, window});
        else out.back().words += " " + words;
        fresh = false;
    }
    return out;
}

// ---------------------------------------------------------------- windows

std::string titleOf(TWindow* w) {
    const char* t = w->getTitle(0);
    return t ? t : "";
}

TWindow* front(TWwdosApp& app) {
    for (TWindow* w : ww::deskWindows())
        if ((w->state & sfVisible) && !deskmosh::isShard(w) && !ww::deskIdOf(app, w).empty()) return w;
    return nullptr;
}

// What a window says when it is asked to read itself: its text, or, for a picture, the sentence that says what it is.
std::vector<Line> reading(TWwdosApp& app, TWindow* w, const std::string& who) {
    std::string state, cls;
    std::vector<std::string> text;
    bool model = false;
    const std::string id = ww::deskIdOf(app, w);
    std::vector<Line> lines;
    if (ww::describeWindow(w, state, text, model, cls) && model) lines = script(text, who, id);
    if (lines.empty()) lines = script({state.empty() ? titleOf(w) : state}, who, id);
    return lines;
}

// The note on the frame of the window that talks, in the frame's own colours; not drawn on a window with no frame
// or where another window lies over it.
void placeMark(TWwdosApp& app) {
    auto* m = static_cast<resident::TOverlayCell*>(g_mark);
    TWindow* w = g.sounding && !g.now.window.empty() ? ww::deskFind(app, g.now.window) : nullptr;
    TDeskTop* d = TProgram::deskTop;
    TPoint at{0, 0};
    bool seen = w && w->owner == d && (w->state & sfVisible) && hasVisibleFrame(w) && w->size.x > 6;
    if (seen) {
        at = TPoint{w->origin.x + 2, w->origin.y + w->size.y - 1};
        seen = d->getExtent().contains(at);
        for (TWindow* f : ww::deskWindows()) {
            if (f == w || !seen) break;
            if ((f->state & sfVisible) && f->getBounds().contains(at)) seen = false;
        }
    }
    if (!seen) {
        if (m && (m->state & sfVisible)) m->hide();
        return;
    }
    at.x += d->origin.x;
    at.y += d->origin.y;
    const TColorAttr a = TScreen::screenBuffer[at.y * TScreen::screenWidth + at.x - 1].attribute;
    const std::string note = (long)(sound::clockMs() / 400) % 2 ? "♪" : "♫";
    if (!m) {
        g_mark = m = new resident::TOverlayCell(TRect(at.x, at.y, at.x + 1, at.y + 1));
        m->text = note;
        m->attr = a;
        TProgram::application->insert(m);
        return;
    }
    const bool redraw = m->text != note || !(m->attr == a);
    m->text = note;
    m->attr = a;
    if (m->origin.x != at.x || m->origin.y != at.y) m->moveTo(at.x, at.y);
    if (!(m->state & sfVisible)) m->show();
    else if (redraw) m->drawView();
}

// ---------------------------------------------------------------- talking

bool talking() { return g.sounding || g.rendering || !g.waiting.empty(); }

void hush() {
    if (g.sounding) sound::mixer().dropSample(g.sounding);
    g.sounding = nullptr;
    g.rendering = nullptr;   // a render under way ends unheard
    g.waiting.clear();
}

void start(const Line& line) {
    g.now = line;
    auto r = g.rendering = std::make_shared<Render>();
    auto work = [r, line] {
        std::string err;
        sound::Pcm pcm = sound::voice::speech(line.who, line.words, &err);
        std::lock_guard<std::mutex> lk(r->mu);
        r->pcm = pcm;
        r->err = err;
        r->done = true;
    };
#ifdef __EMSCRIPTEN__
    work();   // about a millisecond
#else
    if (sound::streamSteps()) work();   // the desk's time stands still meanwhile
    else std::thread(work).detach();
#endif
}

void play(sound::Pcm pcm) {
    const double asked = sound::clockMs(), gain = 0.9 * (g.now.who == "wob" ? sound::voice::singer("wob").gain : 1.0);
    sound::mixer().scheduleSample(pcm, gain, sound::sampleForClock(asked));
    g.sounding = pcm;
    g.startMs = asked + sound::leadMs();
    g.endMs = g.startMs + pcm->size() * 1000.0 / sound::kRate;
    ++g.said;
    g.trouble.clear();
    sound::Heard h;
    h.startMs = g.startMs;
    h.endMs = g.endMs;
    h.durMs = g.endMs - g.startMs;
    h.source = "voice";
    h.window = g.now.window;
    h.voice = h.who = g.now.who;
    h.word = g.now.words;
    h.level = gain;
    sound::ears().hear(h);
}

// Why nothing can sound at the moment though it will: "" when it can.
std::string holdingFor() {
#ifdef __EMSCRIPTEN__
    if (!sound::webAudioRunning()) return "a key or a click: a browser gives no sound before one";
#endif
    if (sound::voice::ready() == sound::voice::Ready::Loading) return "the voice to load";
    return "";
}

void tick(TWwdosApp& app) {
    // A window that closes stops talking.
    auto gone = [&](const Line& l) { return !l.window.empty() && !ww::deskFind(app, l.window); };
    if (!g.waiting.empty())
        g.waiting.erase(std::remove_if(g.waiting.begin(), g.waiting.end(), gone), g.waiting.end());
    if ((g.sounding || g.rendering) && gone(g.now)) {
        if (g.sounding) sound::mixer().dropSample(g.sounding);
        g.sounding = nullptr;
        g.rendering = nullptr;
    }
    if (g.sounding && sound::clockMs() >= g.endMs + kBreathMs) g.sounding = nullptr;
    if (g.rendering) {
        std::shared_ptr<Render> r = g.rendering;
        std::lock_guard<std::mutex> lk(r->mu);
        if (r->done) {
            g.rendering = nullptr;
            if (r->pcm) play(r->pcm);
            else g.trouble = r->err;
        }
    } else if (!g.waiting.empty() && sound::voice::ready() == sound::voice::Ready::No) {   // it failed to load
        g.trouble = sound::voice::whyNot();
        g.waiting.clear();
    } else if (!g.sounding && !g.waiting.empty() && holdingFor().empty()) {
        const Line line = g.waiting.front();
        g.waiting.pop_front();
        start(line);
    }
    placeMark(app);
}

// ---------------------------------------------------------------- command


std::string state() {
    size_t left = 0;
    for (const auto& l : g.waiting) left += l.words.size();
    std::ostringstream o;
    o << "{\"ok\":true,\"standing\":\"data\",\"on\":" << (g.on ? "true" : "false") << ",\"engine\":" << json_quote(sound::voice::engine())
      << ",\"out\":" << json_quote(sound::streamOut()) << ",\"talking\":" << (talking() ? "true" : "false");
    if (g.sounding) o << ",\"now\":{\"who\":" << json_quote(g.now.who) << ",\"window\":" << json_quote(g.now.window) << ",\"words\":" << json_quote(g.now.words)
                      << ",\"left_ms\":" << (long)std::max(0.0, g.endMs - sound::clockMs()) << "}";
    o << ",\"waiting\":" << g.waiting.size() << ",\"waiting_chars\":" << left << ",\"waiting_for\":" << json_quote(g.waiting.empty() ? "" : holdingFor())
      << ",\"said\":" << g.said << ",\"trouble\":" << json_quote(g.trouble) << ",\"voices\":[\"wib\",\"wob\""
      << (sound::voice::engine() == "say" && sound::voice::canSpeak("scramble") ? ",\"scramble\"" : "") << "]}";
    return o.str();
}

std::string get(const KV& kv, const char* k) { return sound::kvGet(kv, k); }

std::string exec(TWwdosApp& app, const std::string&, const KV& kv, bool* handled) {
    *handled = true;
    const std::string action = get(kv, "action");
    if (action == "state") return state();
    if (action == "stop") { hush(); return "ok"; }
    if (action == "on" || action == "off") {
        g.on = action == "on";
        if (!g.on) hush();
        return "ok";
    }
    if (!action.empty()) return "err action is state|stop|on|off, or leave it out and give text= or id=";

    const std::string who = get(kv, "who"), text = get(kv, "text");
    std::string id = get(kv, "id");
    if (!who.empty() && who != "wib" && who != "wob" && who != "scramble") return "err who is wib, wob or scramble";
    TWindow* w = nullptr;
    if (id == "front" || (id.empty() && text.empty())) {
        if (!(w = front(app))) return "err no window to read";
        id = ww::deskIdOf(app, w);
    } else if (!id.empty() && !(w = ww::deskFind(app, id))) {
        return "err no window " + id;
    }
    const std::vector<Line> lines = text.empty() ? reading(app, w, who) : script(ww::splitText(text), who, id);
    if (lines.empty()) return "err no words to say in that";
    const std::string err = speak::say(lines);
    return err.empty() ? state() : "err " + err;
}

}  // namespace

namespace speak {

std::string say(const std::vector<Line>& lines) {
    if (!g.on) return "speech is off (say action=on)";
    if (!sound::streamRunning()) return "the sound stream is off (WWDOS_SOUND_OUT=off)";
    sound::voice::prepare();
#ifndef __EMSCRIPTEN__
    if (sound::voice::ready() == sound::voice::Ready::No) return sound::voice::whyNot();
#endif
    std::vector<Line> cut;
    size_t chars = 0;
    for (const auto& l : g.waiting) chars += l.words.size();
    for (const auto& l : lines) {
        if (!sound::voice::canSpeak(l.who)) return l.who + " has no voice on this machine";
        for (const auto& s : sentences(plain(l.words))) {
            cut.push_back({l.who, s, l.window});
            chars += s.size();
        }
    }
    if (chars > kMost) return "too much to say at once: " + std::to_string(chars) + " characters, at most " + std::to_string(kMost);
    g.waiting.insert(g.waiting.end(), cut.begin(), cut.end());
    return "";
}

}  // namespace speak

WW_DESK_FEATURE(speak) {
    f.commands = {
        {"say", "Speak aloud as Wib or Wob, one line at a time. text= what to say (a line that starts Wib: or Wob: takes that voice), id= the window that says it; "
                "id= alone (or front) reads that window's words. who=wib|wob keeps one voice (scramble too, on a Mac). action=stop hushes, off and on, state", false},
    };
    f.exec = exec;
    f.says = [](const std::string&, const KV& kv) {
        const std::string action = get(kv, "action"), id = get(kv, "id"), who = get(kv, "who");
        if (action == "state") return std::string();
        std::string line = "say";
        for (const auto& p : {std::make_pair("action", action), std::make_pair("who", who), std::make_pair("id", id)})
            if (!p.second.empty()) line += std::string(" ") + p.first + "=" + p.second;
        const std::string text = get(kv, "text");
        return text.empty() ? line : line + " \"" + ww::clipText(text, 60) + "\"";
    };
    f.menu = {{"Read window as Wib", "say who=wib id=front"}, {"Read window as Wob", "say who=wob id=front"}, {"Hu~s~h", "say action=stop"}};
    f.start = [](TWwdosApp&) {
        const char* e = std::getenv("WIBWOB_TTS");   // the chat's switch, and the desk's
        const std::string v = e ? e : "";
        g.on = !(v == "0" || v == "off" || v == "false" || v == "no");
    };
    f.tick = tick;
    f.stop = [](TWwdosApp&) { hush(); };
}
