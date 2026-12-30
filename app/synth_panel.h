// What the TB-303 and the MS-20 windows share: a panel of knobs the mouse can hold, a line of sixteen steps on the band's
// clock (band.h), the commands that work every part of it, and MIDI on the machine's own channel. A machine gives its
// knobs, its face and its sound. Guide: docs/band.md.
#pragma once

#define Uses_TView
#define Uses_TWindow
#define Uses_TRect
#define Uses_TEvent
#define Uses_TDrawBuffer
#include "describe.h"
#include <tvision/tv.h>

#include <map>
#include <string>
#include <vector>

#include "art_view.h"
#include "band.h"
#include "desk_feature.h"
#include "ega_theme.h"
#include "note_line.h"

class TWwdosApp;

struct PanelKnob { const char* id; const char* label; int cc; int def; const char* about; };

class TSynthPanel : public TView, public ww::Describable, public band::Player {
public:
    using KV = std::map<std::string, std::string>;
    TSynthPanel(const TRect& r, const char* kind, const char* title, int channel, const std::vector<PanelKnob>& knobs);
    ~TSynthPanel() override;

    void draw() override;
    void handleEvent(TEvent& ev) override;
    std::string describeState() const override;

    std::string apiAction(const std::string& action, const KV& kv);      // JSON or "err ..."
    std::string stateJson() const;
    bool midiIn(const std::vector<uint8_t>& bytes);                      // false: not on its channel, or nothing it knows
    KV kept() const;                                                     // the words that open it again as it is

    void play(double atMs = -1);
    void stop();
    void bandStep(int step, double atMs, double gapMs) override;
    void bandTempo() override { tempoSounds(); drawView(); }
    std::string bandName() const override { return kind_; }
    std::string bandWho() const override { return who_; }

    static const int kSlots = 16;                                        // A1 to A8, B1 to B8

protected:
    // the machine's own
    virtual void face(int W, int H) = 0;                                 // draws with put, fill, spot
    virtual void knobSounds(int knob, double v) = 0;                     // v 0 to 1
    virtual void strike(int64_t at, double midi, bool accent, bool slide) = 0;
    virtual void letGo(int64_t at) = 0;
    virtual void hush(int64_t from) = 0;                                 // take back what was sent for later than this
    virtual void tempoSounds() {}
    virtual std::string more(const std::string&, const KV&, bool& known) { known = false; return ""; }   // actions of its own
    virtual std::string moreState() const { return ""; }                 // ",\"key\":..."
    virtual std::string moreMidi() const { return ""; }
    virtual void moreKept(KV&) const {}
    virtual bool moreClick(int, int, int, bool) { return false; }        // kind a b right-button
    virtual bool moreKey(char) { return false; }
    virtual bool moreController(int, int) { return false; }
    virtual const std::vector<line::Line>& ownLines() const = 0;
    virtual std::string actions() const { return ""; }

    // drawing
    enum Spot { kKnob, kStart, kTempo, kSlot, kSound, kNote, kStepAt, kAccentAt, kSlideAt, kOctaveAt, kKey, kMidi, kOwn = 100 };
    void put(int y, int x, const std::string& s, TColorAttr a);
    void fill(int y, int x, int w, TColorAttr a);
    void spot(int x, int y, int w, int h, int kind, int a = 0, int b = 0) { spots_.push_back({TRect(x, y, x + w, y + h), kind, a, b}); }
    void knob3(int x, int y, int i, TColorAttr words, int cap, int paper);     // label and three rows, 6 wide
    void knob1(int x, int y, int i, TColorAttr words, int cap, int paper);     // label over one row, 5 wide
    std::string badge() const;                                                 // the face of whoever plays it
    static TColorAttr on(int ink, int paper) { return ww::egaAttr(ink, paper); }

    double at(int knob) const { return value_[(size_t)knob] / 100.0; }
    void setKnob(int i, double v, bool tell = true);
    void playLive(int note, bool accent, bool slide, double ms);         // ms 0: until it is let go
    line::Line& line() { return lines_[(size_t)slot_]; }
    const line::Line& line() const { return lines_[(size_t)slot_]; }
    bool sounding() const { return band::playing(this); }
    void act() ;                                                         // whoever acts now is who plays

    const char* const kind_;
    const char* const title_;
    const int channel_;
    const std::vector<PanelKnob> knobs_;
    std::vector<double> value_;
    std::vector<line::Line> lines_;
    int slot_ = 0, cued_ = -1;
    int pos_ = -1, cursor_ = 0;
    std::string who_ = "app";
    bool audio_ = true, record_ = false;
    int shown_ = line::kRest;                                            // the note that sounds, for the keys

private:
    struct Place { TRect r; int kind, a, b; };
    struct Move { int knob; double from, to, t0, t1; };
    int spotAt(TPoint p) const;
    void mouse(TEvent& ev);
    bool keys(TEvent& ev);
    void write(int note);
    void tell(int cc, int value);
    void hear(double atMs, int note, bool accent, double ms, int step);
    void glide();
    std::string slotLabel(int s) const { return std::string(1, s < 8 ? 'A' : 'B') + std::to_string(s % 8 + 1); }

    std::vector<TDrawBuffer> rows_;
    std::vector<Place> spots_;
    struct { bool on = false; int kind = 0, a = 0, b = 0; TPoint at{0, 0}; bool value = false; } held_;
    std::vector<Move> moves_;
    TTimerId mover_ = nullptr, off_ = nullptr;
    bool gateOpen_ = false, slideNext_ = false;
    int midiNote_ = -1;                                                  // the note that went out and is still down
    std::vector<int> down_;                                              // keys held on a MIDI keyboard
};

class TSynthWindow2 : public TTileWindow, public ww::AnyColour {
public:
    WW_COLOUR_PALETTE_OVERRIDE
    TSynthWindow2(const TRect& r, const char* title) : TWindowInit(&TWindow::initFrame), TTileWindow(r, title) { options |= ofFirstClick; }      // the first click plays, whichever window was in front
    TSynthPanel* panel = nullptr;
};

// Every open window of a kind, the front one first.
std::vector<TSynthWindow2*> synthPanels(const std::string& kind);
// A command for a kind: finds the window (id=, or the front one), opens one when the action needs it.
std::string synthPanelCommand(TWwdosApp& app, const std::string& kind, TWindow* (*open)(TWwdosApp&, const std::map<std::string, std::string>&), const std::map<std::string, std::string>& kv);
// A MIDI message for whichever panel listens on its channel. False when none took it.
TSynthWindow2* synthPanelMidi(const std::vector<uint8_t>& bytes);
