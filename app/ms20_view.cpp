// The MS-20 in a window: its black panel of knobs, the patch panel with its cables, a line of steps under it, and the signal
// processor, which our voices, Scramble, the drums or the TB-303 can be plugged into. Every knob, switch and socket is
// worked by mouse, command and MIDI (channel 3). The sound is ms20_voice.h; the rest synth_panel.h.
#define Uses_TProgram
#define Uses_TDeskTop
#include "sound/midi.h"
#include "synth_panel.h"

#include <cmath>
#include <cstring>
#include <mutex>
#include <sstream>
#include <thread>

#include "command_params.h"
#include "desk_clock.h"
#include "ms20_voice.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "sound/voice.h"
#include "tuiforge_grid.h"

using line::kSteps;
using line::kTie;
using namespace ms20;

namespace {

using KV = std::map<std::string, std::string>;

const std::vector<PanelKnob> kKnobList = {
    {"vco1_width", "PW", 14, 0, "how thin oscillator 1's pulse is"},
    {"vco2_pitch", "PIT", 15, 50, "oscillator 2 against 1, an octave either way"},
    {"portamento", "PORT", 5, 0, "how slowly one note becomes the next"},
    {"tune", "TUNE", 104, 50, "both oscillators, an octave either way"},
    {"vco1_level", "LEV1", 20, 80, "oscillator 1 in the mix"},
    {"vco2_level", "LEV2", 21, 60, "oscillator 2 in the mix"},
    {"hpf_cutoff", "CUT", 22, 0, "takes away what is below this"},
    {"hpf_peak", "PEAK", 23, 20, "the high-pass screams"},
    {"hpf_mg", "MG", 24, 0, "the modulation generator on the high-pass"},
    {"hpf_eg2", "EG2", 25, 0, "envelope 2 on the high-pass"},
    {"lpf_cutoff", "CUT", 74, 45, "takes away what is above this"},
    {"lpf_peak", "PEAK", 71, 55, "the low-pass screams"},
    {"lpf_mg", "MG", 26, 0, "the modulation generator on the low-pass"},
    {"lpf_eg2", "EG2", 27, 55, "envelope 2 on the low-pass"},
    {"pitch_mg", "MG", 28, 0, "vibrato, and past it"},
    {"pitch_eg1", "EG1", 29, 0, "envelope 1 on the pitch"},
    {"mg_wave", "WAVE", 30, 50, "the modulation generator's shape: ramp, triangle, saw"},
    {"mg_rate", "RATE", 76, 45, "how fast it goes"},
    {"eg1_delay", "DLY", 102, 0, "envelope 1 waits"},
    {"eg1_attack", "ATK", 103, 10, "envelope 1 rises"},
    {"eg1_release", "REL", 105, 40, "envelope 1 falls"},
    {"eg2_hold", "HOLD", 106, 0, "envelope 2 stays up after the key"},
    {"eg2_attack", "ATK", 73, 5, "envelope 2 rises"},
    {"eg2_decay", "DEC", 75, 50, "envelope 2 falls to its sustain"},
    {"eg2_sustain", "SUS", 79, 50, "where it stays while the key is down"},
    {"eg2_release", "REL", 72, 35, "how it goes when the key is let go"},
    {"in_level", "LEV", 107, 60, "the signal processor's input"},
    {"in_low", "LOW", 108, 20, "takes away its lows"},
    {"in_high", "HIGH", 109, 55, "takes away its highs"},
    {"in_cv", "CV", 110, 50, "how far the heard pitch moves the oscillators: 50 follows it note for note"},
    {"in_threshold", "THRS", 111, 30, "how loud it must be to fire the trigger"},
    {"volume", "VOL", 7, 70, "how loud"},
};

struct SwitchDef { const char* id; int cc; std::vector<const char*> at; std::vector<const char*> words; };
const std::vector<SwitchDef> kSwitchList = {
    {"vco1_wave", 112, {"TRI", "SAW", "PLS", "NOI"}, {"triangle", "saw", "pulse", "noise"}},
    {"vco1_scale", 113, {"32'", "16'", " 8'", " 4'"}, {"32", "16", "8", "4"}},
    {"vco2_wave", 114, {"SAW", "SQR", "PLS", "RNG"}, {"saw", "square", "pulse", "ring"}},
    {"vco2_scale", 115, {"16'", " 8'", " 4'", " 2'"}, {"16", "8", "4", "2"}},
    {"input", 116, {"IN  ", "808 ", "303 "}, {"in", "tr808", "tb303"}},
};
const int kStart_[5] = {1, 1, 0, 1, 0};

struct Socket { const char* id; const char* label; const char* about; };
const Socket kFrom[kOuts] = {
    {"key.cv", "KEY CV", "the note that is played"}, {"key.trig", "KEY TRIG", "a key is down"}, {"eg1", "EG1", "envelope 1"}, {"eg2", "EG2", "envelope 2"},
    {"mg", "MG ∿", "the modulation generator"}, {"mg.pulse", "MG ∩", "its pulse"}, {"noise", "NOISE", "white noise"}, {"held", "S&H", "sample and hold"},
    {"in.pitch", "IN PITCH", "the pitch the signal processor hears"}, {"in.env", "IN ENV", "how loud it is"}, {"in.trig", "IN TRIG", "it is louder than the threshold"}, {"in.sound", "IN SOUND", "the sound itself"}};
const Socket kInto[kIns] = {
    {"vco.cv", "VCO CV", "both oscillators, in place of the keys"}, {"pitch", "PITCH", "added to the pitch"}, {"vco2.cv", "VCO2", "oscillator 2 alone"}, {"width", "WIDTH", "the pulse width"},
    {"hpf", "HPF", "the high-pass"}, {"lpf", "LPF", "the low-pass"}, {"vca", "VCA", "loudness, in place of envelope 2"}, {"audio", "AUDIO", "a sound through the filters"},
    {"trig", "TRIG", "starts the envelopes"}, {"held.in", "S&H IN", "what is sampled"}, {"held.clock", "S&H CLK", "when"}};
const int kCable[8] = {12, 14, 10, 11, 13, 9, 15, 6};

int outNamed(const std::string& s) { for (int i = 0; i < kOuts; ++i) if (s == kFrom[i].id) return i; return -1; }
int inNamed(const std::string& s) { for (int i = 0; i < kIns; ++i) if (s == kInto[i].id) return i; return -1; }

struct Patch { const char* name; const char* about; const char* set; const char* cables; const char* line; };
// Our own sounds. set: knobs and switches that differ from how it opens.
const std::vector<Patch>& patches() {
    static const std::vector<Patch> all = {
        {"warm spot", "a round bass", "vco1_scale=8 vco2_scale=4 hpf_cutoff=16 lpf_cutoff=40 lpf_peak=28", "", "C . . C, . C . . Eb . . C . . Bb, ."},
        {"purr", "a bass line whose filter Scramble works by purring",
         "in_level=80 in_low=0 in_high=35 in_threshold=12 hpf_cutoff=18 hpf_peak=10 lpf_cutoff=42 lpf_peak=34 lpf_eg2=36 eg2_decay=44 eg2_sustain=45 eg2_release=24 vco1_scale=8 vco2_scale=4 vco2_pitch=51 vco2_level=45",
         "in.sound>lpf", "C . . C . . Eb . C . C~ G . Bb, - ."},
        {"copycat", "whatever is plugged in, it sings the same tune a beat behind its own good sense",
         "in_level=85 in_low=30 in_high=48 in_threshold=18 portamento=22 vco1_scale=8 vco2_scale=8 vco2_wave=square vco2_pitch=50 vco2_level=40 hpf_cutoff=20 lpf_cutoff=56 lpf_peak=32 lpf_eg2=24 eg2_attack=12 eg2_sustain=85 eg2_release=30",
         "in.pitch>vco.cv in.trig>trig in.env>lpf", ". . . . . . . . . . . . . . . ."},
        {"kettle news", "both filters sing", "hpf_cutoff=40 hpf_peak=52 lpf_cutoff=50 lpf_peak=58 lpf_eg2=42 eg2_decay=62 eg2_sustain=20 vco1_wave=saw vco2_wave=ring", "", "C' . . C'! . . Eb' . C' . . Bb! . . C' ."},
        {"the right note", "one note, for a long time", "vco1_wave=pulse vco1_width=30 vco1_scale=4 vco2_scale=4 vco2_pitch=52 vco1_level=52 vco2_level=45 hpf_cutoff=24 lpf_cutoff=40 lpf_peak=34 lpf_mg=34 mg_rate=22 eg2_attack=45 eg2_release=70 eg2_sustain=90", "", "G - - - - - - - - - - - - - - ."},
        {"someone at the door", "knocks", "vco1_wave=noise vco1_level=55 vco2_wave=ring pitch_eg1=45 eg1_release=20 lpf_cutoff=44 lpf_peak=46 eg2_decay=26 eg2_sustain=0 eg2_release=22", "", "C . . C . . C . . . . . C! C . ."},
        {"mice", "sample and hold on the low-pass", "vco1_scale=4 vco2_scale=2 vco1_level=60 lpf_cutoff=48 lpf_peak=52 lpf_eg2=12 mg_rate=72 eg2_decay=30 eg2_sustain=15", "held>lpf mg.pulse>held.clock", "C' . Eb' G' . C' . Bb Eb' . C'' . G' . Bb' ."},
        {"weather", "wind round the castle", "vco1_wave=noise vco2_level=0 hpf_cutoff=34 hpf_peak=36 hpf_mg=36 lpf_cutoff=44 lpf_peak=58 lpf_mg=46 mg_rate=12 eg2_attack=60 eg2_release=80 eg2_sustain=100", "", "C - - - - - - - - - - - - - - -"},
        {"talking drum", "the TR-808 through its filters", "input=tr808 in_level=70 in_low=0 in_high=90 vco1_level=0 vco2_level=0 lpf_cutoff=46 lpf_peak=52 lpf_mg=42 mg_rate=48 hpf_cutoff=22 hpf_peak=30", "in.sound>audio key.trig>trig", "C - - - - - - - - - - - - - - -"},
    };
    return all;
}

const std::vector<line::Line>& lines() {
    static const std::vector<line::Line> all = [] {
        std::vector<line::Line> out;
        for (const auto& p : patches()) { line::Line l; line::parse(p.line, l); l.name = p.name; out.push_back(l); }
        return out;
    }();
    return all;
}

struct Spoken { std::mutex mu; bool done = false; sound::Pcm pcm; std::string wrong; };

class M20View : public TSynthPanel {
public:
    explicit M20View(const TRect& r) : TSynthPanel(r, "ms20", "MS-20", 3, kKnobList), voice_(std::make_shared<Voice>()) {
        for (int i = 0; i < kSwitches; ++i) sw_[i] = kStart_[i];
        for (int& f : from_) f = -1;
        lines_[0] = lines()[0];
        everything();
        sound::mixer().addLive(voice_);
    }
    ~M20View() override {
        sound::mixer().dropLive(voice_);
        if (look_) killTimer(look_);
    }
    void handleEvent(TEvent& ev) override {
        if (ev.what == evBroadcast && ev.message.command == cmTimerExpired && look_ && ev.message.infoPtr == look_) { listen(); clearEvent(ev); return; }
        TSynthPanel::handleEvent(ev);
    }

protected:
    void knobSounds(int i, double v) override { voice_->knob(now(), i, v); }
    void strike(int64_t at, double midi, bool accent, bool slide) override { voice_->note(at, midi, accent, slide); }
    void letGo(int64_t at) override { voice_->off(at); }
    void hush(int64_t from) override { voice_->forget(from); everything(); }
    const std::vector<line::Line>& ownLines() const override { return lines(); }

    std::string moreState() const override {
        std::ostringstream o;
        o << ",\"patch\":\"" << patch_ << "\",\"switches\":{";
        for (int i = 0; i < kSwitches; ++i) o << (i ? "," : "") << "\"" << kSwitchList[(size_t)i].id << "\":\"" << kSwitchList[(size_t)i].words[(size_t)sw_[i]] << "\"";
        o << "},\"cables\":[";
        bool any = false;
        for (int i = 0; i < kIns; ++i) if (from_[i] >= 0) { o << (any ? "," : "") << "\"" << kFrom[from_[i]].id << ">" << kInto[i].id << "\""; any = true; }
        o << "],\"input\":{\"hears\":\"" << sound::jsonEscape(hears_) << "\",\"level\":" << std::lround(voice_->seenLevel.load() * 100) << ",\"trigger\":" << (voice_->seenTrig.load() ? "true" : "false")
          << ",\"midi\":" << std::lround(voice_->seenPitch.load()) << "}";
        return o.str();
    }
    std::string moreMidi() const override {
        std::string s = ",\"switch_cc\":{";
        for (int i = 0; i < kSwitches; ++i) s += std::string(i ? "," : "") + "\"" + kSwitchList[(size_t)i].id + "\":" + std::to_string(kSwitchList[(size_t)i].cc);
        return s + "}";
    }
    void moreKept(KV& kv) const override {
        for (int i = 0; i < kSwitches; ++i) if (sw_[i] != kStart_[i]) kv[kSwitchList[(size_t)i].id] = kSwitchList[(size_t)i].words[(size_t)sw_[i]];
        std::string c;
        for (int i = 0; i < kIns; ++i) if (from_[i] >= 0) c += std::string(c.empty() ? "" : " ") + kFrom[from_[i]].id + ">" + kInto[i].id;
        if (!c.empty()) kv["cables"] = c;
    }
    std::string actions() const override { return ", patch, patches, plug, unplug, sockets, cat, hear, quiet"; }

    std::string more(const std::string& action, const KV& kv, bool& known) override {
        const Params p(kv);
        known = true;
        if (p.has("patch")) {
            const std::string e = load(p.str("patch"), !p.on("keep_line"));
            if (!e.empty()) return e;
        }
        for (int i = 0; i < kSwitches; ++i)
            if (p.has(kSwitchList[(size_t)i].id)) {
                const std::string e = turn(i, p.str(kSwitchList[(size_t)i].id));
                if (!e.empty()) return e;
            }
        if (p.has("cables")) { for (int& f : from_) f = -1; const std::string e = cables(p.str("cables")); if (!e.empty()) return e; }
        if (action == "patch") return p.has("patch") ? "" : "err patch= (action=patches lists them)";
        if (action == "patches") {
            std::string all;
            for (const auto& x : patches()) all += std::string(all.empty() ? "" : ",") + "{\"name\":\"" + x.name + "\",\"about\":\"" + x.about + "\",\"cables\":\"" + x.cables + "\"}";
            return "{\"ok\":true,\"patches\":[" + all + "]}";
        }
        if (action == "sockets") {
            std::string a, b;
            for (const auto& s : kFrom) a += std::string(a.empty() ? "" : ",") + "\"" + s.id + "\":\"" + s.about + "\"";
            for (const auto& s : kInto) b += std::string(b.empty() ? "" : ",") + "\"" + s.id + "\":\"" + s.about + "\"";
            return "{\"ok\":true,\"from\":{" + a + "},\"to\":{" + b + "}}";
        }
        if (action == "plug") {
            const int f = outNamed(p.str("from")), t = inNamed(p.str("to"));
            if (f < 0 || t < 0) return "err plug from= to= (action=sockets lists them)";
            plug(t, f);
            return "";
        }
        if (action == "unplug") {
            if (!p.has("to")) { for (int i = 0; i < kIns; ++i) plug(i, -1); return ""; }
            const int t = inNamed(p.str("to"));
            if (t < 0) return "err unplug to= (action=sockets lists them), or nothing for every cable";
            plug(t, -1);
            return "";
        }
        if (action == "cat") {
            const std::string s = p.str("sound", "purr");
            if (s != "purr" && s != "mrrp" && s != "meow") return "err sound is purr|mrrp|meow";
            voice_->hear(now(), cat(s.c_str(), (unsigned)p.num("seed", (int)(ww::dice() % 9999))), p.on("round", s == "purr"), p.num("level", 100) / 100.0);
            hears_ = "Scramble, " + s;
            watch();
            return "";
        }
        if (action == "hear") {
            const std::string words = p.str("words"), who = p.str("who", "wib");
            if (words.empty() || words.size() > 300) return "err hear words=\"...\" (up to 300 letters) who=wib|wob: said into the socket, heard only through the patch";
            if (who != "wib" && who != "wob") return "err who is wib|wob";
            speak(words, who);
            return "";
        }
        if (action == "quiet") { voice_->deaf(now()); hears_.clear(); return ""; }
        known = false;
        return "";
    }

    bool moreController(int cc, int v) override {
        for (int i = 0; i < kSwitches; ++i)
            if (kSwitchList[(size_t)i].cc == cc) { set(i, std::min((int)kSwitchList[(size_t)i].at.size() - 1, v * (int)kSwitchList[(size_t)i].at.size() / 128)); return true; }
        return false;
    }
    bool moreKey(char c) override {
        if (c == 'k') { voice_->hear(now(), cat("purr", ww::dice() % 9999), true, 1); hears_ = "Scramble, purr"; watch(); return true; }
        if (c == 'e') { voice_->hear(now(), cat("meow", ww::dice() % 9999), false, 1); hears_ = "Scramble, meow"; watch(); return true; }
        if (c == 'w') { size_t i = 0; while (i < patches().size() && patch_ != patches()[i].name) ++i; load(patches()[(i + 1) % patches().size()].name, true); return true; }
        return false;
    }
    enum { kSwitchAt = kOwn, kOutAt, kInAt, kCat };
    bool moreClick(int kind, int a, int, bool right) override {
        const int n = kind == kSwitchAt ? (int)kSwitchList[(size_t)a].at.size() : 0;
        if (kind == kSwitchAt) set(a, (sw_[a] + (right ? n - 1 : 1)) % n);
        else if (kind == kOutAt) lead_ = lead_ == a ? -1 : a;                       // a cable end in the hand
        else if (kind == kInAt) { if (lead_ >= 0) { plug(a, lead_); lead_ = -1; } else { lead_ = from_[a]; plug(a, -1); } }
        else if (kind == kCat) moreKey(right ? 'e' : 'k');
        return true;
    }

    void face(int W, int H) override {
        const TColorAttr body = on(7, 0), dim = on(8, 0), words = on(15, 0), title = on(3, 0);
        for (int y = 0; y < H; ++y) fill(y, 0, W, body);
        const int left = std::max(0, (W - 78) / 2);
        put(0, left + 1, badge(), words);
        put(0, left + 15, "MS-20", on(15, 0));
        put(0, left + 22, "Monophonic Synthesizer", dim);
        put(0, left + 48, patch_, on(14, 0));
        auto heading = [&](int y, int x, int w, const char* s) {
            std::string l = std::string(s) + " ";
            for (int i = (int)l.size(); i < w; ++i) l += "─";
            put(y, x, l, dim);
            put(y, x, s, title);
        };
        auto dials = [&](int y, int x, std::vector<int> ks, int cap = 7) { for (int k : ks) { knob1(x, y, k, body, cap, 0); x += 5; } };
        auto dial = [&](int y, int x, int s, const char* label) {
            put(y, x, label, body);
            put(y + 1, x, kSwitchList[(size_t)s].at[(size_t)sw_[s]], on(0, 3));
            spot(x, y, 4, 2, kSwitchAt, s);
        };
        const int L = left + 1;
        heading(1, L, 14, "VCO 1"); dial(2, L, WAVE1, "WAVE"); dials(2, L + 5, {PW1}); dial(2, L + 10, OCT1, "FT");
        heading(1, L + 15, 14, "VCO 2"); dial(2, L + 15, WAVE2, "WAVE"); dials(2, L + 20, {PITCH2}); dial(2, L + 25, OCT2, "FT");
        heading(1, L + 30, 20, "MIXER"); dials(2, L + 30, {LEVEL1, LEVEL2, GLIDE, TUNE});
        heading(4, L, 19, "HIGH PASS"); dials(5, L, {HCUT, HPEAK, HMG, HEG}, 11);
        heading(4, L + 20, 19, "LOW PASS"); dials(5, L + 20, {LCUT, LPEAK, LMG, LEG}, 12);
        heading(4, L + 40, 10, "PITCH"); dials(5, L + 40, {PMG, PEG});
        heading(7, L, 9, "MG"); dials(8, L, {MGSHAPE, MGRATE});
        heading(7, L + 10, 14, "EG 1"); dials(8, L + 10, {DELAY1, ATTACK1, RELEASE1});
        heading(7, L + 25, 25, "EG 2"); dials(8, L + 25, {HOLD2, ATTACK2, DECAY2, SUSTAIN2, RELEASE2});
        heading(10, L, 39, "SIGNAL PROCESSOR"); dial(11, L, INPUT, "PLUG"); dials(11, L + 5, {INLEVEL, INLOW, INHIGH, INCV, INTHRESH}, 14);
        {   // what it hears
            const double lev = std::min(1.0, voice_->seenLevel.load() * 2.2);
            std::string bar;
            for (int i = 0; i < 6; ++i) bar += lev * 6 > i ? "▮" : "▯";
            put(11, L + 31, bar, on(voice_->seenTrig.load() ? 12 : 2, 0));
            const int m = (int)std::lround(voice_->seenPitch.load());
            put(12, L + 31, m > 0 ? line::noteWord(((m % 12) + 12) % 12) + std::to_string(m / 12 - 1) : hears_.rfind("Scramble", 0) == 0 ? "ᓚ ᗢ" : "", on(14, 0));
            spot(L + 31, 11, 7, 2, kCat);
        }
        heading(10, L + 40, 10, "OUT"); dials(11, L + 40, {VOLUME}, 15);
        {
            const double lev = std::min(1.0, (double)voice_->seenOut.load() * 1.8);
            for (int i = 0; i < 4; ++i) put(12, L + 45 + i, lev * 4 > i ? "▮" : "▯", on(i == 3 ? 12 : 10, 0));
        }
        cablesDrawn(left + 52);

        // The strip, the steps and the keys.
        const bool plays = sounding(), waits = band::waiting(this);
        int y = 14;
        fill(y, left, 78, on(0, 7));
        put(y, L, plays ? " ■ STOP  " : waits ? " … ON BAR" : " ▶ RUN   ", plays ? on(0, 14) : waits ? on(0, 6) : on(0, 15));
        spot(L, y, 9, 1, kStart);
        put(y, L + 12, "TEMPO " + std::to_string(band::tempo()), on(0, 7)); spot(L + 12, y, 10, 1, kTempo);
        put(y, L + 25, "PATTERN " + std::string(1, slot_ < 8 ? 'A' : 'B') + std::to_string(slot_ % 8 + 1), on(0, 7)); spot(L + 25, y, 12, 1, kSlot);
        put(y, L + 53, audio_ ? "♫ on" : "♫ off", on(audio_ ? 1 : 8, 7)); spot(L + 53, y, 5, 1, kSound);
        put(y, L + 61, "MIDI CH 3", on(sound::midi::sourcesConnected() > 0 ? 1 : 8, 7)); spot(L + 61, y, 9, 1, kMidi);
        ++y;
        const char* const side[4] = {"STEP", "NOTE", "ACCENT", "SLIDE"};
        for (int r = 0; r < 4; ++r) put(y + r, L, side[r], dim);
        for (int i = 0; i < kSteps; ++i) {
            const int x = L + 11 + i * 4;
            const line::Step& s = line().s[i];
            const bool here = plays && i == pos_, edge = !plays && i == cursor_;
            put(y, x, "   ", here ? on(15, 4) : edge ? on(0, 14) : body);
            put(y, x + (i < 9 ? 1 : 0), std::to_string(i + 1), here ? on(15, 4) : edge ? on(0, 14) : i % 4 == 0 ? words : dim);
            const std::string n = s.note == kTie ? "───" : line::sounds(s) ? line::noteWord(s.note).substr(0, 3) : " · ";
            fill(y + 1, x, 3, line::sounds(s) ? on(0, here ? 14 : 15) : on(8, 0));
            put(y + 1, x, n, line::sounds(s) ? on(0, here ? 14 : 15) : s.note == kTie ? on(7, 0) : dim);
            put(y + 2, x, line::sounds(s) && s.accent ? " ● " : " · ", line::sounds(s) && s.accent ? on(12, 0) : dim);
            put(y + 3, x, line::sounds(s) && s.slide ? "──▶" : " · ", line::sounds(s) && s.slide ? on(11, 0) : dim);
            spot(x, y, 3, 2, kStepAt, i); spot(x, y + 2, 3, 1, kAccentAt, i); spot(x, y + 3, 3, 1, kSlideAt, i);
        }
        y += 4;
        // Three octaves of keys: 22 white ones, three cells each.
        static const int white[7] = {0, 2, 4, 5, 7, 9, 11};
        const int kx = L + 5, tall = std::max(0, std::min(4, H - y));
        for (int k = 0; k < 22; ++k) {
            const int note = -12 + k / 7 * 12 + white[k % 7], x = kx + k * 3;
            const TColorAttr a = shown_ == note ? on(15, 4) : on(8, 15);
            for (int r = 0; r < tall; ++r) { put(y + r, x, "  │", a); }
            if (k % 7 == 0 && tall) put(y + tall - 1, x, "C", shown_ == note ? on(15, 4) : on(0, 15));
            spot(x, y, 3, tall, kKey, note);
        }
        for (int k = 0; k < 21; ++k) {
            const int w = k % 7;
            if (w == 2 || w == 6) continue;
            const int note = -12 + k / 7 * 12 + white[w] + 1, x = kx + k * 3 + 2;
            for (int r = 0; r < std::max(1, tall - 1); ++r) if (r < tall) fill(y + r, x, 2, shown_ == note ? on(15, 4) : on(7, 0));
            spot(x, y, 2, std::max(1, tall - 1), kKey, note);
        }
    }

private:
    int64_t now() const { return sound::sampleForClock(sound::clockMs()); }

    void everything() {
        for (int i = 0; i < kKnobs; ++i) knobSounds(i, at(i));
        for (int i = 0; i < kSwitches; ++i) voice_->turn(now(), i, sw_[i]);
        for (int i = 0; i < kIns; ++i) voice_->plug(now(), i, from_[i]);
    }
    void set(int i, int to) { sw_[i] = to; voice_->turn(now(), i, to); if (i == INPUT && to) watch(); }
    std::string turn(int i, const std::string& to) {
        const SwitchDef& d = kSwitchList[(size_t)i];
        for (size_t k = 0; k < d.words.size(); ++k) if (to == d.words[k] || to == std::to_string(k)) { set(i, (int)k); return ""; }
        std::string all;
        for (const char* w : d.words) all += std::string(all.empty() ? "" : "|") + w;
        return "err " + std::string(d.id) + " is " + all;
    }
    void plug(int in, int out) { from_[in] = out; voice_->plug(now(), in, out); if (out >= INPITCH) watch(); }
    std::string cables(const std::string& words) {
        std::istringstream s(words);
        for (std::string w; s >> w;) {
            const size_t m = w.find('>');
            const int f = m == std::string::npos ? -1 : outNamed(w.substr(0, m)), t = m == std::string::npos ? -1 : inNamed(w.substr(m + 1));
            if (f < 0 || t < 0) return "err '" + w + "' is not a cable: from>to, as in.pitch>vco.cv (action=sockets lists them)";
            from_[t] = f;
        }
        for (int i = 0; i < kIns; ++i) plug(i, from_[i]);
        return "";
    }
    std::string load(const std::string& name, bool andLine) {
        for (size_t i = 0; i < patches().size(); ++i) {
            const Patch& p = patches()[i];
            if (name != p.name) continue;
            patch_ = p.name;
            const double loud = value_[VOLUME];
            for (size_t k = 0; k < knobs_.size(); ++k) setKnob((int)k, k == VOLUME ? loud : knobs_[k].def);
            for (int k = 0; k < kSwitches; ++k) set(k, kStart_[k]);
            std::istringstream s(p.set);
            for (std::string w; s >> w;) {
                const size_t m = w.find('=');
                const std::string id = w.substr(0, m), v = w.substr(m + 1);
                for (size_t k = 0; k < knobs_.size(); ++k) if (id == knobs_[k].id) setKnob((int)k, std::atof(v.c_str()));
                for (int k = 0; k < kSwitches; ++k) if (id == kSwitchList[(size_t)k].id) turn(k, v);
            }
            for (int& f : from_) f = -1;
            cables(p.cables);
            if (andLine) line() = lines()[i];
            return "";
        }
        return "err unknown patch (action=patches lists them)";
    }

    // Words said into the socket. The speech is made off to the side, so the clock is not held up.
    void speak(const std::string& words, const std::string& who) {
        auto s = spoken_ = std::make_shared<Spoken>();
        hears_ = who + ": " + words;
        auto work = [s, words, who] {
            std::string wrong;
            sound::Pcm pcm = sound::voice::speech(who, words, &wrong);
            std::lock_guard<std::mutex> lk(s->mu);
            s->pcm = pcm; s->wrong = wrong; s->done = true;
        };
#ifdef __EMSCRIPTEN__
        work();
#else
        if (sound::streamSteps()) work(); else std::thread(work).detach();
#endif
        listen();
        watch();
    }
    void watch() { if (!look_) look_ = setTimer(60, 60); quietFor_ = 0; }
    void listen() {
        if (spoken_) {
            std::lock_guard<std::mutex> lk(spoken_->mu);
            if (spoken_->done) {
                if (spoken_->pcm) voice_->hear(now(), spoken_->pcm, false, 1); else hears_ = "nothing: " + spoken_->wrong;
            }
        }
        if (spoken_ && spoken_->done) spoken_ = nullptr;
        quietFor_ = voice_->seenLevel.load() > 0.004 || spoken_ ? 0 : quietFor_ + 1;
        if (quietFor_ > 60 && look_) { killTimer(look_); look_ = nullptr; }
        drawView();
    }

    // The patch panel: what comes out on the left, where it can go on the right, each cable in its own colour.
    void cablesDrawn(int x) {
        const TColorAttr dim = on(8, 0), body = on(7, 0);
        const int lanes = x + 11, right = x + 18;
        put(1, x, "PATCH PANEL", on(3, 0));
        for (int r = 1; r < 14; ++r) put(r, x - 1, "│", dim);
        int used = 0;
        std::vector<int> colourOut((size_t)kOuts, 0);
        for (int i = 0; i < kIns; ++i) {
            const int f = from_[i];
            if (f < 0) continue;
            if (!colourOut[(size_t)f]) colourOut[(size_t)f] = kCable[used % 8];
            const TColorAttr c = on(colourOut[(size_t)f], 0);
            const int lane = lanes + 1 + used % 5, y0 = 2 + f, y1 = 2 + i;
            ++used;
            for (int q = lanes - 1; q < lane; ++q) put(y0, q, "─", c);
            for (int q = lane + 1; q < right; ++q) put(y1, q, "─", c);
            if (y0 == y1) put(y0, lane, "─", c);
            else {
                for (int r = std::min(y0, y1) + 1; r < std::max(y0, y1); ++r) put(r, lane, "│", c);
                put(y0, lane, y1 > y0 ? "╮" : "╯", c);
                put(y1, lane, y1 > y0 ? "╰" : "╭", c);
            }
        }
        for (int i = 0; i < kOuts; ++i) {
            const int c = lead_ == i ? 15 : colourOut[(size_t)i];
            put(2 + i, x, kFrom[i].label, c ? on(c, 0) : body);
            put(2 + i, x + 9, c ? "●" : "○", c ? on(c, 0) : dim);
            spot(x, 2 + i, 11, 1, kOutAt, i);
        }
        for (int i = 0; i < kIns; ++i) {
            const int c = from_[i] >= 0 ? colourOut[(size_t)from_[i]] : 0;
            put(2 + i, right, c ? "●" : "○", c ? on(c, 0) : lead_ >= 0 ? on(14, 0) : dim);
            put(2 + i, right + 1, kInto[i].label, c ? on(c, 0) : body);
            spot(right - 1, 2 + i, 9, 1, kInAt, i);
        }
        put(13, right, lead_ >= 0 ? "to?" : "", on(14, 0));
    }

    std::shared_ptr<Voice> voice_;
    std::shared_ptr<Spoken> spoken_;
    std::string patch_ = "warm spot", hears_;
    int sw_[kSwitches], from_[kIns], lead_ = -1, quietFor_ = 0;
    TTimerId look_ = nullptr;
};

TWindow* make(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    TRect r;
    if (!p.bounds(r)) {
        const TRect desk = TProgram::deskTop->getExtent();
        r = centredOn(desk, std::min(p.wide(80), (int)desk.b.x), std::min(p.high(25), (int)desk.b.y));
        r.move(p.num("x", r.a.x) - r.a.x, p.num("y", r.a.y) - r.a.y);
    }
    auto* w = new TSynthWindow2(r, "MS-20");
    r = w->getExtent();
    r.grow(-1, -1);
    w->insert(w->panel = new M20View(r));
    ww::deskInsert(app, w);
    return w;
}

bool matches(TWindow* w) { auto* s = dynamic_cast<TSynthWindow2*>(w); return s && s->panel && s->panel->bandName() == "ms20"; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string wrong;
    auto* w = dynamic_cast<TSynthWindow2*>(make(app, kv));
    wrong = w->panel->apiAction("open", kv);
    if (wrong.rfind("err", 0) == 0) return wrong.c_str();
    if (Params(kv).on("play")) w->panel->play();
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "ms20" || name == "open_ms20";
    if (!*handled) return "";
    if (name == "ms20") return synthPanelCommand(app, "ms20", make, kv);
    const char* err = spawn(app, kv);
    return err ? err : "ok";
}

}  // namespace

WW_DESK_FEATURE(ms20) {
    f.commands = {
        {"open_ms20", "Open the MS-20: [patch= play=1 pattern=\"C - . Eb\" tempo= cables=\"in.pitch>vco.cv in.trig>trig\", any knob or switch by name, x= y= w= h=]", false},
        {"ms20", "Play the MS-20, every knob, switch and cable of it (action=patch patch= [keep_line=1]|patches|set <knob>=0-100 ... [over=ms turns them slowly]|help (the knobs)|plug from= to=|unplug [to=]|sockets"
                 "|cat sound=purr|mrrp|meow (Scramble into its signal processor)|hear words= who=wib|wob (our voices into it; heard only through the patch)|quiet|play|stop|pattern pattern=\"C - . Eb!\"|step step= note= accent= slide=|note note= ms=|random seed=|transpose by=|slot slot=|tempo bpm=|clear|midi_map|state;"
                 " switches vco1_wave= vco1_scale= vco2_wave= vco2_scale= input=in|tr808|tb303). It keeps time with the TR-808 and TB-303", false}};
    f.exec = exec;
    f.menu = {{"MS-~2~0 Synthesizer", "open_ms20"}};
    f.windowTypes = {{"ms20", spawn, matches, nullptr, 80, 25}};
    f.keep = [](TWindow* w) { return matches(w) ? dynamic_cast<TSynthWindow2*>(w)->panel->kept() : KV{}; };
}
