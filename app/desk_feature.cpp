// The desk feature list (desk_feature.h).
#define Uses_TEvent
#define Uses_MsgBox
#include <tvision/tv.h>

#include "desk_feature.h"
#include "glass.h"

#include "api_ipc.h"

#include <cstdio>
#include <cctype>
#include <cstring>
#include <list>
#include <set>
#include <sstream>

namespace ww {

std::vector<DeskFeature>& deskFeatures() {
    static std::vector<DeskFeature> features;
    return features;
}

bool addDeskFeature(const char* name, void (*fill)(DeskFeature&)) {
    DeskFeature f;
    f.name = name;
    fill(f);
    deskFeatures().push_back(std::move(f));
    return true;
}

void featuresStart(TWwdosApp& app) {
    get_command_capabilities();   // names that clash are refused now, not at the first question about commands
    for (auto& f : deskFeatures()) if (f.start) f.start(app);
}
void featuresTick(TWwdosApp& app) {
    for (auto& f : deskFeatures()) if (f.tick) f.tick(app);
}

static bool ownsCommand(const DeskFeature& f, const std::string& name) {
    for (const auto& c : f.commands) if (name == c.name) return true;
    return false;
}

void featuresAfterEvent(TWwdosApp& app, TEvent& event) {
    for (auto& f : deskFeatures()) if (f.afterEvent) f.afterEvent(app, event);
}
void featuresStop(TWwdosApp& app) {
    for (auto& f : deskFeatures()) if (f.stop) f.stop(app);
}
bool featuresGiveEvent(TEvent& event) {
    for (auto& f : deskFeatures()) if (f.giveEvent && f.giveEvent(event)) return true;
    return false;
}
std::map<std::string, std::string> featuresKeep(TWindow* w) {
    for (auto& f : deskFeatures())
        if (f.keep) { auto kept = f.keep(w); if (!kept.empty()) return kept; }
    return {};
}
std::map<std::string, std::string> featuresKeepDesk() {
    std::map<std::string, std::string> out;
    for (auto& f : deskFeatures()) if (f.keepDesk) { auto kept = f.keepDesk(); if (!kept.empty()) out[f.name] = kept; }
    return out;
}
void featuresOpenDesk(TWwdosApp& app, const std::map<std::string, std::string>& kept, const std::map<std::string, std::string>& ids) {
    for (auto& f : deskFeatures()) if (f.openDesk) { auto k = kept.find(f.name); f.openDesk(app, k == kept.end() ? "" : k->second, ids); }
}
void featuresScreenShow() {
    glass::look();      // a film asks for the screen between two flushes; just after one this finds nothing changed
    for (auto& f : deskFeatures()) if (f.screenShow) f.screenShow();
}
void featuresScreenLift() {
    auto& all = deskFeatures();
    for (auto f = all.rbegin(); f != all.rend(); ++f) if (f->screenLift) f->screenLift();
}

bool featuresSay(const std::string& name, const std::map<std::string, std::string>& kv, std::string& line) {
    for (auto& f : deskFeatures())
        if (f.says && ownsCommand(f, name)) { line = f.says(name, kv); return true; }
    return false;
}

std::string featuresExec(TWwdosApp& app, const std::string& name,
                         const std::map<std::string, std::string>& kv, bool* handled) {
    for (auto& f : deskFeatures()) {
        if (!f.exec || !ownsCommand(f, name)) continue;
        bool h = false;
        std::string r = f.exec(app, name, kv, &h);
        if (h) { *handled = true; return r; }
    }
    return "";
}

std::map<std::string, std::string> commandWords(const std::string& line, std::string& name) { return parse_line("cmd:" + line, name); }

std::string featureRunAs(TWwdosApp& app, const std::string& line, const resident::Who& who) {
    std::string name;
    const auto kv = commandWords(line, name);
    // The Laws of Jam are not asked here: they were when the resident's resident_menu came in, and that act
    // would now hold back its own item in FOLLOW.
    resident::WhoScope scope(who);
    std::string r = exec_registry_command(app, name, kv);
    resident::addAct(who, line, "", r.rfind("err", 0) == 0 ? r : "ok");
    resident::commandRan(name, kv, who, r);
    resident::settle();
    if (r.rfind("err ", 0) == 0 && who.source == resident::Source::Console)
        messageBox(r.c_str() + 4, mfInformation | mfOKButton);
    return r;
}

// Built-in names and earlier features win. The later one loses the name for good, so its words for the act log
// are not used for somebody else's command; the clash is said once on stderr.
void featuresAppendCommands(std::vector<CommandCapability>& out) {
    for (auto& f : deskFeatures()) {
        std::vector<CommandCapability> kept;
        for (const auto& c : f.commands) {
            bool clash = false;
            for (const auto& have : out) if (!strcmp(have.name, c.name)) { clash = true; break; }
            if (clash) { fprintf(stderr, "desk feature %s: command %s already exists, not added\n", f.name, c.name); continue; }
            out.push_back(c);
            kept.push_back(c);
        }
        f.commands.swap(kept);
    }
}

void featuresAppendWindowTypes(std::vector<WindowTypeSpec>& out) {
    for (const auto& f : deskFeatures())
        for (const auto& t : f.windowTypes) {
            bool clash = false;
            for (const auto& have : out) if (!strcmp(have.type, t.type)) { clash = true; break; }
            if (clash) fprintf(stderr, "desk feature %s: window type %s already exists, not added\n", f.name, t.type);
            else out.push_back(t);
        }
}

// Each letter opens one item: the first feature that marks a letter keeps it, and an item left without one gets the
// first free letter of its label, if there is any.
static void shareLetters(std::vector<DeskMenuItem>& items) {
    static std::list<std::string> labels;
    std::set<char> taken;
    auto claim = [&](char c) { return std::isalpha((unsigned char)c) && taken.insert((char)std::tolower((unsigned char)c)).second; };
    std::vector<DeskMenuItem*> without;
    for (auto& m : items) {
        const char* mark = strchr(m.label, '~');
        if (!mark || !claim(mark[1])) without.push_back(&m);
    }
    for (auto* m : without) {
        std::string label;
        for (const char* c = m->label; *c; ++c) if (*c != '~') label += *c;
        for (size_t i = 0; i < label.size() && label.compare(i, 2, "  ") != 0; ++i)     // two spaces: a key's name follows
            if (claim(label[i])) { label.insert(i + 1, "~"); label.insert(i, "~"); break; }
        labels.push_back(label);
        m->label = labels.back().c_str();
    }
}

const std::vector<DeskMenuItem>& featureMenuItems() {
    static std::vector<DeskMenuItem> items;
    static bool built = false;
    if (!built) {
        built = true;
        for (const auto& f : deskFeatures())
            for (const auto& m : f.menu)
                if (items.size() < 80) items.push_back(m);
                else fprintf(stderr, "desk feature %s: no menu number left for %s (kFeatureMenuBase)\n", f.name, m.label);
        shareLetters(items);
    }
    return items;
}

}  // namespace ww
