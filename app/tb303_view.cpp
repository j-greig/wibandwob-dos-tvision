// The TB-303 Bass Line in a window: its silver panel, a roll for writing the line, and every knob by mouse, key, command and
// MIDI (channel 2 and the controller numbers of Roland's own TB-03). The sound is tb303_voice.h; the rest synth_panel.h.
#define Uses_TProgram
#define Uses_TDeskTop
#include "sound/midi.h"
#include "synth_panel.h"

#include "command_params.h"
#include "sound/sound_host.h"
#include "sound/stream.h"
#include "tb303_voice.h"
#include "tuiforge_grid.h"

using line::kSteps;
using line::kTie;

namespace {

using KV = std::map<std::string, std::string>;

const std::vector<PanelKnob> kKnobList = {
    {"tuning", "TUNE", 104, 50, "the pitch, an octave down to an octave up"},
    {"cutoff", "CUTOFF", 74, 35, "how much of the top is let through"},
    {"resonance", "RESO", 71, 60, "the squelch: the filter sings where it cuts"},
    {"env_mod", "ENVMOD", 12, 50, "how far each note opens the filter"},
    {"decay", "DECAY", 75, 40, "how slowly it closes again"},
    {"accent_level", "ACCENT", 16, 60, "how hard an accented note bites; close accents climb"},
    {"volume", "VOLUME", 7, 70, "how loud"},
    {"drive", "DRIVE", 17, 15, "overdrive"},
    {"echo", "ECHO", 19, 0, "how much echo"},
    {"echo_time", "TIME", 18, 50, "the echo's length: one, two, three, four or six steps"},
};

// Our own lines.
const std::vector<line::Line>& lines() {
    static const std::vector<line::Line> all = [] {
        std::vector<line::Line> out;
        for (auto& l : std::vector<std::pair<const char*, const char*>>{
                 {"kettle", "C! . C' C C~ Eb . C! Bb, . C'! C . G~ F Eb"},
                 {"wet stairs", "C . C~ C'! . C Eb~ C Bb,! . C C'~ Bb G! . C"},
                 {"the goose", "C! C~ C' . Db! C . C' C~ G! . C Db'~ C' C! ."},
                 {"long corridor", "C - - . C'~ Bb - . Eb! - . C G,~ Bb, - ."},
                 {"argument", "C! C' C! C'~ Eb' C! . F#! F C! C'~ C F#,! . C! Eb"},
                 {"one note", "C C! C C~ C' C C! . C C! C~ C' C! C C C'"},
                 {"cellar light", "C . . Ab,~ G,! . C . Eb~ D . C! . Ab, . G,"},
                 {"half awake", "A,! . A, A~ G . A,! E . A,~ A! . C'~ B A, ."}}) {
            line::Line one;
            line::parse(l.second, one);
            one.name = l.first;
            out.push_back(one);
        }
        return out;
    }();
    return all;
}

class T303View : public TSynthPanel {
public:
    explicit T303View(const TRect& r) : TSynthPanel(r, "tb303", "TB-303 Bass Line", 2, kKnobList), voice_(std::make_shared<tb303::Voice>()) {
        for (size_t i = 0; i < lines().size(); ++i) lines_[i] = lines()[i];
        for (int i = 0; i < tb303::kKnobs; ++i) knobSounds(i, at(i));
        sound::mixer().addLive(voice_);
        tempoSounds();
    }
    ~T303View() override { sound::mixer().dropLive(voice_); }

protected:
    void knobSounds(int i, double v) override {
        voice_->knob(now(), i, v);
        if (i == tb303::TIME) tempoSounds();
    }
    void strike(int64_t at, double midi, bool accent, bool slide) override { voice_->note(at, midi, accent, slide); }
    void letGo(int64_t at) override { voice_->off(at); }
    void hush(int64_t from) override { voice_->forget(from); }
    void tempoSounds() override {
        static const int steps[5] = {1, 2, 3, 4, 6};
        voice_->echoMs(now(), 15000.0 / band::tempo() * steps[std::min(4, (int)(at(tb303::TIME) * 5))]);
    }
    const std::vector<line::Line>& ownLines() const override { return lines(); }
    std::string moreState() const override { return std::string(",\"wave\":\"") + (square_ ? "square" : "saw") + "\""; }
    std::string moreMidi() const override { return ",\"wave_cc\":70"; }
    std::string actions() const override { return ", wave"; }
    void moreKept(KV& kv) const override { if (square_) kv["wave"] = "square"; }
    std::string more(const std::string& action, const KV& kv, bool& known) override {
        const Params p(kv);
        known = action == "wave";
        if (p.has("wave") || known) {
            const std::string w = p.str("wave", p.str("value").c_str());
            if (w != "saw" && w != "square" && !(known && w.empty())) return known = true, "err wave is saw|square";
            wave(w.empty() ? !square_ : w == "square");
        }
        return "";
    }
    bool moreClick(int kind, int, int, bool) override { if (kind == kOwn) wave(!square_); return true; }
    bool moreKey(char c) override { if (c != 'w') return false; wave(!square_); return true; }
    bool moreController(int cc, int v) override { if (cc != 70) return false; wave(v >= 64); return true; }

    void face(int W, int H) override {
        const TColorAttr metal = on(0, 7), soft = on(8, 7), red = on(4, 7), dark = on(15, 0);
        for (int y = 0; y < H; ++y) fill(y, 0, W, metal);
        const int left = std::max(0, (W - 78) / 2), wide = 78;
        const int head = H >= 22 ? 1 : 0, dials = H >= 18 ? 4 : 0;
        int y = 0;
        if (head) {
            put(0, left + 1, badge(), on(0, 7));
            put(0, left + 15, "TB-303", red);
            put(0, left + 23, "Bass Line", metal);
            put(0, left + 36, line().name, on(1, 7));
            put(0, left + wide - 20, "Computer Controlled", soft);
            y = 1;
        }
        if (dials) {
            put(y, left + 1, "WAVE", metal);
            put(y + 1, left + 1, square_ ? "┌─┐ ┌" : "╱│╱│", metal);
            put(y + 2, left + 1, square_ ? "  └─┘" : "", metal);
            put(y + 3, left + 1, square_ ? "SQR " : "SAW ", dark);
            spot(left + 1, y, 5, 4, kOwn);
            for (int i = 0; i < tb303::kKnobs; ++i) knob3(left + 7 + i * 7, y, i, metal, i == tb303::CUTOFF || i == tb303::RESONANCE ? 4 : 0, 7);
            y += dials;
        }
        // The strip: start, tempo, pattern.
        const bool plays = sounding(), waits = band::waiting(this);
        fill(y, left, wide, on(7, 8));
        put(y, left + 1, plays ? " ■ STOP  " : waits ? " … ON BAR" : " ▶ RUN   ", plays ? on(0, 14) : waits ? on(0, 6) : on(0, 15));
        spot(left + 1, y, 9, 1, kStart);
        put(y, left + 13, "TEMPO " + std::to_string(band::tempo()), on(15, 8));
        spot(left + 13, y, 10, 1, kTempo);
        const std::string slot = std::string(1, slot_ < 8 ? 'A' : 'B') + std::to_string(slot_ % 8 + 1);
        put(y, left + 26, "PATTERN " + slot + (cued_ >= 0 ? " > " + std::string(1, cued_ < 8 ? 'A' : 'B') + std::to_string(cued_ % 8 + 1) : ""), on(15, 8));
        spot(left + 26, y, 12, 1, kSlot);
        put(y, left + 42, record_ ? "● WRITING" : "", on(12, 8));
        put(y, left + 54, audio_ ? "♫ on" : "♫ off", on(audio_ ? 10 : 7, 8));
        spot(left + 54, y, 5, 1, kSound);
        put(y, left + 62, "MIDI CH 2", on(sound::midi::sourcesConnected() > 0 ? 10 : 7, 8));
        spot(left + 62, y, 9, 1, kMidi);
        ++y;
        // Lamps.
        const int x0 = left + 13, n = line().last;
        for (int i = 0; i < kSteps; ++i) {
            const int x = x0 + i * 4;
            const bool here = plays && i == pos_, edge = !plays && i == cursor_;
            fill(y, x, 3, here ? on(15, 4) : edge ? on(15, 0) : metal);
            put(y, x + (i < 9 ? 1 : 0), std::to_string(i + 1), here ? on(15, 4) : edge ? on(15, 0) : i < n ? metal : soft);
            spot(x, y, 3, 1, kStepAt, i);
        }
        ++y;
        // The roll, its keys down the side: high C to C, and rows for octave, accent and slide.
        const int rows = std::max(0, std::min(13, H - y - 3));
        static const bool black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        for (int r = 0; r < rows; ++r) {
            const int note = 12 - r;
            const bool b = black[note % 12], lit = shown_ > kTie && ((shown_ % 12 + 12) % 12) == note % 12 && (note != 12 || shown_ == 12) && (note != 0 || shown_ != 12);
            const TColorAttr key = lit ? on(15, 4) : b ? on(7, 0) : on(0, 15);
            fill(y + r, left + 1, 10, on(0, 15));
            if (b || lit) fill(y + r, left + 1, b ? 6 : 10, key);
            put(y + r, left + (b ? 2 : 8), b ? line::noteWord(note) : note % 12 == 0 || lit ? "C" : "", key);
            if (lit && !b) put(y + r, left + 8, line::noteWord(note % 12), key);
            spot(left + 1, y + r, 10, 1, kKey, note);
            for (int i = 0; i < kSteps; ++i) {
                const int x = x0 + i * 4;
                const line::Step& s = line().s[i];
                const bool here = plays && i == pos_;
                const TColorAttr paper = i >= n ? on(8, 7) : here ? on(8, 15) : i % 4 == 0 ? on(3, 0) : on(8, 0);
                fill(y + r, x, 3, paper);
                put(y + r, x + 1, "·", paper);
                spot(x, y + r, 3, 1, kNote, i, note);
                if (row(i) == note) {
                    const TColorAttr ink = s.note == kTie ? on(8, 7) : s.accent ? on(15, 4) : on(0, here ? 14 : 7);
                    put(y + r, x, s.note == kTie ? "───" : s.note > 12 ? " ▲ " : s.note < 0 ? " ▼ " : "███", s.note >= 0 && s.note <= 12 && !s.accent ? on(here ? 14 : 15, 0) : ink);
                    if (s.accent && s.note >= 0 && s.note <= 12) put(y + r, x, "███", on(12, 0));
                    if (s.slide) put(y + r, x + 3, "╲", on(4, 7));
                }
            }
        }
        y += rows;
        const char* const name[3] = {"OCTAVE", "ACCENT", "SLIDE"};
        for (int r = 0; r < 3 && y + r < H; ++r) {
            put(y + r, left + 4, name[r], metal);
            for (int i = 0; i < kSteps; ++i) {
                const line::Step& s = line().s[i];
                const int x = x0 + i * 4;
                const bool is = line::sounds(s) && (r == 0 ? s.note > 12 || s.note < 0 : r == 1 ? s.accent : s.slide);
                put(y + r, x, r == 0 ? (is ? (s.note < 0 ? " ▼ " : " ▲ ") : " · ") : is ? (r == 1 ? " ● " : "──▶") : " · ", is ? on(r == 1 ? 4 : 0, 7) : soft);
                spot(x, y + r, 3, 1, r == 0 ? kOctaveAt : r == 1 ? kAccentAt : kSlideAt, i);
            }
        }
    }

private:
    int64_t now() const { return sound::sampleForClock(sound::clockMs()); }
    void wave(bool square) { square_ = square; voice_->wave(now(), square); drawView(); }
    // The roll's row of a step: notes of other octaves on the row of their name, a hold on the row it holds.
    int row(int i) const {
        for (int k = i; k >= 0; --k) {
            const int n = line().s[k].note;
            if (n == kTie) continue;
            return n <= kTie + 1 ? -1 : n == 12 ? 12 : ((n % 12) + 12) % 12;
        }
        return -1;
    }
    std::shared_ptr<tb303::Voice> voice_;
    bool square_ = false;
};

TWindow* make(TWwdosApp& app, const KV& kv) {
    const Params p(kv);
    TRect r;
    if (!p.bounds(r)) {
        const TRect desk = TProgram::deskTop->getExtent();
        r = centredOn(desk, std::min(p.wide(80), (int)desk.b.x), std::min(p.high(25), (int)desk.b.y));
        r.move(p.num("x", r.a.x) - r.a.x, p.num("y", r.a.y) - r.a.y);
    }
    auto* w = new TSynthWindow2(r, "TB-303 Bass Line");
    r = w->getExtent();
    r.grow(-1, -1);
    w->insert(w->panel = new T303View(r));
    ww::deskInsert(app, w);
    return w;
}

bool matches(TWindow* w) { auto* s = dynamic_cast<TSynthWindow2*>(w); return s && s->panel && s->panel->bandName() == "tb303"; }

const char* spawn(TWwdosApp& app, const KV& kv) {
    static std::string wrong;
    auto* w = dynamic_cast<TSynthWindow2*>(make(app, kv));
    wrong = w->panel->apiAction("open", kv);
    if (wrong.rfind("err", 0) == 0) return wrong.c_str();
    if (Params(kv).on("play")) w->panel->play();
    return nullptr;
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "tb303" || name == "open_tb303";
    if (!*handled) return "";
    if (name == "tb303") return synthPanelCommand(app, "tb303", make, kv);
    const char* err = spawn(app, kv);
    return err ? err : "ok";
}

}  // namespace

WW_DESK_FEATURE(tb303) {
    f.commands = {
        {"open_tb303", "Open the TB-303 Bass Line: [play=1 preset= pattern=\"C C' . Eb!\" tempo= wave=saw|square, any knob by name, x= y= w= h=]", false},
        {"tb303", "Play the TB-303, every knob and step of it (action=play|stop|set cutoff= resonance= env_mod= decay= accent_level= drive= echo= echo_time= tuning= volume= 0-100 [over=ms turns them slowly]"
                  "|pattern pattern=\"C C' . Eb! G~ -\" [name=]|step step=0-15 note= accent= slide=|note note= ms= accent= slide=|random seed=|transpose by=|slot slot=A1-B8|preset preset=|presets|wave wave=saw|square"
                  "|tempo bpm=|length value=|clear|record on=|audio on=|midi_map|help|state). It keeps time with the TR-808 and MS-20", false}};
    f.exec = exec;
    f.menu = {{"~T~B-303 Bass Line", "open_tb303"}};
    f.windowTypes = {{"tb303", spawn, matches, nullptr, 80, 25}};
    f.keep = [](TWindow* w) { return matches(w) ? dynamic_cast<TSynthWindow2*>(w)->panel->kept() : KV{}; };
}
