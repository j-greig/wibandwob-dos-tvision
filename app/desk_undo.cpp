// Desk undo (desk_undo.h, docs/came-back-undo-layout.md): desk_undo, desk_redo, look_steps.
//
// Nothing hooks the many ways a window can move. On every tick the desk is compared with how it stood at
// the last one, and what changed is filed as a step under the author the act log names. A drag is held
// until it is let go, and an author's run of changes to the same windows (a glide, a batch) is one step.
#define Uses_TDeskTop
#define Uses_TProgram
#define Uses_TEvent
#define Uses_TKeys
#define Uses_TWindow
#define Uses_TView
#include "core/json_utils.h"
#include "desk_undo.h"

#include "desk_arrange.h"
#include "desk_clock.h"
#include "desk_feature.h"
#include "desk_mosh.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <sstream>

extern TView *TheTopView;

namespace deskundo {
namespace {

using arrange::Place;
using KV = std::map<std::string, std::string>;

const size_t kStepsMax = 64;
const long long kRunMs = 500;   // changes closer together than this, by one author, are one run

struct Change { Place before, after; };
struct Step {
    uint64_t n;
    long long ms;               // its last change, on the act log's clock
    resident::Who who;
    std::vector<Change> changes;
    std::vector<std::string> orderBefore, orderAfter;   // front first; empty when the stack did not change
};
struct Closed { std::string id, title; resident::Who who; long long ms; };

std::deque<Step> g_steps;
std::vector<Step> g_undone;     // newest last: what desk_redo does next
std::deque<Closed> g_closed;
uint64_t g_n = 1;

std::map<std::string, Place> g_places;
std::vector<std::string> g_order;
struct Raw { TWindow* w; TRect r; bool operator==(const Raw& o) const { return w == o.w && r == o.r; } };
std::vector<Raw> g_raw;
bool g_started = false;
bool g_away = false;             // windows are on their way: nothing is filed until arrived()
resident::Who g_sender{"app", resident::Source::App};
bool g_alone = false;            // what is filed now joins no step before it

// The desk's own clock, which a film or a test steps.
long long clockMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(ww::Clock::now().time_since_epoch()).count();
}

bool sameWho(const resident::Who& a, const resident::Who& b) { return a.actor == b.actor && a.source == b.source; }

std::vector<std::string> only(const std::vector<std::string>& order, const std::vector<std::string>& in) {
    std::vector<std::string> out;
    for (auto& id : order) if (std::find(in.begin(), in.end(), id) != in.end()) out.push_back(id);
    return out;
}

Change* changeOf(Step& s, const std::string& id) {
    for (auto& c : s.changes) if (c.after.id == id) return &c;
    return nullptr;
}

std::string titleNow(const std::string& id, const std::string& def) {
    TWindow* w = arrange::find(id);
    return w ? arrange::titleOf(w) : def;
}

// One line on what a step did: "moved w1 "Notes" from 2,1 to 9,4".
std::string wordsOf(const Step& s) {
    if (s.changes.empty()) {
        std::string front = s.orderAfter.empty() ? "" : s.orderAfter.front();
        if (!s.orderBefore.empty() && front != s.orderBefore.front())
            return "brought " + arrange::named(front, titleNow(front, "")) + " to the front";
        return "restacked the windows";
    }
    if (s.changes.size() > 1) return "arranged " + std::to_string(s.changes.size()) + " windows";
    const Place &b = s.changes[0].before, &a = s.changes[0].after;
    std::string name = arrange::named(a.id, a.title);
    if (a.zoomed != b.zoomed) return (a.zoomed ? "zoomed " : "unzoomed ") + name;
    if (b.normal.b - b.normal.a == a.normal.b - a.normal.a)
        return "moved " + name + " from " + std::to_string(b.normal.a.x) + "," + std::to_string(b.normal.a.y) + " to " +
               std::to_string(a.normal.a.x) + "," + std::to_string(a.normal.a.y);
    return "resized " + name + " from " + arrange::rectWords(b.normal) + " to " + arrange::rectWords(a.normal);
}

void file(Step s) {
    s.ms = clockMs();
    if (!g_alone && !g_steps.empty() && g_undone.empty() && sameWho(g_steps.back().who, s.who)) {
        Step& top = g_steps.back();
        bool stackOnly = top.changes.empty() && s.changes.empty();
        bool run = s.ms - top.ms <= kRunMs;
        for (auto& c : s.changes) if (!top.changes.empty() && !changeOf(top, c.after.id)) run = false;
        if (run || stackOnly) {   // walking through the windows is one step however long it takes
            for (auto& c : s.changes) {
                if (Change* had = changeOf(top, c.after.id)) had->after = c.after;
                else top.changes.push_back(c);
            }
            if (!s.orderAfter.empty()) {
                if (top.orderBefore.empty()) top.orderBefore = s.orderBefore;
                top.orderAfter = s.orderAfter;
            }
            top.ms = s.ms;
            top.changes.erase(std::remove_if(top.changes.begin(), top.changes.end(),
                                             [](const Change& c) { return c.before == c.after; }), top.changes.end());
            if (top.changes.empty() && top.orderBefore == top.orderAfter) g_steps.pop_back();   // back where it began
            return;
        }
    }
    s.n = g_n++;
    g_undone.clear();
    g_steps.push_back(std::move(s));
    if (g_steps.size() > kStepsMax) g_steps.pop_front();
}

void look(std::map<std::string, Place>& places, std::vector<std::string>& order) {
    for (TWindow* w : arrange::windows()) {
        Place p = arrange::placeOf(w);
        if (p.id.empty()) continue;
        auto had = g_places.find(p.id);
        // Where a zoomed window came from is known in world cells; its own zoomRect is not kept up by a pan.
        if (p.zoomed && had != g_places.end()) p.normal = had->second.normal;
        order.push_back(p.id);
        places[p.id] = p;
    }
}

std::vector<Raw> rawNow() {
    std::vector<Raw> raw;
    for (TWindow* w : arrange::windows()) raw.push_back(Raw{w, w->getBounds()});
    return raw;
}

void remember() {
    std::map<std::string, Place> places;
    std::vector<std::string> order;
    look(places, order);
    g_places.swap(places);
    g_order.swap(order);
    g_raw = rawNow();
}

// Somebody is in a dialog or a menu: it runs its own event loop, and restacking under it would lose the focus.
bool busy() { return TheTopView && TheTopView != TProgram::application; }

// The stack in the order wanted, windows it does not name staying where they are.
void restack(const std::vector<std::string>& wanted) {
    auto wins = arrange::windows();
    std::vector<std::string> now;
    for (TWindow* w : wins) now.push_back(arrange::placeOf(w).id);
    std::vector<std::string> theirs = only(wanted, now), mine = only(now, wanted);
    if (theirs == mine) return;
    std::vector<TWindow*> order;
    size_t k = 0;
    for (size_t i = 0; i < now.size(); ++i) {
        bool named = std::find(wanted.begin(), wanted.end(), now[i]) != wanted.end();
        order.push_back(named ? arrange::find(theirs[k++]) : wins[i]);
    }
    for (size_t i = order.size(); i-- > 0;) {
        TView* behind = i + 1 < order.size() ? (TView*)order[i + 1] : (TView*)TProgram::deskTop->background;
        order[i]->putInFrontOf(behind);
    }
}

std::string closedWhy(const std::string& id) {
    for (auto& c : g_closed) if (c.id == id) return "closed by " + c.who.actor + "; a closed window cannot be reopened";
    return "its window is gone";
}

std::string list(const std::vector<std::string>& items, bool quoted) {
    std::string s;
    for (auto& i : items) s += (s.empty() ? "" : ",") + (quoted ? json_quote(i) : i);
    return "[" + s + "]";
}

// Undo or redo the next step. Steps whose windows are all gone are passed over and named.
std::string turn(bool redo, const std::string& by) {
    const char* verb = redo ? "redo" : "undo";
    if (busy()) return std::string("err a dialog or menu is open: close it before desk_") + verb;
    if (deskmosh::on()) return std::string("err the desk mosh is on: mosh_off before desk_") + verb;
    if (g_away) arrived();   // what is halfway counts as gone
    capture();
    std::vector<std::string> passed;
    while (true) {
        if (redo ? g_undone.empty() : g_steps.empty()) {
            std::string why = std::string("err nothing to ") + verb;
            for (auto& p : passed) why += "; " + p;
            if (!redo && passed.empty() && !g_closed.empty())
                why += "; " + arrange::named(g_closed.back().id, g_closed.back().title) + " was " + closedWhy(g_closed.back().id);
            return why;
        }
        Step s = redo ? g_undone.back() : g_steps.back();
        if (!by.empty() && s.who.actor != by)
            return std::string("err the step to ") + verb + " is " + s.who.actor + "'s (" + wordsOf(s) + "), not " + by + "'s";
        auto take = [&] { if (redo) g_undone.pop_back(); else g_steps.pop_back(); };

        const auto& order = redo ? s.orderAfter : s.orderBefore;
        std::vector<std::string> alive;
        for (TWindow* w : arrange::windows()) alive.push_back(arrange::placeOf(w).id);
        std::vector<std::string> restored, lost, away;
        for (auto& c : s.changes) {
            const Place& to = redo ? c.after : c.before;
            if (std::find(alive.begin(), alive.end(), to.id) == alive.end())
                lost.push_back("{\"window\":" + json_quote(to.id) + ",\"title\":" + json_quote(c.after.title) + ",\"reason\":" + json_quote(closedWhy(to.id)) + "}");
            else restored.push_back(to.id);
        }
        bool stack = only(order, alive) != only(alive, order);
        if (restored.empty() && !stack) {
            passed.push_back("passed over step " + std::to_string(s.n) + " (" + wordsOf(s) + "): its windows are closed");
            take();
            continue;
        }
        take();
        TProgram::deskTop->lock();
        for (auto& c : s.changes) {
            const Place& to = redo ? c.after : c.before;
            if (TWindow* w = arrange::find(to.id)) arrange::put(w, to);
        }
        if (stack) restack(order);
        TProgram::deskTop->unlock();
        TProgram::deskTop->redraw();
        if (redo) g_steps.push_back(s); else g_undone.push_back(s);
        remember();

        TRect view = TProgram::deskTop->getExtent();
        for (auto& id : restored) {
            TRect r = arrange::find(id)->getBounds();
            r.intersect(view);
            if (r.isEmpty()) away.push_back(id);
        }
        std::vector<std::string> since;
        if (!redo) for (auto& c : g_closed)
            if (c.ms >= s.ms && !changeOf(s, c.id))
                since.push_back("{\"window\":" + json_quote(c.id) + ",\"title\":" + json_quote(c.title) + ",\"reason\":" + json_quote(closedWhy(c.id)) + "}");
        std::ostringstream os;
        os << "{\"" << (redo ? "redone" : "undone") << "\":" << json_quote(wordsOf(s)) << ",\"step\":" << s.n << ",\"by\":" << json_quote(s.who.actor)
           << ",\"restored\":" << list(restored, true) << ",\"restacked\":" << (stack ? "true" : "false")
           << ",\"not_restored\":" << list(lost, false) << ",\"closed_since\":" << list(since, false)
           << ",\"out_of_view\":" << list(away, true) << ",\"passed_over\":" << list(passed, true)
           << ",\"undo_left\":" << g_steps.size() << ",\"redo_left\":" << g_undone.size() << "}";
        return os.str();
    }
}

std::string stepJson(Step& s) {
    std::vector<std::string> ids;
    for (auto& c : s.changes) ids.push_back(c.after.id);
    if (ids.empty() && !s.orderAfter.empty()) ids.push_back(s.orderAfter.front());
    return "{\"step\":" + std::to_string(s.n) + ",\"by\":" + json_quote(s.who.actor) + ",\"source\":" + json_quote(resident::sourceName(s.who.source)) +
           ",\"what\":" + json_quote(wordsOf(s)) + ",\"windows\":" + list(ids, true) +
           ",\"ago_ms\":" + std::to_string(clockMs() - s.ms) + "}";
}

std::string stateJson() {
    capture();
    std::string undo, redo, closed;
    for (auto s = g_steps.rbegin(); s != g_steps.rend(); ++s) undo += (undo.empty() ? "" : ",") + stepJson(*s);
    for (auto s = g_undone.rbegin(); s != g_undone.rend(); ++s) redo += (redo.empty() ? "" : ",") + stepJson(*s);
    for (auto c = g_closed.rbegin(); c != g_closed.rend(); ++c)
        closed += (closed.empty() ? "" : ",") + ("{\"window\":" + json_quote(c->id) + ",\"title\":" + json_quote(c->title) + ",\"by\":" + json_quote(c->who.actor) + "}");
    return "{\"undo\":[" + undo + "],\"redo\":[" + redo + "],\"closed\":[" + closed + "],\"kept\":" + std::to_string(kStepsMax) + "}";
}

std::string exec(TWwdosApp&, const std::string& name, const KV& kv, bool* handled) {
    *handled = true;
    auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    std::string action = get("action");
    if (name == "look_steps" || action == "state") return stateJson();
    if (!action.empty() && action != "undo" && action != "redo") return "err unknown action: " + action + " (undo, redo, state)";
    return turn(action.empty() ? name == "desk_redo" : action == "redo", get("by"));
}

void start(TWwdosApp&) { remember(); g_started = true; }
void tick(TWwdosApp&) {
    // What moved during this idle pass outside any command is the app's (a timer); log it before it is filed.
    { resident::WhoScope app(resident::Who{"app", resident::Source::App}); resident::settle(); }
    capture();
}

// Alt-Z and Alt-Y for the person, except in a terminal window: those keys belong to its program.
void afterEvent(TWwdosApp& app, TEvent& ev) {
    if (ev.what == evNothing) return;
    capture();   // two changes with no idle pass between them are still two steps
    if (ev.what != evKeyDown || (ev.keyDown.keyCode != kbAltZ && ev.keyDown.keyCode != kbAltY)) return;
    TDeskTop* d = TProgram::deskTop;
    auto* w = d ? dynamic_cast<TWindow*>(d->current) : nullptr;
    if (busy() || (w && resident::hooks().typeOf && resident::hooks().typeOf(w) == "terminal")) return;
    ww::featureRunAs(app, ev.keyDown.keyCode == kbAltZ ? "desk_undo" : "desk_redo", resident::eventWho());
    ev.what = evNothing;
}

}  // namespace

void capture() {
    if (!g_started || g_away || deskmosh::on()) return;   // the mosh throws windows about and puts them back itself
    auto wins = arrange::windows();
    for (TWindow* w : wins) if (w->state & sfDragging) return;   // a drag is one step, filed when it is let go
    std::vector<Raw> raw = rawNow();
    if (raw == g_raw) return;

    std::map<std::string, Place> places;
    std::vector<std::string> order;
    look(places, order);

    std::vector<Step> found;
    auto stepBy = [&](const resident::Who& who) -> Step& {
        for (auto& s : found) if (sameWho(s.who, who)) return s;
        found.push_back(Step{0, 0, who, {}, {}, {}});
        return found.back();
    };
    for (auto& kv : places) {
        auto had = g_places.find(kv.first);
        if (had == g_places.end() || had->second == kv.second) continue;
        stepBy(g_alone ? g_sender : arrange::changerOf(kv.first, {"moved ", "resized "})).changes.push_back(Change{had->second, kv.second});
    }
    std::vector<std::string> was = only(g_order, order), is = only(order, g_order);
    if (was != is) {
        // The log has no word for raising a window: it is whoever's click, key or command was the last act.
        resident::Who who{"app", resident::Source::App};
        if (!found.empty()) who = found.front().who;
        else {
            std::vector<resident::ActRecord> acts;
            resident::lastActs(20, acts);
            for (auto a = acts.rbegin(); a != acts.rend(); ++a)
                if (a->source != "app") { who.actor = a->actor; resident::parseSource(a->source, who.source); break; }
        }
        Step& s = stepBy(who);
        s.orderBefore = was;
        s.orderAfter = is;
    }
    for (auto& kv : g_places) {
        if (places.count(kv.first)) continue;
        g_closed.push_back(Closed{kv.first, kv.second.title, arrange::changerOf(kv.first, {"closed "}), clockMs()});
        if (g_closed.size() > kStepsMax) g_closed.pop_front();
    }
    g_places.swap(places);
    g_order.swap(order);
    g_raw.swap(raw);
    for (auto& s : found) file(std::move(s));
}

void setOff() {
    if (g_away) return;
    g_sender = resident::currentWho();
    g_away = true;
}

void arrived() {
    if (!g_away) return;
    g_away = false;
    g_alone = true;
    capture();
    g_alone = false;
}

}  // namespace deskundo

WW_DESK_FEATURE(desk_undo) {
    f.commands = {
        {"desk_undo", "Put the windows back where they were one step ago: place, size, stack, zoom. A step is one author's settled change (a drag, a tile, a batch). by=wib undoes only a step of wib's; action=state lists the steps with authors. A closed window cannot be reopened, and the answer says so", false},
        {"desk_redo", "Do again the step desk_undo last undid (by= as for desk_undo)", false},
        {"look_steps", "The steps desk_undo and desk_redo would take, with authors; reads only", false},
    };
    f.exec = deskundo::exec;
    f.menu = {{"~U~ndo desk step  Alt-Z", "desk_undo"}, {"~R~edo desk step  Alt-Y", "desk_redo"}};
    f.start = deskundo::start;
    f.tick = deskundo::tick;
    f.afterEvent = deskundo::afterEvent;
}
