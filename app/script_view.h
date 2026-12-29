// A window onto a Python script that prints a picture: Contour Studio and the Generative Lab.
//
// The base runs tools/<script>, reads its lines without waiting, and keeps the scrolling, the
// button strip, the status bar, saving to exports/ and the keys both share (R a new seed, space
// pause, S save, Tab the next preset). A studio says what command to run and what its buttons are.
// The script prints lines; "STATUS:..." is about the picture, and a record separator (0x1E) ends
// a frame when framed(). Between two frames it does not sleep but says how long to wait (0x1D and the ms, tools/pace.py),
// and the desk waits by its own clock: a desk that is stepped for a film has the same frame at the same moment each time.
#ifndef WW_SCRIPT_VIEW_H
#define WW_SCRIPT_VIEW_H

#define Uses_TScroller
#define Uses_TKeys
#include "desk_clock.h"
#include "art_view.h"
#include <tvision/tv.h>

#include <ctime>
#include <sys/types.h>

class TScriptView : public TScroller, public ww::Describable {
public:
    ~TScriptView() override;
    static const char* cannotRun();                  // why no script runs in this build, as an answer to a command; nullptr when they do
    void draw() override;
    void handleEvent(TEvent& ev) override;
    void setState(ushort state, Boolean enable) override;
    void changeBounds(const TRect& bounds) override;
    bool describeText(std::vector<std::string>& out) const override { out = lines; return true; }

protected:
    struct Button { std::string text; bool lit; };   // text ends in a space where a gap follows
    // name is the folder under exports/, script the file under tools/. Starts on the first draw, at the final size.
    TScriptView(const TRect& bounds, TScrollBar* bar, const char* name, const char* script);

    virtual std::string arguments() const = 0;       // after the script's name
    virtual int spareRows() const { return 3; }      // rows the script's picture leaves of the view
    virtual bool framed() const { return true; }
    virtual std::string preset() const = 0;          // the name of what is drawn
    virtual void nextPreset() = 0;
    virtual std::vector<Button> buttons() const = 0;
    virtual std::string status() const = 0;          // the status bar after the name and the seed
    virtual std::string heading() const = 0;         // the first line of a saved picture
    virtual bool canPause() const { return running(); }
    virtual bool key(char ch) = 0;                   // true when the studio took it

    void launch();
    void reseed() { seed = rand() % 100000; launch(); }
    void flash(const std::string& s) { flashText = s; flashAt = ww::wallTime(); }   // for three seconds
    void save();
    void setPaused(bool on);
    void poll();
    bool running() const { return pid > 0; }
    void startTimer() { if (!timer) timer = setTimer(periodMs, (int)periodMs); }
    void stopTimer();
    std::string fileName(const char* ext) const;

    const char* const name;
    const char* const script;
    int seed;
    bool paused {false};
    unsigned periodMs {50};
    std::vector<std::string> lines;
    std::string statusLine;

private:
    void stopScript();
    std::vector<std::string> whyNothing() const;
    void take(const std::string& data);
    void updateLimit() { setLimit(0, std::max(0, (int)lines.size() - (size.y - 3))); }

    pid_t pid {-1};
    int pipeFd {-1};
    std::vector<std::string> nextFrame;
    std::string partial;                             // the line that has not ended yet
    std::string inbox;                               // read, and not due yet
    ww::Clock::time_point due {};                    // when the next of it is
    bool autoScroll {true}, pendingLaunch {true};
    std::string flashText;
    time_t flashAt {0};
    TTimerId timer {0}, resizeTimer {0};
};

#endif // WW_SCRIPT_VIEW_H
