/*---------------------------------------------------------*/
/*                                                         */
/*   room_chat_view.h — Multi-user PartyKit room chat     */
/*                                                         */
/*   Two (or more) humans share a WibWob-DOS room.        */
/*   They talk here. No AI coupling — agents join later   */
/*   as plain participants with a different sender label.  */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef ROOM_CHAT_VIEW_H
#define ROOM_CHAT_VIEW_H

#define Uses_TRect
#define Uses_TWindow
#define Uses_TFrame
#include "chat_parts.h"
#include "describe.h"

#include <string>
#include <vector>

// ── Command constants ──────────────────────────────────────────────────────
const ushort cmRoomChat        = 182;  // open RoomChatWindow
const ushort cmRoomChatReceive = 183;  // IPC: incoming message
const ushort cmRoomChatSend    = 184;  // user submitted input
const ushort cmRoomPresence    = 185;  // IPC: presence update
const ushort cmApiKeyChanged   = 186;  // broadcast: runtime API key was set
const ushort cmNoOp            = 999;  // harmless no-op (safe in menus — see E015 null submenu fix)

// ── Data structures ────────────────────────────────────────────────────────

struct RoomChatMessage {
    std::string sender;   // e.g. "human:1", "human:2", "wib", "system"
    std::string text;
    std::string ts;       // HH:MM
};

struct RoomParticipant {
    std::string id;       // e.g. "human:1"
    std::string name;     // display name (defaults to id)
};

// ── TRoomParticipantStrip ──────────────────────────────────────────────────
// Left panel: who's in the room.
// Draws one "● name" line per participant + participant count at bottom.

class TRoomParticipantStrip : public TView {
public:
    const std::vector<RoomParticipant>& participants() const { return participants_; }
    explicit TRoomParticipantStrip(const TRect& bounds);

    virtual void draw() override;

    void setParticipants(const std::vector<RoomParticipant>& p);

private:
    std::vector<RoomParticipant> participants_;
};

// ── TRoomMessageView ───────────────────────────────────────────────────────
// Right panel: scrolling message log.
// Each entry: "[HH:MM] sender  text" — sender coloured by hash.

class TRoomMessageView : public ww::LinePane {
public:
    TRoomMessageView(const TRect& bounds, TScrollBar* vScroll);

    void draw() override;
    void addMessage(const RoomChatMessage& msg);
    const std::vector<RoomChatMessage>& messages() const { return messages_; }

protected:
    void rebuild() override;

private:
    struct Line { std::string text; bool header; std::string sender; };
    std::vector<RoomChatMessage> messages_;
    std::vector<Line> lines_;
};

// ── TRoomChatWindow ────────────────────────────────────────────────────────
// The full window.  Owns the strip, the scroller, and a one-line input.
// Handles cmRoomChatReceive and cmRoomPresence from IPC,
// and cmRoomChatSend from its own input line.

class TRoomChatWindow : public TWindow, public ww::Describable {
public:
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;
    TRoomChatWindow(const TRect& bounds, const char* title, int num);
    virtual ~TRoomChatWindow();

    virtual void handleEvent(TEvent& event) override;

    // Called by IPC handlers
    void receiveMessage(const RoomChatMessage& msg);
    void updatePresence(const std::vector<RoomParticipant>& participants);

    // Pending outbound messages — bridge polls via room_chat_pending IPC
    std::vector<std::string> pendingOutbound;
    std::vector<std::string> drainPending();  // returns + clears queue

    // Custom display name — bridge polls via room_chat_display_name IPC
    std::string displayName_;  // empty = use default adjective-animal
    const std::string& getDisplayName() const { return displayName_; }

private:
    bool handleSlashCommand(const std::string& text);
    void say(const std::string& sender, const std::string& text);   // a line of this window's own, stamped now
    TRoomParticipantStrip* strip_ = nullptr;
    TRoomMessageView*      msgView_ = nullptr;
};

// ── Factory ────────────────────────────────────────────────────────────────
TWindow* createRoomChatWindow(const TRect& bounds);

// ── Timestamp helpers ──────────────────────────────────────────────────────
std::string normaliseMsgTs(const std::string& ts);

// ── Global accessor ────────────────────────────────────────────────────────
// Returns the most-recently-created live TRoomChatWindow, or nullptr.
// Cleared automatically when the window is destroyed.
TRoomChatWindow* getRoomChatWindow();

#endif // ROOM_CHAT_VIEW_H
