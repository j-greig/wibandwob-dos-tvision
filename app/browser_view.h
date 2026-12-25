/*---------------------------------------------------------*/
/*                                                         */
/*   browser_view.h - TUI Browser Window                   */
/*   Fetches URLs via Python API, renders markdown text    */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef BROWSER_VIEW_H
#define BROWSER_VIEW_H

#define Uses_TRect
#define Uses_TWindow
#define Uses_TFrame
#include "chat_parts.h"
#include "describe.h"
#include "llm/base/command_pipe.h"

#include <string>
#include <vector>

// Async fetch lifecycle
enum FetchState { Idle, Fetching, Ready, Error };

/*---------------------------------------------------------*/
/*  TBrowserContentView - Scrollable content pane          */
/*  Renders wrapped text lines with scroll offset          */
/*---------------------------------------------------------*/
class TBrowserContentView : public ww::LinePane {
public:
    TBrowserContentView(const TRect& bounds, TScrollBar* hScroll, TScrollBar* vScroll);

    struct StyledSegment {
        std::string text;
        TColorAttr attr;
    };

    struct StyledLine {
        std::vector<StyledSegment> segs;
        int length = 0;
    };

    void draw() override;

    // Content management
    void setContent(const std::vector<std::string>& newLines);
    void clear();

    std::string getPlainText() const;

protected:
    void rebuild() override;

private:
    std::vector<std::string> sourceLines;
    std::vector<StyledLine> styledLines;
};

/*---------------------------------------------------------*/
/*  TBrowserWindow - Composes URL bar, content, status     */
/*  Handles keybindings and async fetch lifecycle          */
/*---------------------------------------------------------*/
class TBrowserWindow : public TWindow, public ww::Describable {
public:
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    TBrowserWindow(const TRect& bounds);
    virtual ~TBrowserWindow();

    virtual void draw() override;
    virtual void handleEvent(TEvent& event) override;
    virtual void changeBounds(const TRect& bounds) override;

    // External API: trigger a fetch
    void fetchUrl(const std::string& url);

    // Poll async fetch (called from timer)
    void pollFetch();

    // Accessors
    const std::string& getCurrentUrl() const { return currentUrl; }
    FetchState getState() const { return fetchState; }
    const std::string& getImageMode() const { return imageMode; }

private:
    static TFrame* initFrame(TRect r);
    void layoutChildren();

    // Sub-views (owned by TGroup, not deleted manually)
    TBrowserContentView* contentView = nullptr;
    TScrollBar* vScrollBar = nullptr;

    // Fetch state
    FetchState fetchState = Idle;
    std::string currentUrl;
    std::string pageTitle;
    std::string errorMessage;

    // The curl that asks the API server for the page
    CommandPipe fetch;
    TTimerId pollTimerId {0};

    void load(const std::string& url);
    void finishFetch();
    void cancelFetch();
    void startPollTimer();
    void stopPollTimer();

    // History
    std::vector<std::string> urlHistory;
    int historyIndex = -1;
    void navigate(int step);
    void pushHistory(const std::string& url);

    // URL input dialog
    void promptForUrl();
    void cycleImageMode();

    // Draw helpers
    void drawUrlBar();
    void drawStatusBar();
    void drawKeyHints();
    void copyPageToClipboard();

    // Render mode state
    std::string imageMode {"all-inline"};
    std::string latestMarkdown;
    std::vector<std::string> latestImageUrls;
};

// Factory function
TWindow* createBrowserWindow(const TRect& bounds);

#endif // BROWSER_VIEW_H
