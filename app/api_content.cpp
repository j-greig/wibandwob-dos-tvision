// The api_* functions that work on what is inside a window: the text editor, the chats, terminals, the browser,
// figlet text, the TR-808. Those that take no id use the front-most window of their kind.

#include "desk_feature.h"
#include "wwdos_app.h"

#include "browser_view.h"
#include "desk_clock.h"
#include "core/json_utils.h"
#include "figlet_text_view.h"
#include "figlet_utils.h"
#include "generative_lab_view.h"
#include "resident_teach.h"
#include "room_chat_view.h"
#include "text_editor_view.h"
#include "tr808_view.h"
#include "tvterm_view.h"
#include "wibwob_view.h"

#include <dirent.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

// ["a","b"]
static std::string jsonList(const std::vector<std::string>& items)
{
    std::string out = "[";
    for (size_t i = 0; i < items.size(); ++i) out += (i ? ",\"" : "\"") + json_escape(items[i]) + "\"";
    return out + "]";
}

static void putCommand(ushort command, void* info)
{
    TEvent ev = {};
    ev.what = evCommand;
    ev.message.command = command;
    ev.message.infoPtr = info;
    TProgram::application->putEvent(ev);
}

// --- Text editor ---

// The editor of that id, focused. An id that names no window is the front-most one, as it always was; "auto" and
// "text_editor" open one when there is none.
static TTextEditorView* editorFor(TWwdosApp& app, const std::string& id)
{
    TWindow* named = app.findWindowById(id);
    auto* editor = named ? dynamic_cast<TTextEditorWindow*>(named) : ww::frontWindow<TTextEditorWindow>();
    if (!editor && (id == "auto" || id == "text_editor")) {
        TRect r = app.deskTop->getBounds();
        r.grow(-5, -3);
        TWindow* w = createTextEditorWindow(r);
        app.deskTop->insert(w);
        editor = dynamic_cast<TTextEditorWindow*>(w);
    }
    if (!editor) return nullptr;
    editor->select();
    return editor->getEditorView();
}
static const char* const kNoEditor = "err no text editor available";

std::string api_send_text(TWwdosApp& app, const std::string& id, const std::string& content,
                          const std::string& mode, const std::string& position)
{
    auto* view = editorFor(app, id);
    if (!view) return kNoEditor;
    view->sendText(content, mode, position);
    return "ok";
}

std::string api_send_figlet(TWwdosApp& app, const std::string& id, const std::string& text,
                            const std::string& font, int width, const std::string& mode)
{
    auto* view = editorFor(app, id);
    if (!view) return kNoEditor;
    view->sendFigletText(text, font, width, mode);
    return "ok";
}

// --- Wib&Wob chat ---

// The focused chat, or the front-most: asking and reading the history use the same one.
static TWibWobWindow* targetChat()
{
    auto* focused = TProgram::deskTop ? dynamic_cast<TWibWobWindow*>(TProgram::deskTop->current) : nullptr;
    return focused ? focused : ww::frontWindow<TWibWobWindow>();
}
static const char* const kNoChat = "err no wibwob chat window open";

// Puts the text in the chat as the person's message, which asks the model.
std::string api_wibwob_ask(TWwdosApp&, const std::string& text)
{
    TWibWobWindow* chat = targetChat();
    fprintf(stderr, "[wibwob_ask] text_len=%zu chat=%p text=%.60s\n", text.size(), (void*) chat, text.c_str());
    if (!chat) return kNoChat;
    // ApiIpcServer::poll() runs on the Turbo Vision thread, so the window can take it at once.
    static std::string pendingAsk;
    pendingAsk = text;
    message(chat, evBroadcast, 0xF0F0, &pendingAsk);   // cmWibWobAskPending
    return "ok queued";
}

std::string api_get_chat_history(TWwdosApp&)
{
    TWibWobWindow* chat = targetChat();
    if (!chat) return kNoChat;
    auto* list = chat->getMessageView();
    if (!list) return "err no wibwob message view";
    return "{\"messages\":" + list->getHistoryJson() + "}";
}

// --- Room chat ---

static const char* const kNoRoom = "err no room_chat window open";

std::string api_room_chat_receive(TWwdosApp&, const std::string& sender, const std::string& text, const std::string& ts)
{
    if (!getRoomChatWindow()) return kNoRoom;
    auto* msg = new RoomChatMessage;
    msg->sender = sender;
    msg->text = text;
    msg->ts = normaliseMsgTs(ts.empty() ? std::to_string((long long)ww::wallTime()) : ts);
    putCommand(cmRoomChatReceive, msg);
    return "ok";
}

// The quoted text after `key` and its colon, from `pos`; end is its closing quote, npos when there is none.
static std::string quotedAfter(const std::string& s, size_t pos, size_t& end)
{
    end = std::string::npos;
    if ((pos = s.find(':', pos)) == std::string::npos || (pos = s.find('"', pos)) == std::string::npos) return "";
    end = s.find('"', ++pos);
    return end == std::string::npos ? "" : s.substr(pos, end - pos);
}

// participants_json: objects with an "id" and maybe a "name", which stands in for it on screen; or names alone.
std::string api_room_presence(TWwdosApp&, const std::string& json)
{
    if (!getRoomChatWindow()) return kNoRoom;
    auto* participants = new std::vector<RoomParticipant>();
    size_t end;
    for (size_t pos = 0; (pos = json.find("\"id\"", pos)) != std::string::npos; pos = end + 1) {
        RoomParticipant p;
        p.id = p.name = quotedAfter(json, pos, end);
        if (end == std::string::npos) break;
        const size_t name = json.find("\"name\"", end), next = json.find('{', end);
        size_t nameEnd = std::string::npos;
        const std::string shown = name != std::string::npos && name < next ? quotedAfter(json, name, nameEnd) : "";
        if (nameEnd != std::string::npos) p.name = shown;
        participants->push_back(p);
    }
    if (json.find('{') == std::string::npos)
        for (size_t pos = 0; (pos = json.find('"', pos)) != std::string::npos; pos = end + 1) {
            if ((end = json.find('"', pos + 1)) == std::string::npos) break;
            const std::string who = json.substr(pos + 1, end - pos - 1);
            participants->push_back({who, who});
        }
    if (participants->empty() && json.find_first_not_of("[] \t\r\n") != std::string::npos) {
        delete participants;
        return "err participants is a list: [\"moth\",\"wib\"] or [{\"id\":\"1\",\"name\":\"moth\"}]";
    }
    putCommand(cmRoomPresence, participants);
    return "ok";
}

std::string api_get_room_chat_pending(TWwdosApp&)
{
    TRoomChatWindow* win = getRoomChatWindow();
    return win ? jsonList(win->drainPending()) : "[]";
}

std::string api_get_room_chat_display_name(TWwdosApp&)
{
    TRoomChatWindow* win = getRoomChatWindow();
    return win ? win->getDisplayName() : "";
}

// --- Terminal ---

static TWibWobTerminalWindow* terminalFor(TWwdosApp& app, const std::string& id, std::string& err)
{
    auto* w = id.empty() ? ww::frontWindow<TWibWobTerminalWindow>() : dynamic_cast<TWibWobTerminalWindow*>(app.findWindowById(id));
    if (!w) err = id.empty() ? "err no terminal window" : "err window not found or not a terminal";
    return w;
}

std::string api_terminal_write(TWwdosApp& app, const std::string& text, const std::string& window_id)
{
    std::string err;
    auto* w = terminalFor(app, window_id, err);
    if (!w) return err;
    w->sendText(text);
    return "ok";
}

std::string api_terminal_read(TWwdosApp& app, const std::string& window_id)
{
    std::string err;
    auto* w = terminalFor(app, window_id, err);
    return w ? w->getOutputText() : err;
}

// --- Browser ---

std::string api_browser_fetch(TWwdosApp&, const std::string& url)
{
    TBrowserWindow* browser = nullptr;   // the one furthest back
    for (TWindow* w : ww::deskWindows())
        if (auto* b = dynamic_cast<TBrowserWindow*>(w)) browser = b;
    if (!browser) return "err no browser window";
    browser->fetchUrl(url);
    return "ok";
}

// --- FIGlet text ---

// id is a window's, "auto", empty or a window's title.
static TFigletTextView* figletFor(TWwdosApp& app, const std::string& id)
{
    for (TWindow* w : ww::deskWindows()) {
        auto* fig = dynamic_cast<TFigletTextWindow*>(w);
        if (!fig) continue;
        if (ww::deskIdOf(app, w) == id) return fig->getFigletView();
        const char* title = fig->getTitle(256);
        if (id == "auto" || id.empty() || (title && id == title)) return fig->getFigletView();
    }
    return nullptr;
}
static const char* const kNoFiglet = "err no figlet window found";

std::string api_figlet_set_text(TWwdosApp& app, const std::string& id, const std::string& text)
{
    auto* v = figletFor(app, id);
    if (!v) return kNoFiglet;
    v->setText(text);
    return "ok";
}

std::string api_figlet_set_font(TWwdosApp& app, const std::string& id, const std::string& font)
{
    auto* v = figletFor(app, id);
    if (!v) return kNoFiglet;
    if (!figlet::builtIn(font) && figlet::renderLines("A", font, 80).empty()) {
        std::string like;
        for (auto& n : resident::didYouMean(font, figlet::listFonts())) like += (like.empty() ? ": did you mean " : ", ") + n;
        return "err no font " + font + " here" + like + ". figlet_list_fonts has them";
    }
    v->setFont(font);
    return "ok";
}

static TColorRGB hexColour(const std::string& s)   // "#RRGGBB" or "RRGGBB"; black for anything else
{
    const std::string hex = !s.empty() && s[0] == '#' ? s.substr(1) : s;
    return TColorRGB(hex.size() == 6 ? (uint32_t) std::strtoul(hex.c_str(), nullptr, 16) & 0xFFFFFF : 0);
}

std::string api_figlet_set_color(TWwdosApp& app, const std::string& id, const std::string& fg, const std::string& bg)
{
    auto* v = figletFor(app, id);
    if (!v) return kNoFiglet;
    for (auto* s : {&fg, &bg}) if (!s->empty() && s->find_first_not_of("0123456789abcdefABCDEF", (*s)[0] == '#') != std::string::npos) return "err " + *s + " is not a colour: write it as #FF00FF";
    if (!fg.empty()) v->setFgColor(hexColour(fg));
    if (!bg.empty()) v->setBgColor(hexColour(bg));
    return "ok";
}

std::string api_figlet_list_fonts() { return "{\"fonts\":" + jsonList(figlet::listFonts()) + "}"; }
std::string api_list_figlet_fonts() { return jsonList(figlet::allFontsSorted()); }

std::string api_preview_figlet(const std::string& text, const std::string& font, int width)
{
    const auto lines = figlet::renderLines(text, font, width > 0 ? width : 80);
    if (lines.empty()) return "err no letters came out: is " + font + " a font? list_figlet_fonts has them";
    std::string out;
    for (size_t i = 0; i < lines.size(); i++) out += (i ? "\n" : "") + lines[i];
    return out;
}

// --- Primer gallery ---

std::string api_gallery_list(TWwdosApp&, const std::string& tab)
{
    DIR* dir = opendir(findPrimerDir().c_str());
    if (!dir) return "{\"error\":\"no primer directory\"}";

    // A tab is a range of first letters, by its label or its number; the first one takes digits too.
    static const struct { const char *label, *number; char from, to; } tabs[] = {
        {"#-C", "1", 'a', 'c'}, {"D-L", "2", 'd', 'l'}, {"M", "3", 'm', 'm'}, {"N-S", "4", 'n', 's'}, {"T-Z", "5", 't', 'z'},
    };
    const auto* chosen = std::find_if(std::begin(tabs), std::end(tabs), [&](decltype(tabs[0])& t) { return tab == t.label || tab == t.number; });
    if (!tab.empty() && chosen == std::end(tabs)) {
        closedir(dir);
        return "{\"error\":\"unknown tab filter: " + json_escape(tab) + "\"}";
    }

    std::vector<std::string> files;
    while (struct dirent* entry = readdir(dir)) {
        const std::string name = entry->d_name;
        if (name[0] == '.' || name.size() < 5 || name.compare(name.size() - 4, 4, ".txt") != 0) continue;
        const char c = (char) std::tolower((unsigned char) name[0]);
        if (!tab.empty() && !(c >= chosen->from && c <= chosen->to) && !(chosen == tabs && c >= '0' && c <= '9')) continue;
        files.push_back(name);
    }
    closedir(dir);
    std::sort(files.begin(), files.end());
    return "{\"count\":" + std::to_string(files.size()) + ",\"files\":" + jsonList(files) + "}";
}

// --- TR-808 ---

static TTR808Window* find_tr808(TWwdosApp& app, const std::string& id)
{
    return id.empty() || id == "auto" ? ww::frontWindow<TTR808Window>() : dynamic_cast<TTR808Window*>(app.findWindowById(id));
}

// exec_command name=tr808 action=<verb> [id=wN] [...]. Opens a window first
// when none exists and the verb is open, play or load_preset.
std::string api_tr808_action(TWwdosApp& app, const std::map<std::string, std::string>& kv)
{
    auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    const std::string action = get("action"), id = get("id");
    if (action == "hit") return tr808Hit(kv);             // one drum, with no machine to be seen
    TTR808Window* w = find_tr808(app, id);
    if (!w) {
        if (!id.empty() && id != "auto") return "err tr808 window not found";
        if (action != "open" && action != "play" && action != "load_preset" && action != "preset")
            return "err no tr808 window (action=open opens one)";
        api_spawn_tr808(app, nullptr, {});
        w = find_tr808(app, "");
        if (!w) return "err tr808 spawn failed";
    }
    const std::string r = w->view()->apiAction(action, kv);
    return r.rfind("err", 0) == 0 ? r : "{\"id\":\"" + app.idOf(w) + "\"," + r.substr(1);
}

// --- Generative lab ---

TGenerativeLabView* api_find_gen_lab_view(TWwdosApp& app, const std::string& id)
{
    auto* w = dynamic_cast<TGenerativeLabWindow*>(app.findWindowById(id));
    return w ? w->getView() : nullptr;
}
