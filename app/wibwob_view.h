/*---------------------------------------------------------*/
/*                                                         */
/*   wibwob_view.h - Wib&Wob AI Chat Interface            */
/*   Split Architecture: MessageView + InputView           */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef WIBWOB_VIEW_H
#define WIBWOB_VIEW_H

#define Uses_TRect
#define Uses_TWindow
#define Uses_TFrame
#define Uses_TGroup
#include "chat_parts.h"
#include "describe.h"
#include "resident_senses.h"

#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class WibWobEngine;

struct ChatMessage {
    std::string sender;  // "User", "System", kWaiting, or "" for Wib&Wob
    std::string content;
    std::string timestamp;
    bool is_error = false;
    bool is_streaming = false;   // still being written
};

// The sender of a line that waits for the reply in progress to end.
const char* const kWaiting = "waiting";

/*---------------------------------------------------------*/
/*  TWibWobMessageView - Scrollable message display        */
/*---------------------------------------------------------*/
class TWibWobMessageView : public ww::LinePane {
public:
    TWibWobMessageView(const TRect& bounds, TScrollBar* vScroll);

    void draw() override;
    void addMessage(const std::string& sender, const std::string& content, bool is_error = false);
    void clear();
    // Take out the first message from sender (all of them when all is true); returns how many went.
    int removeFrom(const std::string& sender, bool all = false);
    const std::vector<ChatMessage>& getMessages() const { return messages; }

    // A reply that grows as it is written.
    void startStreamingMessage(const std::string& sender);
    void appendToStreamingMessage(const std::string& content);
    void finishStreamingMessage();
    void cancelStreamingMessage();

    // The messages said so far as [{role, content}], role user, assistant or system (get_chat_history).
    std::string getHistoryJson() const;

protected:
    void rebuild() override;

private:
    struct Line { std::string text; bool is_error; };
    std::vector<ChatMessage> messages;
    std::vector<Line> lines;

    ChatMessage* streaming();
};

/*---------------------------------------------------------*/
/*  TWibWobInputView - Status line and typed line          */
/*---------------------------------------------------------*/
class TWibWobInputView : public TView {
public:
    TWibWobInputView(const TRect& bounds);

    void draw() override;
    void handleEvent(TEvent& event) override;
    void setState(ushort aState, Boolean enable) override;

    void setStatus(const std::string& status);

    // Called with the line when Enter is pressed.
    std::function<void(const std::string&)> onSubmit;

private:
    ww::LineEdit input;
    std::string statusText = "Type a message and press Enter";
    ww::Blink prompt{*this};
};

/*---------------------------------------------------------*/
/*  TWibWobWindow - Coordinates message + input views      */
/*  Owns the engine and logging                            */
/*---------------------------------------------------------*/
class TWibWobWindow : public TWindow, public ww::Describable {
public:
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    TWibWobWindow(const TRect& bounds, const std::string& title);
    virtual ~TWibWobWindow();

    virtual void changeBounds(const TRect& bounds) override;
    virtual void handleEvent(TEvent& event) override;

    TWibWobMessageView* getMessageView() { return messageView; }

    // True while a reply streams (the desk's OSC 7501 status, desk_status.cpp).
    bool isReplying() const { return busy(); }

private:
    static TFrame* initFrame(TRect r);

    TGroup* messagePane = nullptr;
    TWibWobMessageView* messageView = nullptr;
    TWibWobInputView* inputView = nullptr;
    TScrollBar* vScrollBar = nullptr;

    // Made on first use, with its poll timer and the log.
    std::unique_ptr<WibWobEngine> engine;
    void* pollTimerId = nullptr;
    bool closing_ = false;
    std::string logFilePath;

    struct Layout { TRect pane, input, bar, text; };   // bar and text count from the pane's corner
    Layout layout();

    // Lines typed or asked while a reply streams: shown as "waiting", sent in order when it ends;
    // Esc clears them. Each keeps its author (who is speaking) and whether it came from wibwob_ask.
    struct Queued { std::string text; resident::Who who; bool ask; };
    std::deque<Queued> queued_;
    bool busy() const;
    void drainQueue();
    void showQueueStatus();
    // A stand-in reply for tests (WWDOS_CHAT_STANDIN_MS=<ms>): the chat is busy for that long, then
    // answers "stand-in reply to: <text>", with no model.
    bool standinActive_ = false;
    std::chrono::steady_clock::time_point standinUntil_{};
    std::string standinText_;
    bool speakNextUserMessage_ = false;  // TTS the self-prompted user message

    void ensureEngineInitialized();
    void processUserInput(const std::string& input);

    void initializeLogging();
    void logMessage(const std::string& sender, const std::string& content, bool is_error = false);
    static std::string getTimestamp();

    void exportChat(const std::string& filename);
};

TWindow* createWibWobWindow(const TRect& bounds, const std::string& title);

#endif // WIBWOB_VIEW_H
