// Program Status Protocol (OSC 7501): parser, record store, scanner, encoder. See program_status.h.
#include "program_status.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace pstatus {

namespace {

const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

bool valueChar(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '.' || c == ',' || c == '+' || c == '/' || c == '=' || c == '-';
}

bool appChar(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '.' || c == '+' || c == '-';
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// Decoded UTF-8 text: no C0, DEL or C1 controls (C1 arrive as U+0080..U+009F = C2 80..C2 9F).
bool cleanText(const std::string& s) {
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = (unsigned char) s[i];
        if (c < 0x20 || c == 0x7f) return false;
        if (c == 0xc2 && i + 1 < s.size()) {
            unsigned char d = (unsigned char) s[i + 1];
            if (d >= 0x80 && d <= 0x9f) return false;
        }
    }
    return true;
}

bool validId(const std::string& id) {
    if (id.empty() || id.size() > 128) return false;
    int depth = 0;
    size_t start = 0;
    while (true) {
        size_t slash = id.find('/', start);
        std::string seg = id.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (seg.empty() || seg.size() > 32) return false;
        for (unsigned char c : seg) if (!appChar(c)) return false;
        if (++depth > 8) return false;
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return true;
}

bool beneath(const std::string& id, const std::string& parent) {
    if (parent.empty()) return true;
    return id == parent || (id.size() > parent.size() && id.compare(0, parent.size(), parent) == 0 &&
                            id[parent.size()] == '/');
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

}  // namespace

std::string base64Encode(const std::string& s) {
    std::string o;
    size_t i = 0;
    while (i + 2 < s.size()) {
        unsigned v = ((unsigned char) s[i] << 16) | ((unsigned char) s[i + 1] << 8) | (unsigned char) s[i + 2];
        o += kB64[v >> 18]; o += kB64[(v >> 12) & 63]; o += kB64[(v >> 6) & 63]; o += kB64[v & 63];
        i += 3;
    }
    if (i + 1 == s.size()) {
        unsigned v = (unsigned char) s[i] << 16;
        o += kB64[v >> 18]; o += kB64[(v >> 12) & 63]; o += "==";
    } else if (i + 2 == s.size()) {
        unsigned v = ((unsigned char) s[i] << 16) | ((unsigned char) s[i + 1] << 8);
        o += kB64[v >> 18]; o += kB64[(v >> 12) & 63]; o += kB64[(v >> 6) & 63]; o += '=';
    }
    return o;
}

bool base64Decode(const std::string& in, std::string& out) {
    out.clear();
    std::string s = in;
    while (!s.empty() && s.back() == '=') s.pop_back();
    if (in.size() - s.size() > 2) return false;
    if (s.size() % 4 == 1) return false;
    unsigned acc = 0;
    int bits = 0;
    for (unsigned char c : s) {
        const char* p = c ? strchr(kB64, c) : nullptr;
        if (!p) return false;
        acc = (acc << 6) | (unsigned) (p - kB64);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += (char) ((acc >> bits) & 0xff);
        }
    }
    return true;
}

bool parseBody(const std::string& rawBody, Report& out) {
    out = Report{};
    std::string body = trim(rawBody);
    if (body == "?") { out.query = true; return true; }
    if (body.size() + 8 > 4096) return false;   // ESC ] 7501 ; ... ESC \  over the cap
    std::map<std::string, std::string> kv;
    size_t start = 0;
    while (start <= body.size()) {
        size_t colon = body.find(':', start);
        std::string pair = body.substr(start, colon == std::string::npos ? std::string::npos : colon - start);
        start = colon == std::string::npos ? body.size() + 1 : colon + 1;
        size_t eq = pair.find('=');
        if (eq == std::string::npos) continue;            // malformed pair: skipped
        std::string k = trim(pair.substr(0, eq)), v = trim(pair.substr(eq + 1));
        if (k.empty() || k.size() > 16) { if (k.size() > 16) return false; continue; }
        bool ok = true;
        for (unsigned char c : k) if (c < 'a' || c > 'z') ok = false;
        for (unsigned char c : v) if (!valueChar(c)) ok = false;
        if (!ok) continue;
        kv[k] = v;                                        // last value wins
    }
    Record& r = out.rec;
    auto get = [&](const char* k) { auto it = kv.find(k); return it == kv.end() ? std::string() : it->second; };
    r.state = get("state");
    static const char* states[] = {"idle", "working", "done", "blocked", "error", "clear"};
    if (std::find_if(std::begin(states), std::end(states), [&](const char* s) { return r.state == s; }) == std::end(states))
        return false;
    if (kv.count("id")) {
        r.id = kv["id"];
        if (!validId(r.id)) return false;
    }
    if (r.state == "clear") return true;
    std::string kind = get("kind");
    if (r.state == "blocked" && (kind == "permission" || kind == "question" || kind == "auth")) r.kind = kind;
    std::string prog = get("progress");
    if ((r.state == "working" || r.state == "blocked") && !prog.empty() && prog.size() <= 3 &&
        std::all_of(prog.begin(), prog.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        int p = std::atoi(prog.c_str());
        if (p <= 100) r.progress = p;
    }
    std::string app = get("app");
    if (!app.empty() && app.size() <= 32 && std::all_of(app.begin(), app.end(), [](char c) { return appChar((unsigned char) c); }))
        r.app = app;
    else if (app.size() > 32) return false;
    if (kv.count("title")) {
        if (kv["title"].size() > 256) return false;
        if (!base64Decode(kv["title"], r.title) || r.title.size() > 192 || !cleanText(r.title)) return false;
    }
    if (kv.count("msg")) {
        if (kv["msg"].size() > 2732) return false;
        if (!base64Decode(kv["msg"], r.msg) || r.msg.size() > 2048 || !cleanText(r.msg)) return false;
    }
    return true;
}

std::string encode(const Record& r) {
    std::string b = "\x1b]7501;state=" + r.state;
    if (!r.id.empty()) b += ":id=" + r.id;
    if (r.state != "clear") {
        if (r.state == "blocked" && !r.kind.empty()) b += ":kind=" + r.kind;
        if ((r.state == "working" || r.state == "blocked") && r.progress >= 0 && r.progress <= 100)
            b += ":progress=" + std::to_string(r.progress);
        if (!r.app.empty()) b += ":app=" + r.app;
        if (!r.title.empty()) b += ":title=" + base64Encode(r.title.substr(0, 192));
        if (!r.msg.empty()) b += ":msg=" + base64Encode(r.msg.substr(0, 2048));
    }
    b += "\x1b\\";
    return b;
}

std::string queryReply() {
    return "\x1b]7501;?:states=idle,working,done,blocked,error:kinds=permission,question,auth\x1b\\";
}

bool Store::apply(const Record& in) {
    if (in.state == "clear") {
        bool changed = false;
        for (auto it = recs_.begin(); it != recs_.end();) {
            if (beneath(it->first, in.id)) { it = recs_.erase(it); changed = true; }
            else ++it;
        }
        // id-less clear removes the root as well (beneath("", "") is true above).
        if (changed) ++seq_;
        return changed;
    }
    auto it = recs_.find(in.id);
    if (it != recs_.end() && it->second == in) return false;
    if (it == recs_.end() && recs_.size() >= kMaxRecords) {
        auto oldest = std::min_element(recs_.begin(), recs_.end(),
            [](const std::pair<const std::string, Record>& a, const std::pair<const std::string, Record>& b) {
                return a.second.seq < b.second.seq; });
        recs_.erase(oldest);
    }
    Record r = in;
    r.seq = ++seq_;
    recs_[r.id] = r;
    return true;
}

bool Store::dropTransient() {
    bool changed = false;
    for (auto it = recs_.begin(); it != recs_.end();) {
        if (it->second.state == "working" || it->second.state == "blocked") { it = recs_.erase(it); changed = true; }
        else ++it;
    }
    if (changed) ++seq_;
    return changed;
}

bool Store::clearAll() {
    if (recs_.empty()) return false;
    recs_.clear();
    ++seq_;
    return true;
}

std::string Store::effectiveApp(const std::string& id) const {
    std::string cur = id;
    while (true) {
        auto it = recs_.find(cur);
        if (it != recs_.end() && !it->second.app.empty()) return it->second.app;
        if (cur.empty()) return "";
        size_t slash = cur.rfind('/');
        cur = slash == std::string::npos ? std::string() : cur.substr(0, slash);
    }
}

const Record* Store::headline() const {
    static const char* order[] = {"blocked", "error", "working", "done", "idle"};
    for (const char* st : order) {
        const Record* best = nullptr;
        for (auto& kv : recs_)
            if (kv.second.state == st && (!best || kv.second.seq > best->seq)) best = &kv.second;
        if (best) return best;
    }
    return nullptr;
}

void Scanner::finishOsc() {
    if (num_ == "7501") {
        if (!overflow_ && on7501) on7501(body_);
    } else if (num_ == "133") {
        if (!body_.empty() && body_[0] == 'A' && (body_.size() == 1 || body_[1] == ';') && onPrompt) onPrompt();
    }
    num_.clear();
    body_.clear();
    overflow_ = false;
}

void Scanner::feed(const char* data, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char) data[i];
        switch (st_) {
        case St::Ground:
            if (c == 0x1b) st_ = St::Esc;
            break;
        case St::Esc:
            if (c == ']') { st_ = St::OscNum; num_.clear(); body_.clear(); overflow_ = false; }
            else if (c == 'c') { st_ = St::Ground; if (onReset) onReset(); }
            else st_ = c == 0x1b ? St::Esc : St::Ground;
            break;
        case St::OscNum:
            if (c >= '0' && c <= '9' && num_.size() < 8) num_ += (char) c;
            else if (c == ';') st_ = (num_ == "7501" || num_ == "133") ? St::OscBody : St::Skip;
            else if (c == 0x07) { finishOsc(); st_ = St::Ground; }
            else if (c == 0x1b) st_ = St::SkipEsc;
            else st_ = St::Skip;
            break;
        case St::OscBody:
            if (c == 0x07) { finishOsc(); st_ = St::Ground; }
            else if (c == 0x1b) st_ = St::OscEsc;
            else if (body_.size() < 4096) body_ += (char) c;
            else overflow_ = true;
            break;
        case St::OscEsc:
            if (c == '\\') { finishOsc(); st_ = St::Ground; }
            else { num_.clear(); body_.clear(); st_ = c == ']' ? St::OscNum : St::Ground; }  // cut short: dropped
            break;
        case St::Skip:
            if (c == 0x07) st_ = St::Ground;
            else if (c == 0x1b) st_ = St::SkipEsc;
            break;
        case St::SkipEsc:
            st_ = c == ']' ? St::OscNum : St::Ground;
            if (st_ == St::OscNum) { num_.clear(); body_.clear(); overflow_ = false; }
            break;
        }
    }
}

std::string sentence(const Record& r, const std::string& app) {
    std::string who = !r.title.empty() ? r.title : !app.empty() ? app : std::string("a program");
    if (!r.title.empty() && !app.empty()) who = app + " (" + r.title + ")";
    std::string s;
    if (r.state == "working") s = who + " is working";
    else if (r.state == "idle") s = who + " is idle";
    else if (r.state == "done") s = who + " is done";
    else if (r.state == "error") s = who + " failed";
    else if (r.state == "blocked") {
        if (r.kind == "permission") s = who + " is waiting for permission";
        else if (r.kind == "question") s = who + " is waiting for an answer";
        else if (r.kind == "auth") s = who + " is waiting for a password or sign-in";
        else s = who + " is waiting on you";
    } else s = who + " is " + r.state;
    if (!r.msg.empty()) s += ": " + r.msg;
    if (r.progress >= 0) s += " (" + std::to_string(r.progress) + "%)";
    return s;
}

std::string toJson(const Record& r, const std::string& app) {
    std::string j = "{\"id\":\"" + jsonEsc(r.id) + "\",\"state\":\"" + jsonEsc(r.state) + "\"";
    if (!r.kind.empty()) j += ",\"kind\":\"" + jsonEsc(r.kind) + "\"";
    if (r.progress >= 0) j += ",\"progress\":" + std::to_string(r.progress);
    if (!app.empty()) j += ",\"app\":\"" + jsonEsc(app) + "\"";
    if (!r.title.empty()) j += ",\"title\":\"" + jsonEsc(r.title) + "\"";
    if (!r.msg.empty()) j += ",\"msg\":\"" + jsonEsc(r.msg) + "\"";
    j += ",\"sentence\":\"" + jsonEsc(sentence(r, app)) + "\"}";
    return j;
}

const char* mark(const Record& r, unsigned frame) {
    static const char* spin[] = {"◐", "◓", "◑", "◒"};
    if (r.state == "working") return spin[frame % 4];
    if (r.state == "blocked") return r.kind == "auth" ? "#" : r.kind == "permission" ? "!" : "?";
    if (r.state == "done") return "✓";
    if (r.state == "error") return "✗";
    return "";
}

}  // namespace pstatus
