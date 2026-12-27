/*---------------------------------------------------------*/
/*                                                         */
/*   room_chat_view.cpp — Multi-user PartyKit room chat   */
/*                                                         */
/*---------------------------------------------------------*/

#include "room_chat_view.h"
#include "desk_clock.h"
#include "text_wrap.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>

// ── Global window tracker ──────────────────────────────────────────────────
static TRoomChatWindow* g_roomChatWindow = nullptr;

TRoomChatWindow* getRoomChatWindow() { return g_roomChatWindow; }

// ── Colours ────────────────────────────────────────────────────────────────
// Sender colours — hashed by name so strip and chat always agree.
// "me" and any name tagged " (me)" share a fixed self-colour so both
// views stay consistent regardless of the local user's animal name.

static const TColorRGB kSelfColor(120, 220, 140);  // soft green — always self
static const TColorRGB kBgColor(20, 20, 30);
static const std::string kMeSuffix(" (me)");

static TColorAttr senderColor(const std::string& sender) {
    // Self: "me" in the chat, or a strip entry tagged with " (me)".
    if (sender == "me" || (sender.size() >= kMeSuffix.size() &&
                           sender.compare(sender.size() - kMeSuffix.size(), kMeSuffix.size(), kMeSuffix) == 0))
        return TColorAttr(kSelfColor, kBgColor);

    int h = 7;
    for (unsigned char c : sender) h = h * 31 + c;
    static const TColorRGB palette[5] = {
        TColorRGB(100, 180, 255),  // soft blue
        TColorRGB(255, 180,  80),  // amber
        TColorRGB(220, 110, 220),  // lavender
        TColorRGB(100, 220, 210),  // teal
        TColorRGB(255, 140, 120),  // coral
    };
    return TColorAttr(palette[std::abs(h) % 5], kBgColor);
}

static TColorAttr textColor() {
    return TColorAttr(TColorRGB(200, 200, 210), kBgColor);
}

static TColorAttr dimColor() {
    return TColorAttr(TColorRGB(100, 100, 120), kBgColor);
}

static TColorAttr inputBgColor() {
    return TColorAttr(TColorRGB(220, 220, 230), TColorRGB(30, 30, 45));
}

static std::string hhmm(std::time_t t) {
    char buf[6] = "";
    if (std::tm* tm = std::localtime(&t)) std::strftime(buf, sizeof buf, "%H:%M", tm);
    return buf;
}

std::string normaliseMsgTs(const std::string& ts) {
    if (ts.empty()) return "";

    const bool allDigits = std::all_of(ts.begin(), ts.end(), [](unsigned char c) {
        return c >= '0' && c <= '9';
    });
    if (!allDigits || ts.size() < 10) return ts;

    char* end = nullptr;
    unsigned long long raw = std::strtoull(ts.c_str(), &end, 10);
    if (end == nullptr || *end != '\0') return ts;

    if (raw > 1000000000000ULL) raw /= 1000ULL;

    const std::string clock = hhmm(static_cast<std::time_t>(raw));
    return clock.empty() ? ts : clock;
}

// ── TRoomParticipantStrip ──────────────────────────────────────────────────

TRoomParticipantStrip::TRoomParticipantStrip(const TRect& bounds)
    : TView(bounds)
{
    growMode = gfGrowHiY;
    options  |= ofFramed;
}

void TRoomParticipantStrip::setParticipants(const std::vector<RoomParticipant>& p) {
    participants_ = p;
    drawView();
}

void TRoomParticipantStrip::draw() {
    const int people = (int) participants_.size();
    ww::paintRows(*this, 0, size.y, textColor(), [&](int row, TDrawBuffer& b) {
        if (row < people)
            b.moveStr(0, "\x07 " + participants_[row].name, senderColor(participants_[row].id));   // a bullet
        else if (row == size.y - 1)
            b.moveStr(0, std::to_string(people) + " in room", dimColor());
    });
}

// ── TRoomMessageView ───────────────────────────────────────────────────────

TRoomMessageView::TRoomMessageView(const TRect& bounds, TScrollBar* vScroll)
    : LinePane(bounds, nullptr, vScroll)
{
}

void TRoomMessageView::addMessage(const RoomChatMessage& msg) {
    messages_.push_back(msg);
    rebuild();
    scrollToBottom();
    drawView();
}

// Each message: "[HH:MM] sender", then its text two columns in.
void TRoomMessageView::rebuild() {
    lines_.clear();
    for (const auto& msg : messages_) {
        lines_.push_back({"[" + msg.ts + "] " + msg.sender, true, msg.sender});
        if (msg.text.empty()) continue;
        for (const auto& line : wrapText(msg.text, std::max(1, size.x - 2))) lines_.push_back({"  " + line, false, ""});
    }
    setLineCount(lines_.size());
}

void TRoomMessageView::draw() {
    ww::paintRows(*this, delta.y, (int) lines_.size(), textColor(), [&](int i, TDrawBuffer& b) {
        const Line& line = lines_[i];
        b.moveStr(0, line.text, line.header ? senderColor(line.sender) : textColor());
    });
}

// ── TRoomInputView — inline input line ────────────────────────────────────
// Draws "> text" and hands a finished line to the window as a cmRoomChatSend.

class TRoomInputView : public TView {
public:
    explicit TRoomInputView(const TRect& bounds) : TView(bounds) {
        growMode = gfGrowLoY | gfGrowHiX | gfGrowHiY;
        options  |= ofSelectable | ofFirstClick;
        eventMask |= evKeyboard | evBroadcast;
        cursor.start();
    }

    void draw() override {
        ww::paintRows(*this, 0, 1, inputBgColor(), [this](int, TDrawBuffer& b) {
            std::string shown = "> " + input.text;
            shown.resize(TText::scroll(shown, std::max(0, size.x - 1), False));
            b.moveStr(0, shown, inputBgColor());
            if (cursor.on && (state & sfFocused))
                b.moveStr((ushort) strwidth(shown), " ", TColorAttr(TColorRGB(25, 25, 35), TColorRGB(220, 220, 230)));
        });
    }

    void handleEvent(TEvent& event) override {
        const auto used = input.key(event);
        if (used == ww::LineEdit::Submit && !input.text.empty()) {
            TEvent send;
            send.what            = evCommand;
            send.message.command = cmRoomChatSend;
            send.message.infoPtr = new std::string(input.take());   // the window deletes it
            putEvent(send);
        }
        if (used != ww::LineEdit::NotMine) clearEvent(event);
        TView::handleEvent(event);
        const bool blinked = cursor.tick(event);
        if (blinked) clearEvent(event);
        if (blinked || used != ww::LineEdit::NotMine) drawView();
    }

private:
    ww::LineEdit input;
    ww::Blink cursor{*this};
};

// ── TRoomChatWindow ────────────────────────────────────────────────────────

TRoomChatWindow::TRoomChatWindow(const TRect& bounds, const char* title, int num)
    : TWindow(bounds, title, num)
    , TWindowInit(&TRoomChatWindow::initFrame)
{
    g_roomChatWindow = this;
    options  |= ofTileable;
    growMode  = gfGrowHiX | gfGrowHiY;

    TRect inner = getClipRect();
    inner.grow(-1, -1);  // inside frame

    // Strip is left 18 cols — wide enough for "• quick-swift" (13 chars) + margin
    int stripW = 18;
    TRect stripBounds(inner.a.x, inner.a.y,
                      inner.a.x + stripW, inner.b.y - 1);

    // Input row is the last row of the inner rect
    TRect inputBounds(inner.a.x + stripW + 1, inner.b.y - 1,
                      inner.b.x, inner.b.y);

    // Message view fills remaining space
    TRect msgBounds(inner.a.x + stripW + 1, inner.a.y,
                    inner.b.x, inner.b.y - 1);

    // Scrollbar on right edge of message view
    TScrollBar* vScroll = new TScrollBar(
        TRect(inner.b.x - 1, inner.a.y, inner.b.x, inner.b.y - 1));

    strip_   = new TRoomParticipantStrip(stripBounds);
    msgView_ = new TRoomMessageView(msgBounds, vScroll);
    auto* input = new TRoomInputView(inputBounds);

    insert(vScroll);
    insert(strip_);
    insert(msgView_);
    insert(input);

    // Give focus to the input so keypresses reach it immediately
    input->select();

    say("system", "Room chat connected. Type /help for commands, /rename <name> to set your name.");
}

std::vector<std::string> TRoomChatWindow::drainPending() {
    std::vector<std::string> out;
    std::swap(out, pendingOutbound);
    return out;
}

void TRoomChatWindow::say(const std::string& sender, const std::string& text) {
    msgView_->addMessage({sender, text, hhmm(ww::wallTime())});
}

bool TRoomChatWindow::handleSlashCommand(const std::string& text) {
    if (text.empty() || text[0] != '/') return false;

    if (text == "/help") {
        say("system", "Commands: /help  /rename <name>  /name");
        say("system", "/rename <name> — set display name (a-z, 0-9, hyphens)");
        say("system", "/name — show your current name");
    } else if (text == "/name") {
        say("system", displayName_.empty() ? "Using default name (assigned by room)" : "Display name: " + displayName_);
    } else if (text.compare(0, 8, "/rename ") == 0) {
        std::string name = text.substr(8);
        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
        while (!name.empty() && name.back() == ' ')  name.pop_back();
        const bool valid = !name.empty() && name.size() <= 20 &&
            std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) || c == '-'; });
        if (valid) displayName_ = name;
        say("system", valid ? "Display name set to: " + name : "Invalid name. Use 1-20 chars: a-z, 0-9, hyphens.");
    } else {
        say("system", "Unknown command. Type /help for commands.");
    }
    return true;
}

TRoomChatWindow::~TRoomChatWindow() {
    if (g_roomChatWindow == this) g_roomChatWindow = nullptr;
}

void TRoomChatWindow::handleEvent(TEvent& event) {
    if (event.what == evCommand) {
        switch (event.message.command) {

            case cmRoomChatReceive: {
                auto* msg = static_cast<RoomChatMessage*>(event.message.infoPtr);
                if (msg) {
                    receiveMessage(*msg);
                    delete msg;
                }
                clearEvent(event);
                return;
            }

            case cmRoomPresence: {
                auto* participants =
                    static_cast<std::vector<RoomParticipant>*>(event.message.infoPtr);
                if (participants) {
                    updatePresence(*participants);
                    delete participants;
                }
                clearEvent(event);
                return;
            }

            case cmRoomChatSend: {
                auto* text = static_cast<std::string*>(event.message.infoPtr);
                if (text && !text->empty()) {
                    if (!handleSlashCommand(*text)) {
                        say("me", *text);
                        pendingOutbound.push_back(*text);   // the bridge takes it from here
                    }
                    delete text;
                }
                clearEvent(event);
                return;
            }

            default:
                break;
        }
    }
    TWindow::handleEvent(event);
}

void TRoomChatWindow::receiveMessage(const RoomChatMessage& msg) {
    if (msgView_) {
        msgView_->addMessage(msg);
    }
}

void TRoomChatWindow::updatePresence(const std::vector<RoomParticipant>& participants) {
    if (strip_) {
        strip_->setParticipants(participants);
    }
}

// ── Factory ────────────────────────────────────────────────────────────────

TWindow* createRoomChatWindow(const TRect& bounds) {
    static int num = 0;
    return new TRoomChatWindow(bounds, "Room Chat", ++num);
}

std::string TRoomChatWindow::describeState() const {
    size_t n = msgView_ ? msgView_->messages().size() : 0;
    size_t p = strip_ ? strip_->participants().size() : 0;
    std::string s = "room chat with " + std::to_string(n) + " messages and " + std::to_string(p) + " people present";
    if (n) s += "; the last from " + msgView_->messages().back().sender;
    return s;
}
bool TRoomChatWindow::describeText(std::vector<std::string>& out) const {
    out.clear();
    if (!msgView_) return false;
    for (const auto& m : msgView_->messages()) out.push_back(m.sender + ": " + m.text);
    return true;
}
