#include "tr808_view.h"

#define Uses_TDrawBuffer
#define Uses_TKeys
#define Uses_TProgram
#define Uses_TDeskTop
#include <tvision/tv.h>

#include "band.h"
#include "tr808_audio.h"
#include "tr808_play.h"
#include "sound/ears.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "sound/midi.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cmath>
#include <cstring>
#include <sstream>
#include <vector>

using namespace tr808;

// ── Event sink ────────────────────────────────────────────────────────────

static Tr808EventSink gSink = nullptr;
void tr808SetEventSink(Tr808EventSink sink) { gSink = sink; }

// The machine's one clock (the sound stream's samples when it runs), shared with the synth and scores.
static double nowMs() { return sound::clockMs(); }

static long long epochMs() {
    using namespace std::chrono;
    return (long long)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

// Display columns of a UTF-8 string whose glyphs are all one cell wide.
static int cols(const std::string& s) {
    int n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
    return n;
}

// ── View ──────────────────────────────────────────────────────────────────

TTR808View::TTR808View(const TRect& bounds) : TView(bounds) {
    growMode = gfGrowHiX | gfGrowHiY;
    options |= ofSelectable | ofFirstClick;
    eventMask |= evBroadcast | evKeyDown | evMouseUp | evMouseMove | evMouseWheel;
    static int machines = 0;
    machine_ = ++machines;
}

TTR808View::~TTR808View() {
    band::drumGone(this);
    if (timer_) killTimer(timer_);
}

void TTR808View::publish(const char* type, const std::string& body) {
    if (gSink) gSink(dynamic_cast<TWindow*>(owner), type, body);
}

std::string TTR808View::transportBody(const char* change) const {
    std::ostringstream o;
    o << "\"state\":\"" << (eng_.playing() ? "playing" : "stopped") << "\""
      << ",\"change\":\"" << change << "\""
      << ",\"tempo\":" << eng_.tempo() << ",\"swing\":" << eng_.swing()
      << ",\"scale\":\"" << scaleId(eng_.scale()) << "\""
      << ",\"pattern\":\"" << eng_.slotLabel() << "\""
      << ",\"step_ms\":" << eng_.baseStepMs()
      << ",\"at\":" << epochMs();
    return o.str();
}

// A drum's knobs, from what the pattern holds. The panel has tone, tuning, decay and snappy where the machine has them;
// the other settings (tune on a drum with no tuning knob, decay on one that has none) bend the finished sound.
static Knobs knobsOf(int v, const Pattern& p) {
    auto at = [&](const char* id) { const int i = paramIndex(v, id); return i < 0 ? 50 : p.params[(size_t)v][(size_t)i]; };
    Knobs k;
    if (v == BD) { k.a = at("tone") + at("attack") - 50; k.b = at("decay"); k.tune = at("tune"); }
    else if (v == SD) { k.a = at("tone"); k.b = at("snappy"); k.tune = at("tune"); k.length = at("decay"); }
    else if (v == CY) { k.a = at("tone"); k.b = at("decay"); k.tune = at("tune"); }
    else if (v == OH) k.a = at("decay");
    else if (v == CP) k.length = 100 - at("snappy");
    else { k.a = at("tune"); k.length = at("decay"); }
    return k;
}

// The hit lands on the sample it is due (plus the lead), never late by a timer's wake-up. accent: 0, or how high the
// accent knob stands (0 to 1); at the top a hit is 7 dB louder and struck harder.
static void drum(int v, const Pattern& p, double accent, int master, double atMs, int machine) {
    const int level = p.params[(size_t)v][(size_t)paramIndex(v, "level")];
    playDrum(v, knobsOf(v, p), 0.62 * (level / 80.0) * (master / 100.0) * std::pow(10.0, accent * 7 / 20), accent, atMs, machine);
}

void TTR808View::fire(const StepEvent& ev) {
    const Pattern& p = eng_.pattern();
    lit_ = ev.voices;
    if (ev.accent) lit_.push_back(kAccentSel);
    std::ostringstream voices, levels;
    for (size_t i = 0; i < ev.voices.size(); ++i) {
        const int v = ev.voices[i];
        const int lvl = eng_.getParam(v, "level");
        if (i) { voices << ","; levels << ","; }
        voices << "\"" << voiceDef(v).id << "\"";
        levels << "\"" << voiceDef(v).id << "\":" << lvl;
        double vol = 0.9 * (ev.accent ? 1.0 + eng_.accentLevel() / 240.0 : 1.0)
                   * (lvl / 80.0) * (eng_.master() / 100.0);
        if (vol > 0.0 && audioEnabled()) drum(v, p, ev.accent ? eng_.accentLevel() / 100.0 : 0, eng_.master(), ev.atMs, machine_);
        if (vol > 0.0) {
            // The ears hear the hit as the engine played it, sound on or off.
            sound::Heard h;
            h.startMs = ev.atMs + sound::leadMs();
            h.endMs = h.startMs + drumMs(v, knobsOf(v, p));
            h.source = "tr808";
            TWindow* win = dynamic_cast<TWindow*>(owner);
            h.window = (win && sound::host().idOf) ? sound::host().idOf(win) : "";
            h.voice = voiceDef(v).id;
            h.step = ev.step;
            h.level = vol;
            h.accent = ev.accent;
            h.tempo = eng_.tempo();
            h.who = startedBy_;
            sound::ears().hear(h);
        }
    }
    // MIDI out: the step's clock ticks (24 a beat) and its hits as General MIDI drums on channel 10.
    if (sound::midi::clockOut()) {
        const double tick = 60000.0 / eng_.tempo() / 24.0;
        const int ticks = std::max(1, (int)std::lround(eng_.baseStepMs() / tick));
        for (int k = 0; k < ticks; ++k) sound::midi::send({0xF8}, ev.atMs + k * tick, "tr808");
        midiLastMs_ = ev.atMs + ticks * tick;   // stop goes out after the ticks already sent
    }
    for (int v : ev.voices) {
        const int lvl = eng_.getParam(v, "level");
        const int vel = std::max(1, std::min(127, (int)std::lround(lvl * 1.27 * (ev.accent ? 1.0 : 0.8))));
        const uint8_t key = (uint8_t)sound::midi::gmDrum(v);
        sound::midi::send({0x99, key, (uint8_t)vel}, ev.atMs, "tr808");
        sound::midi::send({0x89, key, 0}, ev.atMs + 50, "tr808");
    }
    // Steps with hits are published as tr808_step. A silent step goes out as tr808_tick for
    // the app alone (the desk mosh keeps time on it; the sink does not pass it to subscribers).
    band::drumFired(this, ev.step, ev.atMs, ev.gapMs, eng_.tempo(), eng_.scale() == Scale::S16);
    const double heardMs = ev.atMs + sound::leadMs();   // when the step is heard, on the sound clock
    if (ev.voices.empty() && !ev.accent) {
        std::ostringstream t;
        t << "\"step\":" << ev.step << ",\"tempo\":" << eng_.tempo() << ",\"clock_ms\":" << heardMs;
        publish("tr808_tick", t.str());
        return;
    }
    std::ostringstream o;
    o << "\"step\":" << ev.step << ",\"clock_ms\":" << heardMs << ",\"voices\":[" << voices.str() << "]"
      << ",\"levels\":{" << levels.str() << "}"
      << ",\"accent\":" << (ev.accent ? "true" : "false")
      << ",\"accent_level\":" << eng_.accentLevel() << ",\"master\":" << eng_.master()
      << ",\"tempo\":" << eng_.tempo() << ",\"swing\":" << eng_.swing()
      << ",\"scale\":\"" << scaleId(eng_.scale()) << "\""
      << ",\"gap_ms\":" << ev.gapMs << ",\"last_step\":" << p.lastStep
      << ",\"pattern\":\"" << eng_.slotLabel() << "\""
      << ",\"at\":" << epochMs();
    publish("tr808_step", o.str());
}

void TTR808View::schedule() {
    if (timer_) { killTimer(timer_); timer_ = nullptr; }
    if (!eng_.playing()) return;
    double ms = eng_.msUntilNext(nowMs());
    timer_ = setTimer((uint)std::max(1.0, ms + 0.5), -1);
}

void TTR808View::onTimer() {
    timer_ = nullptr;
    for (const auto& ev : eng_.poll(nowMs())) fire(ev);
    warm(eng_.step() + 1);
    schedule();
    drawView();
}

// Make the sounds of a step before it is due: a cymbal takes longer to work out than a late hit can hide.
void TTR808View::warm(int step) {
    if (!audioEnabled()) return;
    const Pattern& p = eng_.pattern();
    step %= std::max(1, p.lastStep);
    for (int v = 0; v < kVoices; ++v)
        if (p.steps[(size_t)v][(size_t)step] && eng_.shouldPlay(v)) warmDrum(v, knobsOf(v, p), p.accent[(size_t)step] ? eng_.accentLevel() / 100.0 : 0);
}

// A started drum machine is heard: an empty pattern (no step on, no accent) takes this preset first.
static const char* kStartPreset = "classic-house";

void TTR808View::play(double atMs) {
    if (eng_.playing()) return;
    band::drumGone(this);
    if (atMs < 0 && band::drumWaits(this, [this](double bar) { const std::string who = startedBy_; begin(bar); startedBy_ = who; })) {
        startedBy_ = sound::currentActor();
        drawView();
        return;
    }
    begin(atMs);
}

void TTR808View::begin(double atMs) {
    startedBy_ = sound::currentActor();
    bool empty = true;
    for (int v = 0; v < kVoices && empty; ++v) if (eng_.countSteps(v)) empty = false;
    for (int s = 0; s < kSteps && empty; ++s) if (eng_.pattern().accent[s]) empty = false;
    if (empty) {
        eng_.loadPreset(kStartPreset);
        startPreset_ = kStartPreset;
    }
    warm(0);
    // atMs: start on that time of the clock (a score's bar line), if it has not gone by more than a step.
    const double now = nowMs();
    StepEvent ev = eng_.start(atMs >= 0 && atMs <= now && now - atMs < eng_.baseStepMs() ? atMs : now);
    if (sound::midi::clockOut()) sound::midi::send({0xFA}, ev.atMs, "tr808");
    publish("tr808_transport", transportBody("play"));
    fire(ev);
    warm(1);
    schedule();
    drawView();
}

void TTR808View::stop() {
    if (band::drumWaiting(this)) { band::drumGone(this); drawView(); }
    if (!eng_.playing()) return;
    eng_.stop();
    band::drumStopped(this);
    lit_.clear();
    if (sound::midi::clockOut()) sound::midi::send({0xFC}, std::max(nowMs(), midiLastMs_), "tr808");
    schedule();
    publish("tr808_transport", transportBody("stop"));
    drawView();
}

void TTR808View::setTempo(int bpm) {
    eng_.setTempo(bpm, nowMs());
    band::drumTempo(eng_.tempo());
    schedule();
    publish("tr808_transport", transportBody("tempo"));
}

// ── The panel ─────────────────────────────────────────────────────────────
// The machine's own face, in its own colours whatever the desk's theme: twelve columns of knobs over their name plates, a
// block of dials on the left and the sixteen buttons in red, orange, yellow and white. Wide windows get all of it, narrow
// ones the columns and the buttons. What the mouse can take hold of is written down as it is drawn (spots_).

namespace {

enum Spot { kKnob, kPlate, kStepButton, kGridStep, kStart, kTap, kMode, kFillDial, kTempo, kVolume, kVariation, kScale, kSwing, kSlot, kSound, kGridName };

const int kColumns = 12;
const int kColumnVoice[kColumns][2] = {{kAccentSel, -1}, {BD, -1}, {SD, -1}, {LT, LC}, {MT, MC}, {HT, HC}, {RS, CL}, {CP, MA}, {CB, -1}, {CY, -1}, {OH, -1}, {CH, -1}};
const char* const kFullName[kVoices + 1] = {"BassDrum", "SnareDrum", "Low Tom", "Mid Tom", "Hi Tom", "RimShot", "CowBell", "handClaP", "MAracas",
                                            "CLaves", "CYmbal", "OpenHihat", "Cls'dHihat", "LowConga", "MidConga", "HiConga", "ACcent"};
const int kStepInk[4] = {4, 6, 14, 15};          // the buttons, four at a time
const char* const kPointer[7] = {"↙", "←", "↖", "↑", "↗", "→", "↘"};

TColorAttr on(int ink, int paper) { return ww::egaAttr(ink, paper); }

const char* pointer(double v) { return kPointer[std::max(0, std::min(6, (int)std::lround(v * 6)))]; }

int columnOf(int voice) {
    for (int c = 0; c < kColumns; ++c)
        if (kColumnVoice[c][0] == voice || kColumnVoice[c][1] == voice) return c;
    return 0;
}

// The knob in a column's row (0 level, 1 tone or tuning, 2 decay or snappy), as the engine names it.
const char* knobIn(int voice, int row) {
    if (row == 0) return "level";
    if (row == 1) return voice == BD || voice == SD || voice == CY ? "tone" : (voice >= LT && voice <= HT) || voice >= LC ? (voice == kAccentSel ? nullptr : "tune") : nullptr;
    return voice == SD ? "snappy" : voice == BD || voice == CY || voice == OH ? "decay" : nullptr;
}

const char* knobLabel(const char* id, bool narrow) {
    switch (id[0]) { case 'l': return "LVL"; case 's': return narrow ? "SNP" : "SNAP"; case 'd': return "DEC"; }
    return id[1] == 'o' ? (narrow ? "TON" : "TONE") : narrow ? "TUN" : "TUNE";
}

}  // namespace

int TTR808View::shownVoice(int column) const { return kColumnVoice[column][kColumnVoice[column][1] >= 0 && second_[column] ? 1 : 0]; }

void TTR808View::choose(int voice) {
    eng_.select(voice);
    const int c = columnOf(voice);
    second_[c] = kColumnVoice[c][1] == voice;
}

int TTR808View::knobValue(int voice, const char* id) const {
    return voice == kAccentSel ? eng_.accentLevel() : eng_.getParam(voice, id);
}

void TTR808View::draw() {
    const int W = size.x, H = size.y;
    std::vector<TDrawBuffer> rows((size_t)std::max(0, H));
    spots_.clear();
    auto put = [&](int y, int x, const std::string& s, TColorAttr a) {
        if (y >= 0 && y < H && x >= 0 && x < W) rows[(size_t)y].moveStr((ushort)x, s, a, (ushort)(W - x));
    };
    auto fill = [&](int y, int x, int w, TColorAttr a) {
        if (y >= 0 && y < H && x < W && w > 0) rows[(size_t)y].moveChar((ushort)std::max(0, x), ' ', a, (ushort)std::min(w, W - std::max(0, x)));
    };
    auto spot = [&](int x, int y, int w, int h, int kind, int a = 0, int b = 0) { spots_.push_back({TRect(x, y, x + w, y + h), kind, a, b}); };

    const TColorAttr body = on(7, 0), dim = on(8, 0), words = on(15, 0), orange = on(6, 0), strip = on(0, 7), cream = on(0, 15);
    for (int y = 0; y < H; ++y) fill(y, 0, W, body);

    const bool full = W >= 78;
    const int panelW = full ? 78 : 56, left = std::max(0, (W - panelW) / 2);
    const int cw = full ? 5 : 4, chans = left + (full ? 17 : 4);
    const int bw = full ? 4 : 3, steps = left + (full ? 14 : 8);
    const bool playing = eng_.playing(), grid = grid_;
    const int stripH = H >= 13 ? 5 : 4, head = H >= 14 && !(grid && H < kVoices + 8) ? 2 : H >= 13 ? 1 : 0;
    const int room = H - stripH - head;
    const bool tall = !grid && room >= 14;
    const int knobH = tall ? 3 : 1, panelH = 3 * (knobH + 1) + 2;
    const bool both = !grid && room >= panelH + kVoices + 2;
    const bool help = room >= (grid ? kVoices + 2 : both ? panelH + kVoices + 3 : panelH + 2);
    const int foot = grid || both ? H - stripH - (help ? 1 : 0) : std::min(H - stripH, head + panelH + (room > panelH ? 1 : 0));

    // Maker's line.
    if (head) {
        // The face on the badge is whoever started it, the makers' three eyes otherwise. It keeps time: an eye shuts for
        // the bass drum, one for the snare or clap, one for the rest but the hat. The hollow eye never shuts.
        const bool wib = startedBy_ == "wib", wob = startedBy_ == "wob";
        bool shut[3] = {};
        for (int v : lit_) if (playing && v < kVoices && v != CH) shut[v == BD ? (wob ? 1 : 0) : v == SD || v == CP ? (wob ? 2 : 1) : 2] = true;
        std::string face = "༼つ";
        for (int i = 0; i < 3; ++i) face += std::string(i ? "‿" : "") + ((wib && i == 2) || (wob && i == 0) ? "⚆" : shut[i] ? "-" : "◕");
        face += "༽つ";
        if (startedBy_ == "scramble") face = lit_.empty() || !playing ? "/ᐠ｡ﻌ｡ᐟ\\" : "/ᐠ-ﻌ-ᐟ\\";
        put(0, left + 1, face, words);
        if (full) put(0, left + 14, "Rhythm Composer", orange);
        put(0, left + (full ? 31 : 14), "TR-808", on(14, 0));
        if (full) put(0, left + 39, eng_.pattern().name, words);
        if (full) put(0, left + 58, "Computer Controlled", body);
        else {
            char t[40];
            std::snprintf(t, sizeof t, "%3d BPM %s %s", eng_.tempo(), eng_.slotLabel().c_str(), mode_ == kPlayMode ? "PLAY" : "WRITE");
            put(0, left + 35, t, words);
            spot(left + 35, 0, 7, 1, kTempo);
            spot(left + 43, 0, 4, 1, kSlot);
            spot(left + 48, 0, 5, 1, kMode);
        }
        if (head > 1) { std::string l; for (int i = 0; i < panelW - 2; ++i) l += "─"; put(1, left + 1, l, dim); }
    }

    // A knob: a cap with a pointer, from seven o'clock round to five.
    auto knob = [&](int x, int y, double v, int cap, bool held, int w = 3) {
        const TColorAttr rim = on(held ? 15 : 7, 0), top = on(0, cap);
        if (knobH == 1) { put(y, x, "(", rim); put(y, x + 1, pointer(v), top); put(y, x + 2, ")", rim); return; }
        std::string bar;
        for (int i = 0; i < w - 2; ++i) bar += "─";
        put(y, x, "╭" + bar + "╮", rim);
        put(y + 1, x, "│", rim); fill(y + 1, x + 1, w - 2, top);
        // the mark leans to the side it points at
        const int turned = (int)std::lround(v * 6);
        put(y + 1, turned < 3 ? x + 1 : turned > 3 ? x + w - 2 : x + (w - 1) / 2, pointer(v), top); put(y + 1, x + w - 1, "│", rim);
        put(y + 2, x, "╰" + bar + "╯", rim);
    };

    if (!grid) {
        for (int c = 0; c < kColumns; ++c) {
            const int x = chans + c * cw, v = shownVoice(c), sel = eng_.selected();
            if (full) for (int y = 0; y < panelH; ++y) put(head + y, x - 1, "│", dim);
            for (int k = 0; k < 3; ++k) {
                const char* id = knobIn(v, k);
                if (!id) continue;
                const int y = head + k * (knobH + 1);
                const bool held = held_.on && held_.kind == kKnob && held_.a == v && held_.b == k;
                put(y, x, held ? std::to_string(knobValue(v, id)) : knobLabel(id, !full), held ? on(14, 0) : body);
                knob(x, y + 1, knobValue(v, id) / 100.0, k == 0 ? 14 : 15, held, cw - 1);
                spot(x, y, cw - 1, knobH + 1, kKnob, v, k);
            }
            for (int half = 0; half < 2; ++half) {
                const int name = kColumnVoice[c][1 - half];
                if (name < 0) continue;
                const int y = head + panelH - 2 + half;
                const bool out = name < kVoices && !eng_.shouldPlay(name), hit = playing && std::find(lit_.begin(), lit_.end(), name) != lit_.end();
                const std::string two = name == kAccentSel ? "AC" : voiceDef(name).shortLabel;
                const TColorAttr a = hit ? on(15, 4) : name == sel ? on(0, 14) : out ? on(7, 8) : name == v ? cream : on(0, 7);
                fill(y, x, cw - 1, a);
                put(y, x + (cw - 1 > 3 ? 1 : 0), two, a);
                spot(x, y, cw - 1, 1, kPlate, name);
            }
        }
        if (full) {
            const int x = left + 1, y = head;
            const std::string var = eng_.chain() ? "AB" : std::string(1, eng_.variation());
            const std::string rate = scaleLabel(eng_.scale()), fills = eng_.autoFill() ? "each " + std::to_string(eng_.autoFill()) : "tap";
            const double tempo = (eng_.tempo() - 35) / 265.0;
            auto word = [&](int yy, int xx, const std::string& s, TColorAttr a, int kind) { put(yy, xx, s, a); spot(xx, yy, std::max(3, cols(s)), 1, kind); };
            auto variation = [&](int yy) {
                put(yy, x, "VAR", body);
                int at = x + 4;
                for (const char* o : {"A", "AB", "B"}) { put(yy, at, o, var == o ? on(0, 14) : on(7, 8)); at += (int)std::strlen(o) + 1; }
                spot(x, yy, 11, 1, kVariation);
            };
            if (tall) {
                put(y, x, "MODE", body); put(y, x + 8, "FILL IN", body);
                knob(x, y + 1, mode_ == kPlayMode ? 0.67 : 0.33, 7, false, 5); spot(x, y, 6, 5, kMode);
                knob(x + 8, y + 1, eng_.autoFill() == 0 ? 0 : eng_.autoFill() == 2 ? .17 : eng_.autoFill() == 4 ? .33 : eng_.autoFill() == 8 ? .67 : 1, 7, false, 5);
                spot(x + 8, y, 7, 5, kFillDial);
                put(y + 4, x, mode_ == kPlayMode ? "PLAY" : "WRITE", on(14, 0)); put(y + 4, x + 8, fills, on(14, 0));
                put(y + 5, x, "TEMPO", body); put(y + 5, x + 8, "VOLUME", body);
                knob(x, y + 6, tempo, 15, held_.on && held_.kind == kTempo, 7); spot(x, y + 5, 7, 5, kTempo);
                knob(x + 8, y + 6, eng_.master() / 100.0, 7, held_.on && held_.kind == kVolume, 5); spot(x + 8, y + 5, 7, 5, kVolume);
                put(y + 9, x + 1, std::to_string(eng_.tempo()), on(14, 0)); put(y + 9, x + 8, std::to_string(eng_.master()), on(14, 0));
                variation(y + 10);
                put(y + 11, x, "SCALE", body); word(y + 11, x + 6, rate, on(14, 0), kScale);
                put(y + 12, x, "SWING", body); word(y + 12, x + 6, std::to_string(eng_.swing()), on(14, 0), kSwing);
                word(y + 13, x, eng_.slotLabel(), words, kSlot); word(y + 13, x + 6, audioEnabled() ? "♫ on" : "♫ off", audioEnabled() ? on(10, 0) : dim, kSound);
            } else {
                put(y, x, "MODE", body); word(y, x + 6, mode_ == kPlayMode ? "PLAY" : "WRITE", on(14, 0), kMode);
                put(y + 1, x, "TEMPO", body); knob(x + 6, y + 1, tempo, 15, false); put(y + 1, x + 10, std::to_string(eng_.tempo()), on(14, 0)); spot(x, y + 1, 14, 1, kTempo);
                variation(y + 2);
                put(y + 3, x, "SCALE", body); word(y + 3, x + 6, rate, on(14, 0), kScale);
                put(y + 4, x, "SWING", body); word(y + 4, x + 6, std::to_string(eng_.swing()), on(14, 0), kSwing);
                put(y + 5, x, "FILL", body); word(y + 5, x + 6, fills, on(14, 0), kFillDial);
                put(y + 6, x, "VOL", body); knob(x + 6, y + 6, eng_.master() / 100.0, 7, false); put(y + 6, x + 10, std::to_string(eng_.master()), on(14, 0)); spot(x, y + 6, 14, 1, kVolume);
                word(y + 7, x, eng_.slotLabel(), words, kSlot); word(y + 7, x + 6, audioEnabled() ? "♫ on" : "♫ off", audioEnabled() ? on(10, 0) : dim, kSound);
            }
        }
    }

    // The whole pattern, each step over its button.
    if (grid || both) {
        const int top = grid ? head : head + panelH + 1, rowsIn = std::max(1, foot - top);
        static const int order[kVoices + 1] = {kAccentSel, BD, SD, LT, LC, MT, MC, HT, HC, RS, CL, CP, MA, CB, CY, OH, CH};
        int at = 0;
        for (int i = 0; i <= kVoices; ++i) if (order[i] == eng_.selected()) at = i;
        const int first = std::max(0, std::min(kVoices + 1 - rowsIn, at - rowsIn / 2));
        for (int r = 0; r < rowsIn && first + r <= kVoices; ++r) {
            const int v = order[first + r], y = top + r;
            const bool sel = v == eng_.selected(), out = v < kVoices && !eng_.shouldPlay(v);
            const TColorAttr name = sel ? on(0, 14) : out ? dim : body;
            fill(y, left, steps - left - 1, name);
            put(y, left + 1, full ? kFullName[v] : v == kAccentSel ? "AC" : voiceDef(v).shortLabel, name);
            if (v < kVoices && eng_.isSoloed(v)) put(y, steps - 3, "S", name); else if (v < kVoices && eng_.isMuted(v)) put(y, steps - 3, "M", name);
            spot(left, y, steps - left - 1, 1, kGridName, v);
            for (int i = 0; i < kSteps; ++i) {
                const bool set = eng_.getStep(i, v), here = playing && i == eng_.step() && !eng_.filling(), edge = !playing && sel && i == cursor_;
                const TColorAttr a = on(here ? 15 : set ? kStepInk[i / 4] : edge ? 14 : 8, 0);
                std::string cell;
                for (int k = 0; k < bw - 1; ++k) cell += set ? (v == kAccentSel ? "▲" : "█") : here || edge ? "─" : "·";
                put(y, steps + i * bw, cell, a);
                spot(steps + i * bw, y, bw - 1, 1, kGridStep, v, i);
            }
        }
    }

    // The buttons.
    const int y = foot;
    for (int r = 0; r < stripH; ++r) fill(y + r, left, panelW, strip);
    const int sw = steps - left - 1;
    {
        const bool waits = band::drumWaiting(this);
        const TColorAttr a = playing ? on(0, 14) : waits ? on(0, 6) : cream;
        const int w = full ? 7 : sw - 1;
        put(y, left + 1, full ? "START" : "START", strip);
        for (int r = 0; r < 2; ++r) fill(y + 2 + r, left + 1, w, a);
        put(y + 1, left + 1, full ? "/STOP" : "/STOP", strip);
        put(y + 2, left + 1 + w / 2, playing ? "■" : waits ? "…" : "▶", a);
        spot(left + 1, y, w, 4, kStart);
        if (full) {
            const TColorAttr t = eng_.fillWaiting() || eng_.filling() ? on(15, 4) : cream;
            put(y + 1, left + 9, "TAP", strip);
            for (int r = 0; r < 2; ++r) fill(y + 2 + r, left + 9, 4, t);
            spot(left + 9, y + 1, 4, 3, kTap);
        }
    }
    for (int i = 0; i < kSteps; ++i) {
        const int x = steps + i * bw;
        const bool here = playing && i == eng_.step(), edge = !playing && mode_ == kWriteMode && i == cursor_;
        bool lamp;
        if (mode_ == kWriteMode) lamp = eng_.getStep(i);
        else {
            const int rhythm = (eng_.bank() == 'B' ? 8 : 0) + eng_.number() - 1, next = (eng_.cueBank() == 'B' ? 8 : 0) + eng_.cueNumber() - 1;
            lamp = i < 12 ? i == rhythm || (eng_.cued() && i == next && eng_.step() % 2 == 0) : i - 12 == eng_.fill() - 1 && (!eng_.filling() || eng_.step() % 2 == 0);
        }
        char n[8];
        std::snprintf(n, sizeof n, "%d", mode_ == kPlayMode && i >= 12 ? i - 11 : i + 1);
        put(y, x + (bw == 4 ? 1 : 0), n, edge ? on(15, 0) : strip);
        put(y + 1, x + (bw == 4 ? 1 : 0), "●", here ? on(lamp ? 12 : 15, 0) : on(lamp ? 12 : 8, 7));
        for (int r = 0; r < 2; ++r) fill(y + 2 + r, x, bw - 1, on(0, kStepInk[i / 4]));
        if (here) put(y + 3, x, bw == 4 ? "▔▔▔" : "▔▔", on(0, kStepInk[i / 4]));
        spot(x, y, bw - 1, 4, kStepButton, i);
    }
    if (stripH > 4) {
        put(y + 4, steps, bw == 4 ? "└─────────── BASIC RHYTHM 1 TO 12 ───────────┘" : "└────── BASIC RHYTHM 1 TO 12 ─────┘", strip);
        put(y + 4, steps + 12 * bw, bw == 4 ? "└ INTRO/FILL IN┘" : "└ FILL IN ─┘", strip);
    }
    if (help && y + stripH < H)
        put(y + stripH, left + 1, full ? "space start  t tap  1-0 drum  ←→ Enter step  ,. <> {} knobs  g grid  M mode" : "space t:tap 1-0:drum ←→ Enter:step ,.:level g:grid", dim);

    for (int r = 0; r < H; ++r) writeLine(0, r, W, 1, rows[(size_t)r]);
}

// ── Mouse ─────────────────────────────────────────────────────────────────

int TTR808View::spotAt(TPoint p) const {
    for (size_t i = 0; i < spots_.size(); ++i) if (spots_[i].r.contains(p)) return (int)i;
    return -1;
}

// Move what a knob stands at. Every knob, dial and switch of the panel turns through here.
void TTR808View::turn(int kind, int a, int b, int by) {
    const int way = by > 0 ? 1 : -1;
    switch (kind) {
        case kKnob:
            if (a == kAccentSel) eng_.setAccentLevel(eng_.accentLevel() + by);
            else if (const char* id = knobIn(a, b)) eng_.setParam(a, id, eng_.getParam(a, id) + by);
            tellKnob(a, a == kAccentSel ? "" : knobIn(a, b));
            break;
        case kTempo: setTempo(eng_.tempo() + (std::abs(by) >= 5 ? by / 5 * 2 : by)); break;
        case kVolume: eng_.setMaster(eng_.master() + by); break;
        case kSwing: eng_.setSwing(eng_.swing() + way); break;
        case kMode: setMode(mode_ == kPlayMode ? kWriteMode : kPlayMode); break;
        case kFillDial: {
            static const int at[] = {0, 2, 4, 8, 16};
            int i = 0;
            for (int k = 0; k < 5; ++k) if (at[k] == eng_.autoFill()) i = k;
            eng_.setAutoFill(at[(i + way + 5) % 5]);
            break;
        }
        case kVariation:
            if (eng_.chain()) { eng_.setChain(false); eng_.setSlot(0, 0, way > 0 ? 'B' : 'A'); }
            else if ((eng_.variation() == 'A') == (way > 0)) eng_.setChain(true);
            else eng_.setSlot(0, 0, eng_.variation() == 'A' ? 'B' : 'A');
            break;
        case kScale: eng_.setScale(eng_.scale() == Scale::S16 ? Scale::S32 : eng_.scale() == Scale::S32 ? Scale::T8 : Scale::S16); break;
        case kSlot: {
            const int n = ((eng_.bank() == 'B' ? 8 : 0) + eng_.number() - 1 + way + 16) % 16;
            eng_.cue(n >= 8 ? 'B' : 'A', n % 8 + 1);
            break;
        }
    }
}

void TTR808View::mouse(TEvent& ev) {
    const TPoint p = makeLocal(ev.mouse.where);
    if (ev.what == evMouseUp || (ev.what == evMouseMove && !(ev.mouse.buttons & mbLeftButton))) {
        // A knob let go is heard, so it can be set by ear with nothing playing.
        const bool was = held_.on, heard = was && held_.kind == kKnob && held_.moved && held_.a < kVoices;
        const int v = held_.a;
        held_.on = false;
        if (heard && !eng_.playing()) audition(v);
        if (was) { drawView(); clearEvent(ev); }
        return;
    }
    if (ev.what == evMouseMove) {
        if (!held_.on) return;
        if (held_.kind == kStepButton || held_.kind == kGridStep) {      // drag along the row: each step takes what the first one got
            const int i = spotAt(p);
            if (i >= 0 && spots_[(size_t)i].kind == held_.kind) {
                const auto& s = spots_[(size_t)i];
                if (held_.kind == kGridStep) eng_.setStep(s.b, held_.value, s.a);
                else eng_.setStep(s.a, held_.value);
            }
        } else {
            const int by = (p.x - held_.at.x) * 3 + (held_.at.y - p.y) * 8;      // right and up are more
            if (by) { turn(held_.kind, held_.a, held_.b, by); held_.at = p; held_.moved = true; }
        }
        drawView();
        clearEvent(ev);
        return;
    }
    const int i = spotAt(p);
    if (i < 0) { if (ev.what == evMouseDown) clearEvent(ev); return; }
    const Place s = spots_[(size_t)i];
    if (ev.what == evMouseWheel) {
        const int way = ev.mouse.wheel == mwUp || ev.mouse.wheel == mwRight ? 1 : -1;
        turn(s.kind, s.a, s.b, s.kind == kKnob || s.kind == kVolume || s.kind == kTempo ? way * 5 : way);
        if (s.kind == kKnob && s.a < kVoices && !eng_.playing()) audition(s.a);
    } else {
        const bool right = (ev.mouse.buttons & mbRightButton) != 0;
        held_ = {true, s.kind, s.a, s.b, p, false, false};
        switch (s.kind) {
            case kKnob:
                choose(s.a);
                if (ev.mouse.eventFlags & meDoubleClick) {       // back to where it left the factory
                    if (s.a == kAccentSel) eng_.setAccentLevel(80);
                    else if (const char* id = knobIn(s.a, s.b)) eng_.setParam(s.a, id, voiceDef(s.a).params[paramIndex(s.a, id)].def);
                    tellKnob(s.a, s.a == kAccentSel ? "" : knobIn(s.a, s.b));
                }
                break;
            case kTempo: case kVolume: break;
            case kPlate: case kGridName:
                held_.on = false;
                if (right && s.a < kVoices) eng_.toggleMute(s.a);
                else { choose(s.a); if (!eng_.playing()) audition(s.a); }
                break;
            case kStepButton:
                cursor_ = s.a;
                if (mode_ == kPlayMode) { held_.on = false; button(s.a); }
                else { eng_.toggleStep(s.a); held_.value = eng_.getStep(s.a); }
                break;
            case kGridStep:
                choose(s.a);
                cursor_ = s.b;
                eng_.toggleStep(s.b, s.a);
                held_.value = eng_.getStep(s.b, s.a);
                break;
            case kStart: held_.on = false; if (eng_.playing() || band::drumWaiting(this)) stop(); else play(); break;
            case kTap: held_.on = false; tap(); break;
            case kSound: held_.on = false; setAudioEnabled(!audioEnabled()); break;
            default: held_.on = false; turn(s.kind, s.a, s.b, right ? -1 : 1); break;
        }
    }
    drawView();
    clearEvent(ev);
}

void TTR808View::setMode(int mode) {
    // Coming to PLAY for the first time there are rhythms to play: the presets, on the buttons after the first.
    if (mode == kPlayMode && !stocked_) { stocked_ = true; eng_.factoryRhythms(); }
    mode_ = mode;
}

// A step button in PLAY: 1 to 12 choose the rhythm, which starts with the next bar; 13 to 16 the fill-in.
void TTR808View::button(int i) {
    if (i >= 12) eng_.setFill(i - 11);
    else eng_.cue(i >= 8 ? 'B' : 'A', i % 8 + 1);
}

// TAP: in PLAY a fill-in comes with the next bar. In WRITE the drum sounds under the finger, and with the pattern running
// the step nearest to it is written.
void TTR808View::tap() {
    if (mode_ == kPlayMode && eng_.playing()) { eng_.tapFill(); return; }
    const int step = eng_.nearestStep(nowMs());
    if (step >= 0 && !eng_.filling()) eng_.setStep(step, true);
    if (step < 0 || step == eng_.step()) audition(eng_.selected());
}

// A knob that moves goes out as a controller, as the TR-08's do.
void TTR808View::tellKnob(int v, const char* id) {
    const int cc = id ? ccOf(v, id) : -1;
    if (cc >= 0) sound::midi::send({0xB9, (uint8_t)cc, (uint8_t)std::lround(knobValue(v, id) * 1.27)}, nowMs(), "tr808");
}

void TTR808View::load(const std::string& name) {
    if (const PresetInfo* i = presetInfo(name)) setTempo(i->bpm);
}

// What came on the machine's MIDI channel. False: not for it.
bool TTR808View::midiIn(const std::vector<uint8_t>& b) {
    if (b.size() < 2 || (b[0] & 0x0F) != 9) return false;
    band::touched("tr808");
    const int kind = b[0] & 0xF0, n = b[1], val = b.size() > 2 ? b[2] : 0;
    const int pct = (int)std::lround(val / 1.27);
    if (kind == 0x90 || kind == 0x80) {
        const int v = noteVoice(n);
        if (v < 0) return false;
        if (kind == 0x80 || !val) return true;
        // A hit from outside: harder than 100 is an accent. With `record` on it is also written, at the nearest step.
        const int step = eng_.nearestStep(nowMs());
        if (record_ && step >= 0 && !eng_.filling()) {
            eng_.setStep(step, true, v);
            if (val > 100) eng_.setStep(step, true, kAccentSel);
        }
        if (!record_ || step < 0 || step == eng_.step()) audition(v, std::min(1.0, val / 100.0), val > 100);
        lit_ = {v};
    } else if (kind == 0xB0) {
        int v;
        std::string id;
        if (n == kCcAccent) eng_.setAccentLevel(pct);
        else if (n == kCcVolume) eng_.setMaster(pct);
        else if (n == kCcSwing) eng_.setSwing(pct);
        else if (n == kCcFill) { if (val >= 64) eng_.tapFill(); }
        else if (ccMeans(n, v, id)) eng_.setParam(shownVoice(columnOf(v)), id, pct);
        else return false;
    } else if (kind == 0xC0) {
        eng_.cue(n % 16 >= 8 ? 'B' : 'A', n % 8 + 1);
    } else return false;
    drawView();
    return true;
}

void TTR808View::audition(int v, double hard, bool accent) {
    if (v < 0 || v >= kVoices) return;
    const double at = nowMs();
    drum(v, eng_.pattern(), accent ? eng_.accentLevel() / 100.0 : 0, eng_.master() * hard, at, machine_);
    sound::Heard h;
    h.startMs = at + sound::leadMs();
    h.endMs = h.startMs + drumMs(v, knobsOf(v, eng_.pattern()));
    h.source = "tr808";
    TWindow* win = dynamic_cast<TWindow*>(owner);
    h.window = (win && sound::host().idOf) ? sound::host().idOf(win) : "";
    h.voice = voiceDef(v).id;
    h.level = 0.9 * eng_.getParam(v, "level") / 80.0 * eng_.master() / 100.0 * hard;
    h.accent = accent;
    h.who = sound::currentActor();
    if (h.level > 0) sound::ears().hear(h);
}

// ── Keyboard ──────────────────────────────────────────────────────────────

static int keyToSel(char c) {
    switch (c) {
        case '1': return BD; case '2': return SD; case '3': return LT; case '4': return MT;
        case '5': return HT; case '6': return RS; case '7': return CB; case '8': return CP;
        case '9': return MA; case '0': return CL; case '-': return CY; case '=': return OH;
        case '`': return kAccentSel;
    }
    return -1;
}

static int shiftDigitToPattern(char c) {
    const char* s = "!@#$%^&*";
    const char* p = std::strchr(s, c);
    return (p && c) ? (int)(p - s) + 1 : 0;
}

void TTR808View::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);

    if (ev.what == evBroadcast && ev.message.command == cmTimerExpired) {
        if (timer_ && ev.message.infoPtr == timer_) {
            onTimer();
            clearEvent(ev);
        }
        return;
    }
    if (ev.what & (evMouseDown | evMouseWheel | evKeyDown)) band::touched("tr808");
    if (ev.what & (evMouseDown | evMouseUp | evMouseMove | evMouseWheel)) { mouse(ev); return; }
    if (ev.what != evKeyDown) return;

    const ushort key = ev.keyDown.keyCode;
    const char ch = (char)ev.keyDown.charScan.charCode;
    const bool hasAlt = (ev.keyDown.controlKeyState & kbAltShift) != 0;
    if (hasAlt) return;  // Alt+key belongs to the menu bar
    bool handled = true;

    switch (key) {
        case kbEnter: if (mode_ == kPlayMode) button(cursor_); else eng_.toggleStep(cursor_); break;
        case kbLeft: cursor_ = (cursor_ - 1 + kSteps) % kSteps; break;
        case kbRight: cursor_ = (cursor_ + 1) % kSteps; break;
        case kbUp: case kbDown: {
            // along the panel, both drums of a shared column in turn
            const int way = key == kbDown ? 1 : -1;
            int c = columnOf(eng_.selected()), half = second_[c] ? 1 : 0;
            half += way;
            if (half < 0 || half > 1 || kColumnVoice[c][half] < 0) { c = (c + way + kColumns) % kColumns; half = way > 0 || kColumnVoice[c][1] < 0 ? 0 : 1; }
            choose(kColumnVoice[c][half]);
            break;
        }
        case kbBack: choose(CH); break;
        case kbCtrlC: eng_.copyPattern(); break;
        case kbCtrlV: eng_.pastePattern(); break;
        case kbEsc: {
            TEvent e;
            e.what = evCommand;
            e.message.command = cmClose;
            e.message.infoPtr = owner;
            putEvent(e);
            break;
        }
        case kbF1: eng_.setSlot(0, 1, 0); break;
        case kbF2: eng_.setSlot(0, 2, 0); break;
        case kbF3: eng_.setSlot(0, 3, 0); break;
        case kbF4: eng_.setSlot(0, 4, 0); break;
        case kbF5: eng_.setSlot(0, 5, 0); break;
        case kbF6: eng_.setSlot(0, 6, 0); break;
        case kbF7: eng_.setSlot(0, 7, 0); break;
        case kbF8: eng_.setSlot(0, 8, 0); break;
        default: handled = false;
    }

    if (!handled && ch) {
        handled = true;
        int s = keyToSel(ch);
        int pat = shiftDigitToPattern(ch);
        if (s >= 0) choose(s);
        else if (pat > 0) eng_.setSlot(0, pat, 0);
        else switch (ch) {
            case ' ': if (eng_.playing() || band::drumWaiting(this)) stop(); else play(); break;
            case 'a': setTempo(eng_.tempo() + 5); break;
            case 'z': setTempo(eng_.tempo() - 5); break;
            case 'A': setTempo(eng_.tempo() + 1); break;
            case 'Z': setTempo(eng_.tempo() - 1); break;
            case 'v': eng_.setChain(false); eng_.setSlot(0, 0, eng_.variation() == 'A' ? 'B' : 'A'); break;
            case 't': tap(); break;
            case 'g': grid_ = !grid_; break;
            case 'M': setMode(mode_ == kPlayMode ? kWriteMode : kPlayMode); break;
            case 'f': turn(kFillDial, 0, 0, 1); break;
            case ',': case '.': case '<': case '>': case '{': case '}': {
                const int row = ch == ',' || ch == '.' ? 0 : ch == '<' || ch == '>' ? 1 : 2;
                if (!knobIn(eng_.selected(), row)) break;
                turn(kKnob, eng_.selected(), row, ch == '.' || ch == '>' || ch == '}' ? 5 : -5);
                if (!eng_.playing()) audition(eng_.selected());
                break;
            }
            case 'b': eng_.setSlot(eng_.bank() == 'A' ? 'B' : 'A', 0, 0); break;
            case 'c': eng_.clearInstrument(); break;
            case 'C': eng_.clearPattern(); break;
            case 'r': eng_.randomize(); break;
            case 's': {
                Scale next = eng_.scale() == Scale::S16 ? Scale::S32
                           : eng_.scale() == Scale::S32 ? Scale::T8 : Scale::S16;
                eng_.setScale(next);
                break;
            }
            case 'w': {
                static const int sw[] = {50, 55, 60, 66, 75};
                int idx = 0;
                for (int i = 0; i < 5; ++i) if (sw[i] == eng_.swing()) idx = i;
                eng_.setSwing(sw[(idx + 1) % 5]);
                break;
            }
            case 'p': {
                const auto& names = presetNames();
                const std::string& name = names[presetIdx_ % names.size()];
                eng_.loadPreset(name);
                load(name);
                ++presetIdx_;
                break;
            }
            case 'x': if (eng_.selected() < kVoices) eng_.toggleMute(eng_.selected()); break;
            case 'o': if (eng_.selected() < kVoices) eng_.toggleSolo(eng_.selected()); break;
            case 'm': setAudioEnabled(!audioEnabled()); break;
            case 'q': {
                TEvent e;
                e.what = evCommand;
                e.message.command = cmClose;
                e.message.infoPtr = owner;
                putEvent(e);
                break;
            }
            default: handled = false;
        }
    }

    if (handled) {
        drawView();
        clearEvent(ev);
    }
}

// ── API ───────────────────────────────────────────────────────────────────

static std::string get(const std::map<std::string, std::string>& kv, const char* k,
                       const std::string& dflt = "") {
    auto it = kv.find(k);
    return it == kv.end() ? dflt : it->second;
}

static bool has(const std::map<std::string, std::string>& kv, const char* k) {
    auto it = kv.find(k);
    return it != kv.end() && !it->second.empty();
}

static bool truthy(const std::string& s) {
    return s == "1" || s == "true" || s == "on" || s == "yes";
}

std::string TTR808View::stateJson() const {
    std::ostringstream o;
    o << "{\"ok\":true"
      << ",\"transport\":\"" << (eng_.playing() ? "playing" : band::drumWaiting(this) ? "waiting for the bar" : "stopped") << "\""
      << ",\"step\":" << eng_.step()
      << ",\"tempo\":" << eng_.tempo()
      << ",\"bank\":\"" << eng_.bank() << "\",\"number\":" << eng_.number()
      << ",\"variation\":\"" << eng_.variation() << "\""
      << ",\"pattern\":\"" << eng_.slotLabel() << "\""
      << ",\"scale\":\"" << scaleId(eng_.scale()) << "\""
      << ",\"swing\":" << eng_.swing()
      << ",\"accent_level\":" << eng_.accentLevel() << ",\"master\":" << eng_.master()
      << ",\"last_step\":" << eng_.pattern().lastStep
      << ",\"selected\":\"" << (eng_.selected() == kAccentSel ? "accent" : voiceDef(eng_.selected()).id) << "\""
      << ",\"cursor\":" << cursor_
      << ",\"mode\":\"" << (mode_ == kPlayMode ? "play" : "write") << "\",\"chain\":" << (eng_.chain() ? "true" : "false")
      << ",\"fill\":" << eng_.fill() << ",\"auto_fill\":" << eng_.autoFill() << ",\"filling\":" << (eng_.filling() ? "true" : "false")
      << ",\"view\":\"" << (grid_ ? "grid" : "panel") << "\""
      << ",\"record\":" << (record_ ? "true" : "false")
      << ",\"rhythm_name\":\"" << eng_.pattern().name << "\""
      << ",\"start_preset\":\"" << startPreset_ << "\""
      << ",\"audio\":" << (audioEnabled() ? "true" : "false")
      << ",\"audio_available\":" << (playerAvailable() ? "true" : "false")
      << ",\"presets\":[";
    const auto& names = presetNames();
    for (size_t i = 0; i < names.size(); ++i) o << (i ? "," : "") << "\"" << names[i] << "\"";
    o << "],\"instruments\":[";
    for (int v = 0; v < kVoices; ++v) {
        const VoiceDef& d = voiceDef(v);
        std::string steps;
        for (int i = 0; i < kSteps; ++i) steps += eng_.pattern().steps[v][i] ? 'x' : '.';
        o << (v ? "," : "") << "{\"id\":\"" << d.id << "\",\"steps\":\"" << steps << "\""
          << ",\"muted\":" << (eng_.isMuted(v) ? "true" : "false")
          << ",\"soloed\":" << (eng_.isSoloed(v) ? "true" : "false") << ",\"params\":{";
        for (int i = 0; i < d.nParams; ++i)
            o << (i ? "," : "") << "\"" << d.params[i].id << "\":" << eng_.pattern().params[v][i];
        o << "}}";
    }
    std::string acc;
    for (int i = 0; i < kSteps; ++i) acc += eng_.pattern().accent[i] ? 'x' : '.';
    o << "],\"accent\":\"" << acc << "\"}";
    return o.str();
}

static int toInt(const std::string& s, int dflt) {
    if (s.empty()) return dflt;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    return (end && end != s.c_str()) ? (int)v : dflt;
}

std::string tr808Hit(const std::map<std::string, std::string>& kv) {
    const int v = voiceIndex(get(kv, "instrument"));
    if (v < 0 || v >= kVoices) {
        std::string all;
        for (int i = 0; i < kVoices; ++i) all += std::string(i ? " " : "") + voiceDef(i).id;
        return "err instrument is one of " + all;
    }
    const int level = std::max(0, std::min(100, toInt(get(kv, "level"), 80)));
    const double vol = 0.9 * level / 80.0, at = sound::clockMs();
    if (vol > 0) playDrum(v, {}, 0.62 * level / 80.0, 0, at);
    sound::Heard h;
    h.startMs = at + sound::leadMs();
    h.endMs = h.startMs + drumMs(v, {});
    h.source = "tr808";
    h.voice = voiceDef(v).id;
    h.level = vol;
    h.who = sound::currentActor();
    if (vol > 0) sound::ears().hear(h);
    return "{\"ok\":true,\"instrument\":\"" + std::string(voiceDef(v).id) + "\",\"level\":" + std::to_string(level) + "}";
}

std::string TTR808View::apiAction(const std::string& action,
                                  const std::map<std::string, std::string>& kv) {
    auto selArg = [&](const char* k, int dflt, bool& bad) {
        if (!has(kv, k)) return dflt;
        int s = voiceIndex(get(kv, k));
        if (s < 0) bad = true;
        return s;
    };
    bool bad = false;
    std::string err;
    if (!action.empty() && action != "state" && action != "get_state" && action != "open" && action != "presets" && action != "midi_map" && action != "view" && action != "cursor")
        band::touched("tr808");

    if (action.empty() || action == "state" || action == "get_state" || action == "open") {
        // open: the caller already has (or just made) the window
    } else if (action == "play" || action == "start") {
        play(has(kv, "at_ms") ? std::atof(get(kv, "at_ms").c_str()) : -1.0);
    } else if (action == "stop") {
        stop();
    } else if (action == "toggle") {
        if (eng_.playing() || band::drumWaiting(this)) stop(); else play();
    } else if (action == "tempo") {
        const char* key = has(kv, "bpm") ? "bpm" : has(kv, "value") ? "value" : "tempo";
        if (!has(kv, key)) return "err missing bpm";
        setTempo(toInt(get(kv, key), eng_.tempo()));
    } else if (action == "select") {
        int s = selArg("instrument", -1, bad);
        if (bad || s < 0) return "err unknown instrument";
        choose(s);
    } else if (action == "toggle_step" || action == "set_step") {
        if (!has(kv, "step")) return "err missing step";
        int step = toInt(get(kv, "step"), -1);
        if (step < 0 || step >= kSteps) return "err step out of range (0-15)";
        int s = selArg("instrument", -1, bad);
        if (bad) return "err unknown instrument";
        if (action == "toggle_step") eng_.toggleStep(step, s);
        else {
            if (!has(kv, "active")) return "err missing active";
            eng_.setStep(step, truthy(get(kv, "active")), s);
        }
    } else if (action == "set_param") {
        int s = selArg("instrument", -1, bad);
        if (bad || s < 0 || s >= kVoices) return "err unknown instrument";
        if (!eng_.setParam(s, get(kv, "param"), toInt(get(kv, "value"), 0)))
            return "err unknown param for that instrument";
        tellKnob(s, voiceDef(s).params[paramIndex(s, get(kv, "param"))].id);
    } else if (action == "load_preset" || action == "preset") {
        const std::string name = get(kv, "preset", get(kv, "name"));
        if (!eng_.loadPreset(name)) return "err unknown preset (action=presets lists them)";
        if (!truthy(get(kv, "keep_tempo"))) load(name);
    } else if (action == "presets") {
        std::ostringstream o;
        o << "{\"ok\":true,\"presets\":[";
        const auto& names = presetNames();
        for (size_t i = 0; i < names.size(); ++i) {
            o << (i ? "," : "") << "{\"name\":\"" << names[i] << "\"";
            if (const PresetInfo* p = presetInfo(names[i])) o << ",\"style\":\"" << p->style << "\",\"bpm\":" << p->bpm << ",\"from\":\"" << p->about << "\"";
            o << "}";
        }
        return o.str() + "]}";
    } else if (action == "midi_map") {
        // every knob's controller number and every drum's note, all on channel 10
        std::ostringstream o;
        o << "{\"ok\":true,\"channel\":10,\"notes\":{";
        for (int v = 0; v < kVoices; ++v) o << (v ? "," : "") << "\"" << voiceDef(v).id << "\":" << sound::midi::gmDrum(v);
        o << "},\"cc\":{\"accent\":" << kCcAccent << ",\"master\":" << kCcVolume << ",\"swing\":" << kCcSwing << ",\"fill\":" << kCcFill;
        for (int v = 0; v < kVoices; ++v)
            for (int i = 0; i < voiceDef(v).nParams; ++i) {
                const int cc = ccOf(v, voiceDef(v).params[i].id);
                if (cc >= 0) o << ",\"" << voiceDef(v).id << "." << voiceDef(v).params[i].id << "\":" << cc;
            }
        return o.str() + "},\"program_change\":\"0-15: rhythm A1-A8, B1-B8, with the next bar\"}";
    } else if (action == "record") {
        record_ = truthy(get(kv, "on", "1"));
    } else if (action == "clear") {
        if (truthy(get(kv, "all"))) eng_.clearPattern();
        else {
            int s = selArg("instrument", -1, bad);
            if (bad) return "err unknown instrument";
            eng_.clearInstrument(s);
        }
    } else if (action == "set_pattern") {
        std::string b = get(kv, "bank"), va = get(kv, "variation");
        const bool both = va == "AB" || va == "ab";
        if (!va.empty()) eng_.setChain(both);
        eng_.setSlot(b.empty() ? 0 : b[0], toInt(get(kv, "number"), 0), va.empty() || both ? 0 : va[0]);
    } else if (action == "mode") {
        const std::string m = get(kv, "value", get(kv, "mode"));
        if (m != "write" && m != "play") return "err mode is write|play";
        setMode(m == "play" ? kPlayMode : kWriteMode);
    } else if (action == "rhythm") {
        const int n = toInt(get(kv, "value", get(kv, "number")), 0);
        if (n < 1 || n > 12) return "err rhythm is 1-12";
        setMode(kPlayMode);
        button(n - 1);
    } else if (action == "fill") {
        // which= the fill-in, every= bars between them (0: only when tapped); neither: one now
        if (has(kv, "which")) eng_.setFill(toInt(get(kv, "which"), 1));
        if (has(kv, "every")) eng_.setAutoFill(toInt(get(kv, "every"), 0));
        if (!has(kv, "which") && !has(kv, "every")) eng_.tapFill();
    } else if (action == "tap") {
        tap();
    } else if (action == "view") {
        const std::string v = get(kv, "value", get(kv, "view"));
        if (v != "panel" && v != "grid") return "err view is panel|grid";
        grid_ = v == "grid";
    } else if (action == "swing") {
        eng_.setSwing(toInt(get(kv, "value", get(kv, "swing")), eng_.swing()));
    } else if (action == "scale") {
        Scale sc;
        if (!parseScale(get(kv, "value", get(kv, "scale")), sc)) return "err scale is 16th|32nd|8th-triplet";
        eng_.setScale(sc);
    } else if (action == "accent") {
        eng_.setAccentLevel(toInt(get(kv, "value", get(kv, "level")), eng_.accentLevel()));
        tellKnob(kAccentSel, "");
    } else if (action == "master") {
        eng_.setMaster(toInt(get(kv, "value", get(kv, "level")), eng_.master()));
    } else if (action == "last_step") {
        eng_.setLastStep(toInt(get(kv, "value", get(kv, "step")), eng_.pattern().lastStep));
    } else if (action == "mute" || action == "solo") {
        int s = selArg("instrument", -1, bad);
        if (bad || s < 0 || s >= kVoices) return "err unknown instrument";
        if (action == "mute") { if (!has(kv, "on") || truthy(get(kv, "on")) != eng_.isMuted(s)) eng_.toggleMute(s); }      // on=0|1, or the other way round
        else eng_.toggleSolo(s);
    } else if (action == "audio") {
        std::string on = get(kv, "on");
        setAudioEnabled(on.empty() ? !audioEnabled() : truthy(on));
    } else if (action == "random" || action == "randomize") {
        double d = has(kv, "density") ? std::atof(get(kv, "density").c_str()) : 0.3;
        eng_.randomize(d);
    } else if (action == "copy") {
        eng_.copyPattern();
    } else if (action == "paste") {
        if (!eng_.pastePattern()) return "err clipboard empty";
    } else if (action == "cursor") {
        int c = toInt(get(kv, "step"), cursor_);
        if (c < 0 || c >= kSteps) return "err step out of range (0-15)";
        cursor_ = c;
    } else if (action == "text") {
        err = textCommand(get(kv, "text"));
        if (!err.empty()) return err;
    } else {
        return "err action is play, stop, toggle, tempo, select, toggle_step, set_step, set_param, load_preset, clear, set_pattern, swing, scale, accent, master, last_step, mute, solo, audio, random, copy, paste, cursor, presets, midi_map, record, mode, rhythm, fill, tap, view, text or state";
    }
    drawView();
    return stateJson();
}

// The text grammar of the TS microapp's input handler ("tempo 140", "toggle bd 4", ...).
std::string TTR808View::textCommand(const std::string& line) {
    std::istringstream is(line);
    std::vector<std::string> t;
    for (std::string w; is >> w;) {
        for (auto& c : w) c = (char)std::tolower((unsigned char)c);
        t.push_back(w);
    }
    if (t.empty()) return "err empty text";
    std::map<std::string, std::string> kv;
    const std::string& c = t[0];
    auto run = [&](const char* action) {
        std::string r = apiAction(action, kv);
        return r.rfind("err", 0) == 0 ? r : std::string();
    };
    auto isNum = [](const std::string& s) {
        return !s.empty() && std::all_of(s.begin(), s.end(), [](char ch) { return std::isdigit((unsigned char)ch); });
    };
    if (c == "play" || c == "start" || c == "stop" || c == "toggle") {
        if (c != "toggle" || t.size() == 1) return run(c.c_str());
    }
    if (c == "toggle" && t.size() >= 2) {
        if (t.size() == 2 && isNum(t[1])) { kv["step"] = t[1]; return run("toggle_step"); }
        if (t.size() == 3) { kv["instrument"] = t[1]; kv["step"] = t[2]; return run("toggle_step"); }
    }
    if (c == "tempo" && t.size() == 2) { kv["bpm"] = t[1]; return run("tempo"); }
    if (c == "select" && t.size() == 2) { kv["instrument"] = t[1]; return run("select"); }
    if (c == "set" && t.size() == 4) {
        kv["instrument"] = t[1]; kv["step"] = t[2]; kv["active"] = (t[3] == "on") ? "1" : "0";
        return run("set_step");
    }
    if (c == "param" && t.size() == 4) {
        kv["instrument"] = t[1]; kv["param"] = t[2]; kv["value"] = t[3];
        return run("set_param");
    }
    if (c == "bank" && t.size() == 2) { kv["bank"] = t[1]; return run("set_pattern"); }
    if (c == "variation" && t.size() == 2) { kv["variation"] = t[1]; return run("set_pattern"); }
    if (c == "pattern" && t.size() == 2) { kv["number"] = t[1]; return run("set_pattern"); }
    if (c == "preset" && t.size() == 2) { kv["preset"] = t[1]; return run("load_preset"); }
    if (c == "clear") { if (t.size() == 2 && t[1] == "all") kv["all"] = "1"; return run("clear"); }
    if (c == "scale" && t.size() == 2) { kv["value"] = t[1]; return run("scale"); }
    if (c == "accent" && t.size() == 2) { kv["value"] = t[1]; return run("accent"); }
    if (c == "master" && t.size() == 2) { kv["value"] = t[1]; return run("master"); }
    if (c == "laststep" && t.size() == 2) { kv["value"] = t[1]; return run("last_step"); }
    if (c == "swing" && t.size() == 2) { kv["value"] = t[1]; return run("swing"); }
    if (c == "mute" && t.size() == 2) { kv["instrument"] = t[1]; return run("mute"); }
    if (c == "solo" && t.size() == 2) { kv["instrument"] = t[1]; return run("solo"); }
    if (c == "mute" && t.size() == 1) { kv["on"] = "0"; return run("audio"); }
    if (c == "unmute") { kv["on"] = "1"; return run("audio"); }
    if (c == "audio" && t.size() == 2 && t[1] == "toggle") return run("audio");
    if ((c == "mode" || c == "rhythm" || c == "view") && t.size() == 2) { kv["value"] = t[1]; return run(c.c_str()); }
    if (c == "tap") return run("tap");
    if (c == "fill") { if (t.size() == 2) kv["which"] = t[1]; return run("fill"); }
    if (c == "copy" || c == "paste") return run(c.c_str());
    if (c == "random" || c == "randomize") { if (t.size() == 2) kv["density"] = t[1]; return run("random"); }
    return "err unknown text command";
}

// ── Window ────────────────────────────────────────────────────────────────

TTR808Window::TTR808Window(const TRect& bounds)
    : TWindowInit(&TTR808Window::initFrame),
      TWindow(bounds, "TR-808 Rhythm Composer", wnNoNumber) {
    options |= ofTileable | ofFirstClick;      // the first click on a knob turns it, whichever window was in front
    TRect c = getExtent();
    c.grow(-1, -1);
    view_ = new TTR808View(c);
    insert(view_);
}

TWindow* createTR808Window(const TRect& bounds, const std::map<std::string, std::string>& kv) {
    auto* w = new TTR808Window(bounds);
    TTR808View* v = w->view();
    if (has(kv, "audio")) setAudioEnabled(truthy(get(kv, "audio")));
    if (has(kv, "preset") && v->engine().loadPreset(get(kv, "preset"))) v->load(get(kv, "preset"));
    if (has(kv, "tempo")) v->engine().setTempo(toInt(get(kv, "tempo"), 120), 0);
    return w;
}

std::string TTR808View::describeState() const {
    return std::string("TR-808 drum machine, ") + (eng_.playing() ? "playing at step " + std::to_string(eng_.step() + 1) : std::string("stopped")) +
           ", tempo " + std::to_string(eng_.tempo()) + " BPM, rhythm " + (eng_.pattern().name.empty() ? eng_.slotLabel() : eng_.pattern().name) + ", cursor on step " +
           std::to_string(cursor_ + 1);
}
