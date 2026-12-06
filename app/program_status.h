// Program Status Protocol (OSC 7501, rev 0.4): what a program says it is doing (idle, working,
// blocked, done, error) and why. Spec: https://www.superlogical.com/rex/docs/build/program-status
//
// Both directions use this file. The desk reports its own state to the terminal it runs in
// (desk_status.cpp), and each desk terminal window reads the reports of the programs inside it
// (tvterm_view.cpp). Plain C++ with no Turbo Vision, so tests and the browser build can link it.
// Docs: docs/program-status.md.
#ifndef WW_PROGRAM_STATUS_H
#define WW_PROGRAM_STATUS_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace pstatus {

struct Record {
    std::string id;      // "" is the root record
    std::string state;   // idle working done blocked error
    std::string kind;    // permission question auth, blocked only ("" when absent)
    int progress = -1;   // 0..100 with working/blocked, -1 when absent
    std::string app;
    std::string title;   // decoded text
    std::string msg;     // decoded text
    uint64_t seq = 0;    // the store's update counter when it was last written
    bool operator==(const Record& o) const {
        return id == o.id && state == o.state && kind == o.kind && progress == o.progress &&
               app == o.app && title == o.title && msg == o.msg;
    }
    bool operator!=(const Record& o) const { return !(*this == o); }
};

// One report body (the bytes between "7501;" and ST). query is true for "?". A report that
// breaks a rule of the spec (limit, bad base64, control character, unknown state, bad id)
// returns false; state "clear" comes back as rec.state == "clear".
struct Report {
    bool query = false;
    Record rec;
};
bool parseBody(const std::string& body, Report& out);

std::string base64Encode(const std::string& s);
bool base64Decode(const std::string& s, std::string& out);

// The full sequence for a record, ESC ] 7501 ; ... ESC \  (state "clear" allowed).
std::string encode(const Record& r);
// The reply a supporting terminal gives to "?".
std::string queryReply();

// The records of one terminal. Each report replaces its record whole; clear removes a record and
// every record beneath it; at most kMaxRecords, the least recently updated going first.
class Store {
public:
    static const size_t kMaxRecords = 256;
    // Applies a parsed report; true when the set of records changed.
    bool apply(const Record& r);
    // The process exited or a new shell prompt began (OSC 133;A): working and blocked go.
    bool dropTransient();
    // A full reset (RIS): every record goes.
    bool clearAll();
    const std::map<std::string, Record>& records() const { return recs_; }
    bool empty() const { return recs_.empty(); }
    // app of the record or its nearest ancestor that has one.
    std::string effectiveApp(const std::string& id) const;
    // The record that best says what the terminal is doing: blocked, then error, working,
    // done, idle; the newest of a state wins. nullptr when there are none.
    const Record* headline() const;
    uint64_t version() const { return seq_; }
private:
    std::map<std::string, Record> recs_;
    uint64_t seq_ = 0;
};

// A Store shared between a terminal's reader thread (which applies reports) and the UI thread
// (which draws and describes them). version changes whenever the records do.
struct SharedStore {
    std::mutex m;
    Store store;
    uint64_t version() { std::lock_guard<std::mutex> g(m); return store.version(); }
    // A copy of every record with its effective app, root first.
    std::vector<std::pair<Record, std::string>> snapshot() {
        std::lock_guard<std::mutex> g(m);
        std::vector<std::pair<Record, std::string>> v;
        for (auto& kv : store.records()) v.push_back({kv.second, store.effectiveApp(kv.first)});
        return v;
    }
    bool headline(Record& out, std::string& app) {
        std::lock_guard<std::mutex> g(m);
        const Record* h = store.headline();
        if (!h) return false;
        out = *h;
        app = store.effectiveApp(h->id);
        return true;
    }
};

// Finds OSC 7501 (and OSC 133;A, RIS) in a byte stream that arrives in chunks of any size.
// Every other byte passes untouched: the scanner only watches.
class Scanner {
public:
    std::function<void(const std::string& body)> on7501;
    std::function<void()> onPrompt;   // OSC 133 ; A
    std::function<void()> onReset;    // ESC c
    void feed(const char* data, size_t n);
private:
    enum class St { Ground, Esc, OscNum, OscBody, OscEsc, Skip, SkipEsc } st_ = St::Ground;
    std::string num_, body_;
    bool overflow_ = false;
    void finishOsc();
};

// One line for people: "claude-code is waiting for permission: Apply 3 changes? (40%)".
std::string sentence(const Record& r, const std::string& app);
// JSON object for one record (app is the effective app).
std::string toJson(const Record& r, const std::string& app);
// A one-cell mark for a state ("" for idle): working spins through frame.
const char* mark(const Record& r, unsigned frame);

}  // namespace pstatus

#endif
