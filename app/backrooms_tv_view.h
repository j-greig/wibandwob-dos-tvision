// Backrooms TV: what the wibandwob-backrooms generator writes, as it writes it (BACKROOMS_TV.md).
#ifndef BACKROOMS_TV_VIEW_H
#define BACKROOMS_TV_VIEW_H

#define Uses_TScroller
#include "art_view.h"

#include <deque>
#include <sys/types.h>

struct BackroomsChannel {
    std::string theme = "make art";
    std::string primers;            // names, comma-separated; "" is none
    int turns = 3;
    std::string model = "sonnet";
    std::string customText;         // more primers, between lines of ---
};

// The generator, cli-v3.ts, in a terminal of its own.
class BackroomsBridge {
public:
    ~BackroomsBridge() { stop(); }
    bool start(const BackroomsChannel& channel);        // ends the one before
    void stop();
    // Adds what there is to read, without waiting. How many bytes, or -1 at the end.
    int readAvailable(std::string& out);
    bool isRunning() const { return pid > 0; }
private:
    pid_t pid {-1};
    int fd {-1};
};

class TBackroomsTvView : public TScroller, public ww::Describable {
public:
    TBackroomsTvView(const TRect& bounds, TScrollBar* bar);
    ~TBackroomsTvView() override;
    void play(const BackroomsChannel& channel);

    void draw() override;
    void handleEvent(TEvent& ev) override;
    void setState(ushort state, Boolean enable) override;
    void changeBounds(const TRect& bounds) override;
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;

private:
    void timer(bool on);
    void poll();                    // reads on while paused too, or the generator would block
    void append(const std::string& text);
    void setRange(bool toEnd);
    void closeLog();
    void openLog();

    BackroomsBridge bridge;
    BackroomsChannel channel;
    std::string logPath;
    int log {-1};
    std::deque<std::string> lines;  // the last 500
    std::string partial;            // a line whose end has not come
    bool follow {true};             // at the end, so new lines scroll
    bool paused {false};
    TTimerId timerId {0};
};

TWindow* createBackroomsTvWindow(const TRect& bounds);
TWindow* createBackroomsTvWindow(const TRect& bounds, const BackroomsChannel& channel);

// Asks for a channel. True when Play was pressed.
bool showBackroomsTvDialog(BackroomsChannel& channel);

// Links the primers of modules-private/*/primers into the generator's own directory, where it looks.
void syncModulePrimers();

#endif // BACKROOMS_TV_VIEW_H
