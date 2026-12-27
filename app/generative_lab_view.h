// Generative Lab: rules that grow a picture, drawn by tools/generative_stream.py, with primers
// stamped on the canvas first.
#ifndef GENERATIVE_LAB_VIEW_H
#define GENERATIVE_LAB_VIEW_H

#include "script_view.h"

#include <map>

struct GenStamp {
    std::string path;
    int x, y;
    bool locked;                // the rules leave it alone
};

class TGenerativeLabView : public TScriptView {
public:
    TGenerativeLabView(const TRect& bounds, TScrollBar* bar);
    std::string describeState() const override;
    static bool isPreset(const std::string& name);              // "" is the first, "random" any
    static const char* const kNoPreset;                         // the refusal, with the names
    void start(const std::string& preset, int seed);            // seed -1: its own
    // The lab's own commands over IPC; the answer is JSON.
    std::string handleApiAction(const std::string& action, const std::map<std::string, std::string>& params);

private:
    std::string arguments() const override;
    std::string preset() const override;
    void nextPreset() override;
    std::vector<Button> buttons() const override;
    std::string status() const override;
    std::string heading() const override;
    bool key(char ch) override;

    std::string info() const;
    void mutate();
    void stepOnce();
    void setSpeed(int ms);
    void clearStamps();
    void pickStamps();
    // canvas: the primer is the grid, and the rules work on the drawing itself. It takes one stamp.
    void addStamps(const std::vector<GenStamp>& more, bool canvas);
    TPoint grid(bool canvas = false) const;     // the canvas, or half of it for rules that draw in dots

    int presetIndex {0};        // one past the last is random
    int maxTicks {2000};
    std::vector<GenStamp> stamps;
    bool canvasMode {false};
};

class TGenerativeLabWindow : public TTileWindow {
public:
    explicit TGenerativeLabWindow(const TRect& bounds);
    TGenerativeLabView* getView() const { return view; }

private:
    TGenerativeLabView* view;
};

TWindow* createGenerativeLabWindow(const TRect& bounds);

#endif // GENERATIVE_LAB_VIEW_H
