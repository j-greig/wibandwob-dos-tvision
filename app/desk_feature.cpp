// The desk feature list (desk_feature.h).
#define Uses_TEvent
#define Uses_MsgBox
#include <tvision/tv.h>

#include "desk_feature.h"
#include "resident_senses.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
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
    // A menu item for a feature's own command is run here, while the event's author is known: the socket's
    // dispatcher would call the person a visitor.
    if (event.what == evCommand && event.message.command >= kFeatureMenuBase &&
        event.message.command < kFeatureMenuBase + featureMenuItems().size()) {
        std::string line = featureMenuItems()[event.message.command - kFeatureMenuBase].line;
        std::string name = line.substr(0, line.find(' '));
        for (auto& f : deskFeatures())
            if (f.exec && ownsCommand(f, name)) {
                event.what = evNothing;
                featureRunAs(app, line);
                break;
            }
    }
    for (auto& f : deskFeatures()) if (f.afterEvent) f.afterEvent(app, event);
}
void featuresStop(TWwdosApp& app) {
    for (auto& f : deskFeatures()) if (f.stop) f.stop(app);
}
void featuresScreenShow() {
    for (auto& f : deskFeatures()) if (f.screenShow) f.screenShow();
}
void featuresScreenLift() {
    auto& all = deskFeatures();
    for (auto f = all.rbegin(); f != all.rend(); ++f) if (f->screenLift) f->screenLift();
}

static bool ownsCommand(const DeskFeature& f, const std::string& name) {
    for (const auto& c : f.commands) if (name == c.name) return true;
    return false;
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

std::string featureRunAs(TWwdosApp& app, const std::string& line) {
    std::istringstream in(line);
    std::string name, word;
    std::map<std::string, std::string> kv;
    in >> name;
    while (in >> word) {
        size_t eq = word.find('=');
        if (eq == std::string::npos) continue;
        std::string v;
        for (size_t i = eq + 1; i < word.size(); ++i) {
            if (word[i] == '%' && i + 2 < word.size()) { v += (char)std::strtol(word.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
            else v += word[i];
        }
        kv[word.substr(0, eq)] = v;
    }
    resident::Who who = resident::eventWho();
    resident::WhoScope scope(who);
    std::string r = resident::modeGate(name, kv);
    if (r.empty()) {
        bool handled = false;
        r = featuresExec(app, name, kv, &handled);
        resident::addAct(who, line, "", r.rfind("err", 0) == 0 ? r : "ok");
        resident::settle();
    }
    if (r.rfind("err ", 0) == 0 && who.source == resident::Source::Console)
        messageBox(r.c_str() + 4, mfInformation | mfOKButton);
    return r;
}

// Built-in names and earlier features win; a clash is said once on stderr.
void featuresAppendCommands(std::vector<CommandCapability>& out) {
    for (const auto& f : deskFeatures())
        for (const auto& c : f.commands) {
            bool clash = false;
            for (const auto& have : out) if (!strcmp(have.name, c.name)) { clash = true; break; }
            if (clash) fprintf(stderr, "desk feature %s: command %s already exists, not added\n", f.name, c.name);
            else out.push_back(c);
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

const std::vector<DeskMenuItem>& featureMenuItems() {
    static std::vector<DeskMenuItem> items;
    static bool built = false;
    if (!built) {
        built = true;
        for (const auto& f : deskFeatures())
            for (const auto& m : f.menu)
                if (items.size() < 20) items.push_back(m);
    }
    return items;
}

}  // namespace ww
