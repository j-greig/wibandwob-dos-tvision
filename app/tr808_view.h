// TR-808 Rhythm Composer window: the machine's panel in characters, played with the mouse or the keys, its WRITE and
// PLAY modes, API actions, step events and sound (tr808_play.h).
#pragma once

#define Uses_TView
#define Uses_TWindow
#define Uses_TRect
#define Uses_TEvent
#include "describe.h"
#include <tvision/tv.h>

#include <map>
#include <string>
#include <vector>

#include "ega_theme.h"
#include "tr808_engine.h"

// Receives every event the TR-808 publishes. `body` is the JSON object body
// without braces; the app adds the window id and calls publish_event.
using Tr808EventSink = void (*)(TWindow* window, const char* type, const std::string& body);
void tr808SetEventSink(Tr808EventSink sink);

// One drum, now, with no window: instrument= level=0..100 (80). What the machine plays at that level.
std::string tr808Hit(const std::map<std::string, std::string>& kv);

class TTR808View : public TView, public ww::Describable {
public:
    std::string describeState() const override;
    explicit TTR808View(const TRect& bounds);
    ~TTR808View() override;

    void draw() override;
    void handleEvent(TEvent& ev) override;

    tr808::Engine& engine() { return eng_; }

    // One API action: open/play/stop/toggle/tempo/select/toggle_step/set_step/
    // set_param/load_preset/clear/set_pattern/swing/scale/accent/master/
    // last_step/mute/solo/audio/random/copy/paste/mode/rhythm/fill/tap/view/text/state.
    // Returns a JSON object string or "err ...".
    std::string apiAction(const std::string& action, const std::map<std::string, std::string>& kv);
    std::string stateJson() const;

    void play(double atMs = -1.0);               // with the next bar when other instruments play
    const std::string& startedBy() const { return startedBy_; }
    void playedBy(const std::string& who) { startedBy_ = who; drawView(); }      // somebody else has it now
    void stop();
    bool midiIn(const std::vector<uint8_t>& bytes);   // channel 10: notes, controllers, program change
    void load(const std::string& preset);             // the tempo a preset brings

private:
    enum { kWriteMode, kPlayMode };
    struct Place { TRect r; int kind, a, b; };       // something on the panel the mouse can take hold of
    struct Hold { bool on; int kind, a, b; TPoint at; bool moved, value; };
    int spotAt(TPoint p) const;
    int shownVoice(int column) const;
    void choose(int voice);
    int knobValue(int voice, const char* id) const;
    void turn(int kind, int a, int b, int by);
    void mouse(TEvent& ev);
    void setMode(int mode);
    void button(int i);
    void tap();
    void audition(int voice, double hard = 1, bool accent = false);
    void tellKnob(int voice, const char* id);
    void warm(int step);
    void begin(double atMs);
    void schedule();
    void onTimer();
    void fire(const tr808::StepEvent& ev);
    void publish(const char* type, const std::string& body);
    std::string transportBody(const char* change) const;
    void setTempo(int bpm);
    std::string textCommand(const std::string& line);

    tr808::Engine eng_;
    std::vector<Place> spots_;
    Hold held_{};
    std::vector<int> lit_;            // the drums of the step now playing: their plates light
    bool second_[12] = {};            // which drum of a shared column (conga, claves, maracas) the switch is on
    int mode_ = kWriteMode;
    bool grid_ = false, stocked_ = false, record_ = false;
    int machine_ = 0;
    int cursor_ = 0;
    size_t presetIdx_ = 0;
    TTimerId timer_ = nullptr;
    std::string startedBy_ = "app";   // who started the pattern (the ears name it)
    double midiLastMs_ = 0;           // the time after the last MIDI clock tick sent
    std::string startPreset_;         // the preset play() loaded into an empty pattern ("" when none)
};

class TTR808Window : public TWindow {
public:
    explicit TTR808Window(const TRect& bounds);
    TTR808View* view() const { return view_; }
    WW_COLOUR_PALETTE_OVERRIDE
private:
    TTR808View* view_ = nullptr;
};

// Opens at `bounds`. kv: preset=<name>, play=1, audio=0|1.
TWindow* createTR808Window(const TRect& bounds, const std::map<std::string, std::string>& kv = {});
