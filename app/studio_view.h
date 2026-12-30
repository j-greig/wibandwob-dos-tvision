// A window that draws a picture frame by frame: Contour Studio and the Generative Lab.
//
// The base runs a ww::Drawing (studio_drawing.h) and keeps the scrolling, the button strip, the status bar, saving to exports/
// and the keys both share (R a new seed, space pause, S save, Tab the next preset). A studio says what to draw and what its
// buttons are. Between two frames it waits by the desk's clock: a desk that is stepped for a film has the same frame at the
// same moment each time.
#ifndef WW_STUDIO_VIEW_H
#define WW_STUDIO_VIEW_H

#define Uses_TScroller
#define Uses_TKeys
#include "desk_clock.h"
#include "art_view.h"
#include "studio_drawing.h"
#include <tvision/tv.h>

#include <ctime>

class TStudioView : public TScroller, public ww::Describable {
public:
    ~TStudioView() override;
    void draw() override;
    void handleEvent(TEvent& ev) override;
    void setState(ushort state, Boolean enable) override;
    void changeBounds(const TRect& bounds) override;
    bool describeText(std::vector<std::string>& out) const override { out = lines; return true; }

protected:
    struct Button { std::string text; bool lit; };   // text ends in a space where a gap follows
    // name is the folder under exports/. Starts on the first draw, at the final size.
    TStudioView(const TRect& bounds, TScrollBar* bar, const char* name);

    virtual std::unique_ptr<ww::Drawing> drawing(int width, int height) const = 0;
    virtual int spareRows() const { return 3; }      // rows the picture leaves of the view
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
    void setPaused(bool on) {
        if (paused && !on) due = std::max(due, ww::Clock::now());       // it goes on from here, and does not catch up on the pause
        paused = on && running();
    }
    void poll();
    bool frame();                                    // the next one, whatever the clock says; false when that was all
    void show();                                     // what frame() made
    bool running() const { return (bool)picture; }
    void startTimer() { if (!timer) timer = setTimer(periodMs, (int)periodMs); }
    void stopTimer();
    std::string fileName(const char* ext) const;

    const char* const name;
    int seed;
    bool paused {false};
    unsigned periodMs {50};
    std::vector<std::string> lines;
    std::string statusLine;

private:
    void updateLimit() { setLimit(0, std::max(0, (int)lines.size() - (size.y - 3))); }

    std::unique_ptr<ww::Drawing> picture;            // while there are frames to come
    ww::Clock::time_point due {};                    // when the next one is
    bool autoScroll {true}, pendingLaunch {true};
    std::string flashText;
    time_t flashAt {0};
    TTimerId timer {0}, resizeTimer {0};
};

#endif // WW_STUDIO_VIEW_H
