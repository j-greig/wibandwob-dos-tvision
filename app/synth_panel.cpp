#include "synth_panel.h"

#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TKeys
#include <tvision/tv.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "command_params.h"
#include "desk_clock.h"
#include "sound/ears.h"
#include "sound/midi.h"
#include "sound/sound_host.h"
#include "sound/stream.h"

using line::kRest;
using line::kSteps;
using line::kTie;

namespace {
const char* const kPointer[7] = {"↙", "←", "↖", "↑", "↗", "→", "↘"};
int64_t sampleAt(double ms) { return sound::sampleForClock(ms); }
bool yes(const std::string& s) { return s == "1" || s == "true" || s == "on" || s == "yes"; }
std::string quoted(const std::string& s) { return "\"" + sound::jsonEscape(s) + "\""; }
std::string number(double v) { char b[24]; std::snprintf(b, sizeof b, "%.4g", v); return b; }
}  // namespace

TSynthPanel::TSynthPanel(const TRect& r, const char* kind, const char* title, int channel, const std::vector<PanelKnob>& knobs)
    : TView(r), kind_(kind), title_(title), channel_(channel), knobs_(knobs), lines_((size_t)kSlots) {
    growMode = gfGrowHiX | gfGrowHiY;
    options |= ofSelectable | ofFirstClick;
    eventMask |= evBroadcast | evKeyDown | evMouseUp | evMouseMove | evMouseWheel;
    for (const auto& k : knobs_) value_.push_back(k.def);
}

TSynthPanel::~TSynthPanel() {
    band::leave(this);
    if (mover_) killTimer(mover_);
    if (off_) killTimer(off_);
}

void TSynthPanel::act() { who_ = sound::currentActor(); band::touched(kind_); }

// ── Playing ───────────────────────────────────────────────────────────────

void TSynthPanel::play(double atMs) {
    if (band::playing(this) || band::waiting(this)) return;
    act();
    bool empty = true;
    for (const auto& s : line().s) empty = empty && !line::sounds(s);
    if (empty && line().name.empty()) line() = ownLines()[(size_t)slot_ % ownLines().size()];
    pos_ = -1;
    slideNext_ = gateOpen_ = false;
    tempoSounds();
    band::join(this, atMs);
    drawView();
}

void TSynthPanel::stop() {
    if (!band::playing(this) && !band::waiting(this)) return;
    band::leave(this);
    const double now = sound::clockMs();
    hush(sampleAt(now));
    letGo(sampleAt(now));
    if (midiNote_ >= 0) sound::midi::send({(uint8_t)(0x80 | (channel_ - 1)), (uint8_t)midiNote_, 0}, now, kind_);
    midiNote_ = pos_ = -1;
    gateOpen_ = slideNext_ = false;
    shown_ = kRest;
    drawView();
}

void TSynthPanel::bandStep(int barStep, double atMs, double gapMs) {
    if (cued_ >= 0 && barStep == 0) { slot_ = cued_; cued_ = -1; pos_ = -1; }
    const line::Line& l = line();
    pos_ = (pos_ + 1) % std::max(1, l.last);
    const line::Step& s = l.s[pos_];
    const line::Step& after = l.s[(pos_ + 1) % std::max(1, l.last)];
    const uint8_t ch = (uint8_t)(channel_ - 1);
    const double close = atMs + gapMs * 0.55;
    if (line::sounds(s)) {
        const bool slid = slideNext_ && gateOpen_;
        const int midi = std::max(0, std::min(127, 36 + s.note));
        if (audio_) strike(sampleAt(atMs), 36 + s.note, s.accent, slid);
        // Out: a slide is two notes that overlap, an accent a hard one, as sequencers write them for a TB-303.
        sound::midi::send({(uint8_t)(0x90 | ch), (uint8_t)midi, (uint8_t)(s.accent ? 120 : 84)}, atMs, kind_);
        if (midiNote_ >= 0) sound::midi::send({(uint8_t)(0x80 | ch), (uint8_t)midiNote_, 0}, slid ? atMs + 6 : atMs, kind_);
        midiNote_ = midi;
        gateOpen_ = true;
        shown_ = s.note;
        slideNext_ = s.slide;
        int held = 1;
        while (held < kSteps && l.s[(pos_ + held) % std::max(1, l.last)].note == kTie) ++held;
        hear(atMs, s.note, s.accent, gapMs * (held - 0.45), pos_);
    } else if (s.note == kRest && gateOpen_) {
        letGo(sampleAt(atMs));
        gateOpen_ = false;
        shown_ = kRest;
    }
    if (gateOpen_ && after.note != kTie && !(slideNext_ && line::sounds(after))) {
        letGo(sampleAt(close));
        if (midiNote_ >= 0) sound::midi::send({(uint8_t)(0x80 | ch), (uint8_t)midiNote_, 0}, close, kind_);
        midiNote_ = -1;
        gateOpen_ = false;
    }
    drawView();
}

void TSynthPanel::hear(double atMs, int note, bool accent, double ms, int step) {
    if (value_.empty()) return;
    sound::Heard h;
    h.startMs = atMs + sound::leadMs();
    h.durMs = ms;
    h.endMs = h.startMs + ms;
    h.source = "synth";
    h.voice = kind_;
    h.patch = title_;
    TWindow* win = dynamic_cast<TWindow*>(owner);
    h.window = win && sound::host().idOf ? sound::host().idOf(win) : "";
    h.midi = 36 + note;
    h.step = step;
    h.level = accent ? 0.9 : 0.6;
    h.accent = accent;
    h.tempo = band::tempo();
    h.who = who_;
    sound::ears().hear(h);
}

// A note from a hand: a key, a click, a command, a keyboard.
void TSynthPanel::playLive(int note, bool accent, bool slide, double ms) {
    act();
    const double now = sound::clockMs();
    if (off_) { killTimer(off_); off_ = nullptr; }
    if (audio_) strike(sampleAt(now), 36 + note, accent, slide);
    if (ms > 0) letGo(sampleAt(now + ms));
    hear(now, note, accent, ms > 0 ? ms : 400, -1);
    shown_ = note;
    if (ms > 0 && !sounding()) off_ = setTimer((uint)ms + 40, -1);
    if (record_ && sounding() && pos_ >= 0) {
        line::Step& s = line().s[pos_];
        s.note = note; s.accent = accent; s.slide = false;
    }
}

// A knob to where it is put, heard at once and told to whatever listens on MIDI.
void TSynthPanel::setKnob(int i, double v, bool send) {
    if (i < 0 || i >= (int)knobs_.size()) return;
    v = std::max(0.0, std::min(100.0, v));
    value_[(size_t)i] = v;
    knobSounds(i, v / 100);
    if (send) tell(knobs_[(size_t)i].cc, (int)std::lround(v * 1.27));
}

void TSynthPanel::tell(int cc, int value) {
    if (cc >= 0) sound::midi::send({(uint8_t)(0xB0 | (channel_ - 1)), (uint8_t)cc, (uint8_t)std::max(0, std::min(127, value))}, sound::clockMs(), kind_);
}

// Knobs on their way somewhere (set ... over=ms).
void TSynthPanel::glide() {
    const double now = sound::clockMs();
    for (const auto& m : moves_) setKnob(m.knob, now >= m.t1 ? m.to : m.from + (m.to - m.from) * (now - m.t0) / (m.t1 - m.t0));
    moves_.erase(std::remove_if(moves_.begin(), moves_.end(), [&](const Move& m) { return now >= m.t1; }), moves_.end());
    if (moves_.empty() && mover_) { killTimer(mover_); mover_ = nullptr; }
    drawView();
}

bool TSynthPanel::midiIn(const std::vector<uint8_t>& b) {
    if (b.size() < 2 || (b[0] & 0x0F) != channel_ - 1) return false;
    const int kind = b[0] & 0xF0, n = b[1], val = b.size() > 2 ? b[2] : 0;
    if (kind == 0x90 || kind == 0x80) {
        const int note = n - 36;
        if (note < line::kLow || note > line::kHigh + 24) return false;
        const bool legato = !down_.empty();
        down_.erase(std::remove(down_.begin(), down_.end(), n), down_.end());
        if (kind == 0x90 && val) {                    // a key while another is down slides; a hard one is an accent
            down_.push_back(n);
            playLive(note, val > 100, legato, 0);
        } else if (down_.empty()) {
            letGo(sampleAt(sound::clockMs()));
            if (!sounding()) shown_ = kRest;
        } else playLive(down_.back() - 36, false, true, 0);
    } else if (kind == 0xB0) {
        int i = -1;
        for (size_t k = 0; k < knobs_.size(); ++k) if (knobs_[k].cc == n) i = (int)k;
        if (i >= 0) setKnob(i, val / 1.27, false);
        else if (!moreController(n, val)) return false;
        act();
    } else if (kind == 0xC0) {
        if (sounding()) cued_ = n % kSlots; else slot_ = n % kSlots;
    } else return false;
    drawView();
    return true;
}

// ── Drawing ───────────────────────────────────────────────────────────────

void TSynthPanel::put(int y, int x, const std::string& s, TColorAttr a) {
    if (y >= 0 && y < (int)rows_.size() && x >= 0 && x < size.x) rows_[(size_t)y].moveStr((ushort)x, s, a, (ushort)(size.x - x));
}

void TSynthPanel::fill(int y, int x, int w, TColorAttr a) {
    if (x < 0) { w += x; x = 0; }
    if (y >= 0 && y < (int)rows_.size() && x < size.x && w > 0) rows_[(size_t)y].moveChar((ushort)x, ' ', a, (ushort)std::min(w, size.x - x));
}

void TSynthPanel::knob3(int x, int y, int i, TColorAttr words, int cap, int paper) {
    const bool held = held_.on && held_.kind == kKnob && held_.a == i;
    const double v = value_[(size_t)i];
    const std::string label = held ? std::to_string((int)std::lround(v)) : knobs_[(size_t)i].label;
    put(y, x + std::max(0, (5 - (int)label.size()) / 2), label, held ? on(paper == 7 ? 4 : 14, paper) : words);
    const TColorAttr rim = on(held ? (paper == 7 ? 4 : 14) : paper == 7 ? 8 : 7, paper), top = on(cap == 0 || cap == 4 || cap == 1 ? 15 : 0, cap);
    put(y + 1, x, "╭───╮", rim);
    put(y + 2, x, "│", rim); fill(y + 2, x + 1, 3, top); put(y + 2, x + 4, "│", rim);
    const int turned = (int)std::lround(v / 100 * 6);
    put(y + 2, x + (turned < 3 ? 1 : turned > 3 ? 3 : 2), kPointer[turned], top);
    put(y + 3, x, "╰───╯", rim);
    spot(x, y, 6, 4, kKnob, i);
}

void TSynthPanel::knob1(int x, int y, int i, TColorAttr words, int cap, int paper) {
    const bool held = held_.on && held_.kind == kKnob && held_.a == i;
    const double v = value_[(size_t)i];
    put(y, x, held ? std::to_string((int)std::lround(v)) : knobs_[(size_t)i].label, held ? on(14, paper) : words);
    put(y + 1, x, "(", on(held ? 14 : 7, paper));
    put(y + 1, x + 1, std::string(kPointer[(int)std::lround(v / 100 * 6)]), on(cap == 0 || cap == 4 || cap == 1 ? 15 : 0, cap));
    put(y + 1, x + 2, ")", on(held ? 14 : 7, paper));
    spot(x, y, 5, 2, kKnob, i);
}

std::string TSynthPanel::badge() const {
    const bool wib = who_ == "wib", wob = who_ == "wob", low = sounding() && shown_ > kTie && pos_ % 2 == 0;
    const int acc = pos_ >= 0 && sounding() && line().s[pos_].accent;
    if (who_ == "scramble") return low ? "/ᐠ-ﻌ-ᐟ\\" : "/ᐠ｡ﻌ｡ᐟ\\";
    std::string f = "༼つ";
    for (int i = 0; i < 3; ++i) {
        const bool hollow = (wib && i == 2) || (wob && i == 0);
        const bool shut = sounding() && shown_ != kRest && (acc || (i == ((shown_ % 12 + 12) % 12) % 3));
        f += std::string(i ? "‿" : "") + (hollow ? "⚆" : shut ? "-" : "◕");
    }
    return f + "༽つ";
}

void TSynthPanel::draw() {
    std::vector<TDrawBuffer>((size_t)std::max(0, size.y)).swap(rows_);        // made in place: a copied TDrawBuffer shares its cells
    spots_.clear();
    face(size.x, size.y);
    for (int y = 0; y < size.y; ++y) writeLine(0, (short)y, size.x, 1, rows_[(size_t)y]);
}

// ── Hands ─────────────────────────────────────────────────────────────────

int TSynthPanel::spotAt(TPoint p) const {
    for (size_t i = spots_.size(); i-- > 0;) if (spots_[i].r.contains(p)) return (int)i;
    return -1;
}

void TSynthPanel::handleEvent(TEvent& ev) {
    TView::handleEvent(ev);
    if (ev.what == evBroadcast && ev.message.command == cmTimerExpired) {
        if (mover_ && ev.message.infoPtr == mover_) { glide(); clearEvent(ev); }
        else if (off_ && ev.message.infoPtr == off_) { off_ = nullptr; if (!sounding()) { shown_ = kRest; drawView(); } clearEvent(ev); }
        else if (band::expired(ev.message.infoPtr)) clearEvent(ev);
        return;
    }
    if (ev.what & (evMouseDown | evMouseUp | evMouseMove | evMouseWheel)) { mouse(ev); return; }
    if (ev.what == evKeyDown && keys(ev)) { drawView(); clearEvent(ev); }
}

void TSynthPanel::mouse(TEvent& ev) {
    const TPoint p = makeLocal(ev.mouse.where);
    if (ev.what == evMouseUp || (ev.what == evMouseMove && !(ev.mouse.buttons & mbLeftButton))) {
        if (!held_.on) return;
        const bool key = held_.kind == kKey;
        held_.on = false;
        if (key) { letGo(sampleAt(sound::clockMs())); if (!sounding()) shown_ = kRest; }
        drawView();
        clearEvent(ev);
        return;
    }
    const int i = spotAt(p);
    if (ev.what == evMouseMove) {
        if (!held_.on) return;
        if (held_.kind == kKnob || held_.kind == kTempo) {
            const int by = (p.x - held_.at.x) * 2 + (held_.at.y - p.y) * 6;      // right and up are more
            if (by) {
                if (held_.kind == kTempo) band::setTempo(band::tempo() + (by > 0 ? std::max(1, by / 3) : std::min(-1, by / 3)));
                else setKnob(held_.a, value_[(size_t)held_.a] + by);
                held_.at = p;
            }
        } else if (i >= 0) {
            const Place s = spots_[(size_t)i];
            if (held_.kind == kKey && s.kind == kKey && s.a != held_.a) { held_.a = s.a; playLive(s.a, false, true, 0); }      // across the keys: a slide
            else if (s.kind == held_.kind && s.a != held_.a && line::sounds(line().s[s.a])) {
                if (s.kind == kAccentAt) line().s[s.a].accent = held_.value;
                if (s.kind == kSlideAt) line().s[s.a].slide = held_.value;
            } else if (held_.kind == kNote && s.kind == kNote && s.a != held_.a) { line().s[s.a].note = s.b; held_.a = s.a; }
        }
        drawView();
        clearEvent(ev);
        return;
    }
    if (i < 0) { if (ev.what == evMouseDown) clearEvent(ev); return; }
    const Place s = spots_[(size_t)i];
    act();
    if (ev.what == evMouseWheel) {
        const int way = ev.mouse.wheel == mwUp || ev.mouse.wheel == mwRight ? 1 : -1;
        if (s.kind == kKnob) setKnob(s.a, value_[(size_t)s.a] + way * 4);
        else if (s.kind == kTempo) band::setTempo(band::tempo() + way * 2);
        else if (s.kind == kSlot) { slot_ = (slot_ + way + kSlots) % kSlots; }
        else if (s.kind == kStepAt || s.kind == kNote || s.kind == kOctaveAt) {
            line::Step& st = line().s[s.a];
            const int by = s.kind == kOctaveAt ? 12 : 1;
            if (line::sounds(st)) st.note = std::max(line::kLow, std::min(line::kHigh, st.note + way * by));
        } else moreClick(s.kind, s.a, s.b, way < 0);
    } else {
        const bool right = (ev.mouse.buttons & mbRightButton) != 0;
        held_ = {true, s.kind, s.a, s.b, p, false};
        line::Step* st = s.kind >= kNote && s.kind <= kOctaveAt ? &line().s[s.a] : nullptr;
        if (st) cursor_ = s.a;
        switch (s.kind) {
            case kKnob: if (ev.mouse.eventFlags & meDoubleClick) setKnob(s.a, knobs_[(size_t)s.a].def); break;
            case kStart: held_.on = false; if (sounding() || band::waiting(this)) stop(); else play(); break;
            case kTempo: break;
            case kSlot: held_.on = false; { const int to = (slot_ + (right ? -1 : 1) + kSlots) % kSlots; if (sounding()) cued_ = to; else slot_ = to; } break;
            case kSound: held_.on = false; audio_ = !audio_; if (!audio_) letGo(sampleAt(sound::clockMs())); break;
            case kNote:
                if (st->note == s.b) *st = {};
                else { st->note = s.b; if (!sounding()) playLive(s.b, st->accent, false, 160); }
                break;
            case kStepAt:
                if (right) *st = {};
                else if (line::sounds(*st)) st->note = kTie;
                else if (st->note == kTie) st->note = kRest;
                else st->note = 0;
                if (line::sounds(*st) && !sounding()) playLive(st->note, false, false, 160);
                break;
            case kAccentAt: if (line::sounds(*st)) held_.value = st->accent = !st->accent; break;
            case kSlideAt: if (line::sounds(*st)) held_.value = st->slide = !st->slide; break;
            case kOctaveAt: if (line::sounds(*st)) st->note = st->note >= 12 ? st->note - 24 : st->note + 12; break;
            case kKey: playLive(s.a, right, false, 0); break;
            case kMidi: held_.on = false; sound::midi::connect(false); break;      // in a browser: asks for the person's keyboard
            default: held_.on = false; moreClick(s.kind, s.a, s.b, right); break;
        }
    }
    drawView();
    clearEvent(ev);
}

// A piano key while it is stopped writes the note at the cursor and moves on; while it plays it is played over the line.
void TSynthPanel::write(int note) {
    if (sounding()) { playLive(note, false, false, 220); return; }
    line().s[cursor_].note = note;
    playLive(note, line().s[cursor_].accent, false, 200);
    cursor_ = (cursor_ + 1) % kSteps;
}

bool TSynthPanel::keys(TEvent& ev) {
    const ushort key = ev.keyDown.keyCode;
    const char ch = (char)ev.keyDown.charScan.charCode;
    if (ev.keyDown.controlKeyState & kbAltShift) return false;
    line::Step& s = line().s[cursor_];
    auto close = [&] {
        TEvent e;
        e.what = evCommand;
        e.message.command = cmClose;
        e.message.infoPtr = owner;
        putEvent(e);
    };
    switch (key) {
        case kbLeft: cursor_ = (cursor_ + kSteps - 1) % kSteps; return true;
        case kbRight: cursor_ = (cursor_ + 1) % kSteps; return true;
        case kbUp: case kbDown:
            if (line::sounds(s)) s.note = std::max(line::kLow, std::min(line::kHigh, s.note + (key == kbUp ? 1 : -1)));
            else s.note = 0;
            if (!sounding()) playLive(s.note, s.accent, false, 160);
            return true;
        case kbBack: case kbDel: s = {}; return true;
        case kbEsc: close(); return true;
        default: break;
    }
    if (!ch) return false;
    act();
    static const std::string piano = "zsxdcvgbhnjm,";
    const size_t k = piano.find(ch);
    if (k != std::string::npos) { write((int)k); return true; }
    switch (ch) {
        case ' ': if (sounding() || band::waiting(this)) stop(); else play(); return true;
        case 'a': if (line::sounds(s)) s.accent = !s.accent; return true;
        case 'l': if (line::sounds(s)) s.slide = !s.slide; return true;
        case 'o': if (line::sounds(s)) s.note = s.note >= 12 ? s.note - 24 : s.note + 12; return true;
        case 'r': s = {}; cursor_ = (cursor_ + 1) % kSteps; return true;
        case 't': s = {}; s.note = kTie; cursor_ = (cursor_ + 1) % kSteps; return true;
        case 'y': line() = line::random((unsigned)(ww::dice() % 9000 + 1)); return true;
        case 'p': { const int to = (slot_ + 1) % kSlots; if (sounding()) cued_ = to; else slot_ = to; return true; }
        case 'C': line() = {}; return true;
        case '+': case '=': band::setTempo(band::tempo() + 1); return true;
        case '-': band::setTempo(band::tempo() - 1); return true;
        case 'q': close(); return true;
        default: return moreKey(ch);
    }
}

// ── Commands ──────────────────────────────────────────────────────────────

std::string TSynthPanel::stateJson() const {
    std::ostringstream o;
    o << "{\"ok\":true,\"transport\":\"" << (sounding() ? "playing" : band::waiting(this) ? "waiting for the bar" : "stopped") << "\",\"step\":" << pos_
      << ",\"tempo\":" << band::tempo() << ",\"slot\":\"" << slotLabel(slot_) << "\",\"name\":" << quoted(line().name) << ",\"pattern\":" << quoted(line::text(line()))
      << ",\"who\":" << quoted(who_) << ",\"cursor\":" << cursor_ << ",\"audio\":" << (audio_ ? "true" : "false") << ",\"record\":" << (record_ ? "true" : "false") << ",\"knobs\":{";
    for (size_t i = 0; i < knobs_.size(); ++i) o << (i ? "," : "") << "\"" << knobs_[i].id << "\":" << number(value_[i]);
    o << "}" << moreState() << "}";
    return o.str();
}

TSynthPanel::KV TSynthPanel::kept() const {
    KV kv;
    for (size_t i = 0; i < knobs_.size(); ++i) if (std::fabs(value_[i] - knobs_[i].def) > 0.5) kv[knobs_[i].id] = number(value_[i]);
    if (line::text(line()).find_first_not_of(". ") != std::string::npos) { kv["pattern"] = line::text(line()); if (!line().name.empty()) kv["name"] = line().name; }
    moreKept(kv);
    return kv;
}

std::string TSynthPanel::describeState() const {
    return std::string(title_) + (sounding() ? ", playing step " + std::to_string(pos_ + 1) : std::string(", stopped")) + ", tempo " + std::to_string(band::tempo()) + " BPM, pattern " +
           slotLabel(slot_) + (line().name.empty() ? "" : " \"" + line().name + "\"") + ": " + line::text(line());
}

std::string TSynthPanel::apiAction(const std::string& action, const KV& kv) {
    const Params p(kv);
    auto knobNamed = [&](const std::string& id) { for (size_t i = 0; i < knobs_.size(); ++i) if (id == knobs_[i].id) return (int)i; return -1; };
    auto slotNamed = [&](const std::string& s) {
        if (s.size() == 2 && (std::toupper(s[0]) == 'A' || std::toupper(s[0]) == 'B') && s[1] >= '1' && s[1] <= '8') return (std::toupper(s[0]) == 'B' ? 8 : 0) + s[1] - '1';
        return -1;
    };
    auto own = [&](const std::string& name) { for (const auto& l : ownLines()) if (l.name == name) return &l; return (const line::Line*)nullptr; };
    // Knobs by name on any action: cutoff=80, with over= to turn them slowly.
    const double over = p.num("over", 0);
    auto turn = [&](int i, double v) {
        moves_.erase(std::remove_if(moves_.begin(), moves_.end(), [&](const Move& m) { return m.knob == i; }), moves_.end());
        if (over <= 0) { setKnob(i, v); return; }
        const double now = sound::clockMs();
        moves_.push_back({i, value_[(size_t)i], std::max(0.0, std::min(100.0, v)), now, now + over});
        if (!mover_) mover_ = setTimer(40, 40);
    };
    int turned = 0;
    for (size_t i = 0; i < knobs_.size(); ++i) if (p.has(knobs_[i].id)) { turn((int)i, std::atof(p.str(knobs_[i].id).c_str())); ++turned; }

    if (p.has("slot")) {
        const int s = slotNamed(p.str("slot"));
        if (s < 0) return "err slot is A1 to A8 or B1 to B8";
        if (sounding() && !p.on("now")) cued_ = s; else slot_ = s;
    }
    if (p.has("pattern")) {
        const std::string words = p.str("pattern");
        const int s = action == "open" || action == "play" || action == "pattern" ? slotNamed(words) : -1;
        const std::string wrong = s >= 0 ? (slot_ = s, "") : line::parse(words, lines_[(size_t)(cued_ >= 0 ? cued_ : slot_)]);
        if (!wrong.empty()) return "err " + wrong;
        if (s < 0) lines_[(size_t)(cued_ >= 0 ? cued_ : slot_)].name = p.str("name");
        turned = 1;
    }
    if (p.has("preset")) {
        const line::Line* l = own(p.str("preset"));
        if (!l) return "err unknown preset (action=presets lists them)";
        line() = *l;
        turned = 1;
    }
    if (p.has("tempo") || (action == "tempo" && (p.has("bpm") || p.has("value")))) {
        const int bpm = p.num("tempo", p.num("bpm", p.num("value")));
        if (bpm < 35 || bpm > 300) return "err tempo is 35-300";
        band::setTempo(bpm);
    }
    if (p.has("audio")) { audio_ = p.on("audio"); if (!audio_) letGo(sampleAt(sound::clockMs())); }

    bool known = true;
    std::string answer = more(action, kv, known);
    if (known) {
        if (!answer.empty()) { drawView(); return answer; }
        act();
    } else if (action == "open" || action == "state" || action.empty()) {
    } else if (action == "play" || action == "start") play();
    else if (action == "stop") { stop(); band::touched(kind_); }
    else if (action == "toggle") { if (sounding() || band::waiting(this)) stop(); else play(); }
    else if (action == "tempo") {}
    else if (action == "set") {
        if (p.has("knob")) {
            const int i = knobNamed(p.str("knob"));
            if (i < 0 || !p.has("value")) { std::string all; for (const auto& k : knobs_) all += std::string(all.empty() ? "" : " ") + k.id; return "err knob is one of " + all + ", value is 0-100"; }
            turn(i, std::atof(p.str("value").c_str()));
        } else if (!turned) return "err set takes knobs by name, 0-100: cutoff=80 resonance=70 [over=ms to turn them slowly]";
        act();
    } else if (action == "note") {
        int note = 0;
        if (!line::readNote(p.str("note"), note)) return "err note is C to B with ' up and , down, or a MIDI number";
        playLive(note, p.on("accent"), p.on("slide"), std::max(20, std::min(20000, p.num("ms", 250))));
    } else if (action == "off") letGo(sampleAt(sound::clockMs()));
    else if (action == "pattern" || action == "slot") { if (!p.has("pattern") && !p.has("slot")) return "err pattern=\"C C' . Eb!\" (a note, ' up , down ! accent ~ slide - hold . rest) or slot=A1"; act(); }
    else if (action == "step") {
        const int i = p.num("step", -1);
        if (i < 0 || i >= kSteps) return "err step is 0-15";
        line::Step& s = line().s[i];
        if (p.has("note")) {
            const std::string n = p.str("note");
            if (n == "." || n == "rest") s = {};
            else if (n == "-" || n == "tie") { s = {}; s.note = kTie; }
            else if (!line::readNote(n, s.note)) return "err note is C to B with ' up and , down, rest or tie";
        }
        if (p.has("accent")) s.accent = p.on("accent");
        if (p.has("slide")) s.slide = p.on("slide");
        act();
    } else if (action == "length") line().last = std::max(1, std::min(kSteps, p.num("value", kSteps)));
    else if (action == "transpose") {
        for (auto& s : line().s) if (line::sounds(s)) s.note = std::max(line::kLow, std::min(line::kHigh, s.note + p.num("by")));
        act();
    } else if (action == "random") {
        line() = line::random((unsigned)(p.has("seed") ? p.num("seed") : (int)(ww::dice() % 9000 + 1)));
        act();
    } else if (action == "clear") line() = {};
    else if (action == "preset") { if (!p.has("preset")) return "err preset= (action=presets lists them)"; act(); }
    else if (action == "presets") {
        std::string all;
        for (const auto& l : ownLines()) all += std::string(all.empty() ? "" : ",") + "{\"name\":" + quoted(l.name) + ",\"pattern\":" + quoted(line::text(l)) + "}";
        return "{\"ok\":true,\"presets\":[" + all + "]}";
    } else if (action == "record") record_ = p.on("on", true);
    else if (action == "audio") { if (!p.has("audio")) audio_ = p.on("on", !audio_); }
    else if (action == "midi_map") {
        std::string all;
        for (const auto& k : knobs_) if (k.cc >= 0) all += std::string(all.empty() ? "" : ",") + "\"" + k.id + "\":" + std::to_string(k.cc);
        return "{\"ok\":true,\"channel\":" + std::to_string(channel_) + ",\"notes\":\"36 is the low C; a note over another slides, over 100 is an accent\",\"cc\":{" + all + "}" + moreMidi() +
               ",\"program_change\":\"0-15: pattern A1-A8, B1-B8, with the next bar\"}";
    } else if (action == "help") {
        std::string all;
        for (const auto& k : knobs_) all += std::string(all.empty() ? "" : ",") + "\"" + k.id + "\":" + quoted(k.about);
        return "{\"ok\":true,\"knobs\":{" + all + "}}";
    } else return "err action is play, stop, toggle, tempo, set, note, off, pattern, slot, step, length, transpose, random, clear, preset, presets, record, audio, midi_map, help" + actions() + " or state";
    drawView();
    return stateJson();
}

// ── The windows of a kind ─────────────────────────────────────────────────

std::vector<TSynthWindow2*> synthPanels(const std::string& kind) {
    std::vector<TSynthWindow2*> out;
    if (TDeskTop* d = TProgram::deskTop)
        if (TView* v = d->first()) do {
            auto* w = dynamic_cast<TSynthWindow2*>(v);
            if (w && w->panel && (kind.empty() || w->panel->bandName() == kind)) out.push_back(w);
            v = v->next;
        } while (v != d->first());
    return out;
}

std::string synthPanelCommand(TWwdosApp& app, const std::string& kind, TWindow* (*open)(TWwdosApp&, const std::map<std::string, std::string>&), const std::map<std::string, std::string>& kv) {
    const Params p(kv);
    const std::string action = p.str("action", "state"), id = p.str("id");
    if (p.on("all")) {                                // the band's: whatever is open
        for (auto* w : synthPanels(kind)) if (action == "play") w->panel->play(); else w->panel->stop();
        return "ok";
    }
    TSynthWindow2* w = nullptr;
    if (!id.empty() && id != "auto") {
        w = dynamic_cast<TSynthWindow2*>(ww::deskFind(app, id));
        if (!w || !w->panel || w->panel->bandName() != kind) return "err no " + kind + " window " + id;
    } else {
        const auto all = synthPanels(kind);
        if (!all.empty()) w = all[0];
        else if (action == "stop" || action == "off" || action == "state") return "err no " + kind + " window (action=open opens one)";
        else w = dynamic_cast<TSynthWindow2*>(open(app, {}));
        if (!w) return "err " + kind + " did not open";
    }
    const std::string r = w->panel->apiAction(action, kv);
    return r.rfind("err", 0) == 0 ? r : "{\"id\":\"" + ww::deskIdOf(app, w) + "\"," + r.substr(1);
}

TSynthWindow2* synthPanelMidi(const std::vector<uint8_t>& bytes) {
    for (auto* w : synthPanels("")) if (w->panel->midiIn(bytes)) return w;
    return nullptr;
}
