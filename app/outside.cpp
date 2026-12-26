// State from outside: outside.h, docs/sources.md.
#include "outside.h"

#include <ctime>
#include <map>

#include "command_params.h"
#include "core/json_utils.h"
#include "desk_feature.h"

namespace outside {
namespace {
using KV = std::map<std::string, std::string>;
const size_t kMostSources = 16, kMostEvents = 5000;
std::map<std::string, std::vector<Event>> g_heard;
unsigned g_revision = 0;

bool word(const std::string& s, size_t most) {
    if (s.empty() || s.size() > most) return false;
    for (unsigned char c : s) if (!std::isalnum(c) && c != '.' && c != '-' && c != '_') return false;
    return true;
}
std::string q(const std::string& s) { return "\"" + json_escape(s) + "\""; }

std::string hear(TWwdosApp& app, const Params& p) {
    Event e;
    e.from = p.str("from", "outside"); e.what = p.str("what"); e.of = p.str("of"); e.to = p.str("to");
    e.value = p.str("value").substr(0, 200);
    e.at = std::atoll(p.str("at", "0").c_str());
    e.n = std::atoll(p.str("n", "0").c_str());
    if (!word(e.from, 24) || !word(e.what, 24) || (!e.of.empty() && !word(e.of, 24)) || (!e.to.empty() && !word(e.to, 24))) return "err from, what, of and to are words of 24 letters at most";
    if (!g_heard.count(e.from) && g_heard.size() >= kMostSources) return "err " + std::to_string(kMostSources) + " sources are enough";
    auto& list = g_heard[e.from];
    if (e.what == "again") { list.clear(); ++g_revision; return "ok"; }   // it was not so: what was told is taken back, and comes again
    const long long last = list.empty() ? 0 : list.back().n;
    if (!e.n) e.n = last + 1;
    if (e.n <= last) return "ok already";
    if (!e.at) e.at = now();
    if (list.size() >= kMostEvents) return "err this source has told enough";
    list.push_back(e);
    ++g_revision;
    // Windows follow it by the desk's own wires (docs/crossings.md): wire key=<what> to=... run='... {}'
    const std::string v = !e.value.empty() ? e.value : e.of;
    if (word(v, 24)) ww::deskRun(app, "gap_value", {{"key", e.what}, {"value", v}, {"by", e.from}, {"n", std::to_string(e.n)}});
    return "ok";
}

std::string state() {
    std::string out = "{\"sources\":[";
    const char* comma = "";
    for (const auto& s : g_heard) {
        out += comma + ("{\"from\":" + q(s.first)) + ",\"heard\":" + std::to_string(s.second.size()) + ",\"n\":" + std::to_string(s.second.empty() ? 0 : s.second.back().n) + ",\"last\":[";
        for (size_t i = s.second.size() > 5 ? s.second.size() - 5 : 0, k = 0; i < s.second.size(); ++i, ++k) {
            const Event& e = s.second[i];
            out += (k ? "," : "") + ("{\"what\":" + q(e.what)) + ",\"of\":" + q(e.of) + ",\"to\":" + q(e.to) + ",\"value\":" + q(e.value) + ",\"at\":" + std::to_string(e.at) + ",\"n\":" + std::to_string(e.n) + "}";
        }
        out += "]}";
        comma = ",";
    }
    return out + "]}";
}

std::string exec(TWwdosApp& app, const std::string& name, const KV& kv, bool* handled) {
    *handled = name == "outside" || name == "outside_state";
    return name == "outside" ? hear(app, Params(kv)) : *handled ? state() : "";
}
}  // namespace

const std::vector<Event>& heard(const std::string& from) {
    static const std::vector<Event> none;
    const auto it = g_heard.find(from);
    return it == g_heard.end() ? none : it->second;
}
unsigned revision() { return g_revision; }
long long now() { return (long long)std::time(nullptr); }
}  // namespace outside

WW_DESK_FEATURE(outside) {
    f.commands = {{"outside", "Something happened outside this desk: from=<source> what=<word> [of= to= value= at=<seconds> n=<its number>]. Told in order, each once; what=again takes back all that source said. Wires follow it: wire key=<what>", true},
                  {"outside_state", "The sources this desk hears of and the last five things each told", false}};
    f.exec = outside::exec;
}
