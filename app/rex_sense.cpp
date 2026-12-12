// Events from the person's Rex workspace as a sense for the residents. See rex_sense.h.
#include "rex_sense.h"

#include "desk_status.h"
#include "program_status.h"
#include "resident_life.h"
#include "resident_senses.h"

#include <algorithm>
#include <chrono>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <sstream>

namespace rexsense {

namespace {

struct Block {
    std::string block, session, label, state, kind, app, msg;
    int exit = 0;
    bool exited = false;
    long long ms = 0;
};

std::function<void(const std::string&)> g_say;
std::map<std::string, Block> g_blocks;   // by block id
long long g_lastRemark = -1000000;

long long nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

std::string get(const std::map<std::string, std::string>& kv, const char* k) {
    auto it = kv.find(k);
    return it == kv.end() ? std::string() : it->second;
}

std::string jsonEsc(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char) c; }
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char) c;
    }
    return o;
}

// Text from outside goes into the Feed and Scramble's window: no control characters, one line.
std::string clean(const std::string& s, size_t max = 160) {
    std::string o;
    for (unsigned char c : s) if (c >= 0x20 && c != 0x7f) o += (char) c;
    if (o.size() > max) o = o.substr(0, max - 3) + "...";
    return o;
}

std::string where(const Block& b) {
    std::string w = b.label.empty() ? std::string("a terminal") : "\"" + b.label + "\"";
    if (!b.session.empty()) w += " in " + b.session;
    return w;
}

void remark(const std::string& line) {
    long long t = nowMs();
    if (t - g_lastRemark < 4000) return;   // the spec asks terminals to rate-limit what records cause
    g_lastRemark = t;
    if (g_say) g_say(line);
}

}  // namespace

void setSay(std::function<void(const std::string&)> say) { g_say = std::move(say); }

std::string event(const std::map<std::string, std::string>& kv) {
    std::string kind = get(kv, "kind");
    std::string id = clean(get(kv, "block"), 80);
    // Build the event from a copy. A close removes the stored block before
    // publishing, and session events and ignored reports never create one.
    auto existing = g_blocks.find(id);
    Block b = existing == g_blocks.end() ? Block{} : existing->second;
    bool closed = false;
    b.block = id;
    if (kv.count("session")) b.session = clean(get(kv, "session"), 40);
    if (kv.count("label")) b.label = clean(get(kv, "label"), 40);
    b.ms = nowMs();
    std::string sentence;
    std::string line;    // what Scramble says, when it is worth saying
    bool wake = false;
    if (kind == "status") {
        pstatus::Record r;
        r.state = get(kv, "state");
        r.kind = get(kv, "status_kind");
        r.app = clean(get(kv, "app"), 32);
        r.msg = clean(get(kv, "msg"));
        std::string p = get(kv, "progress");
        if (!p.empty()) r.progress = std::atoi(p.c_str());
        if (r.app == "wibwob") return "{\"ok\":true,\"ignored\":\"the desk's own status\"}";
        if (r.state == "clear" || r.state.empty()) {
            b.state.clear(); b.msg.clear(); b.kind.clear();
            sentence = "status cleared in " + where(b);
        } else {
            b.state = r.state; b.kind = r.kind; b.app = r.app; b.msg = r.msg;
            sentence = pstatus::sentence(r, r.app) + " (" + where(b) + ")";
            if (r.state == "blocked") {
                wake = true;
                line = "(・_・) " + (r.app.empty() ? std::string("something") : r.app) + " in " + where(b) +
                       " is waiting on you" + (r.msg.empty() ? std::string(".") : ": " + r.msg);
            } else if (r.state == "error") {
                wake = true;
                line = "(╥﹏╥) " + (r.app.empty() ? std::string("something") : r.app) + " failed in " + where(b) +
                       (r.msg.empty() ? std::string(".") : ": " + r.msg);
            } else if (r.state == "done") {
                line = "(•̀ᴗ•́)و " + (r.app.empty() ? std::string("a job") : r.app) + " finished in " + where(b) +
                       (r.msg.empty() ? std::string(".") : ": " + r.msg);
            }
        }
    } else if (kind == "exit") {
        b.exited = true;
        b.exit = std::atoi(get(kv, "exit").c_str());
        sentence = "the program in " + where(b) + " exited" + (b.exit ? " with status " + std::to_string(b.exit) : "");
        if (b.exit != 0) {
            wake = true;
            line = "(°ロ°) " + where(b) + " stopped with exit " + std::to_string(b.exit) + ".";
        }
    } else if (kind == "bell") {
        sentence = "bell in " + where(b);
        line = "(°o°) ding! from " + where(b) + ".";
    } else if (kind == "block" || kind == "window" || kind == "session") {
        std::string what = clean(get(kv, "what"), 20);   // created | closed | destroyed
        sentence = kind + " " + what + ": " + where(b);
        closed = what == "closed" || what == "destroyed";
    } else {
        return "err kind is status, exit, bell, block, window or session";
    }
    if (!id.empty()) {
        if (closed) g_blocks.erase(id);
        else g_blocks[id] = b;
    }
    resident::addAct(resident::Who{"rex", resident::Source::App}, sentence, "", "rex event");
    std::string j = "{\"kind\":\"" + jsonEsc(kind) + "\",\"block\":\"" + jsonEsc(id) + "\",\"session\":\"" +
                    jsonEsc(b.session) + "\",\"label\":\"" + jsonEsc(b.label) + "\",\"sentence\":\"" + jsonEsc(sentence) + "\"}";
    deskstatus::publish("rex_event", j);
    if (wake) life::wakeFor("rex", "an outside program needs the person");
    if (!line.empty()) remark(line);
    return "{\"ok\":true,\"sentence\":\"" + jsonEsc(sentence) + "\"}";
}

std::string world(const std::map<std::string, std::string>&) {
    std::vector<const Block*> v;
    for (auto& kv : g_blocks) v.push_back(&kv.second);
    std::sort(v.begin(), v.end(), [](const Block* a, const Block* b) { return a->ms > b->ms; });
    std::ostringstream os;
    os << "{\"blocks\":[";
    bool first = true;
    long long t = nowMs();
    for (const Block* b : v) {
        if (!first) os << ",";
        first = false;
        os << "{\"block\":\"" << jsonEsc(b->block) << "\",\"session\":\"" << jsonEsc(b->session) << "\",\"label\":\""
           << jsonEsc(b->label) << "\",\"state\":\"" << jsonEsc(b->state) << "\",\"app\":\"" << jsonEsc(b->app)
           << "\",\"msg\":\"" << jsonEsc(b->msg) << "\",\"exited\":" << (b->exited ? "true" : "false")
           << ",\"exit\":" << b->exit << ",\"seconds_ago\":" << (t - b->ms) / 1000 << "}";
    }
    os << "]}";
    return os.str();
}

}  // namespace rexsense
