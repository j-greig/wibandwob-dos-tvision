#include "chat_speech.h"
#include "llm/base/command_pipe.h"
#include "llm/base/path_search.h"

#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

namespace {

struct Spoken { std::string voice; int rate; std::string text; };

bool canSpeak() { return !ww_find_on_path("say").empty(); }

bool repliesOn() {
    static const bool on = [] {
        const char* env = std::getenv("WIBWOB_TTS");
        const std::string v = env ? env : "";
        return !(v == "0" || v == "off" || v == "false" || v == "no");
    }();
    return on;
}

std::string trimmed(const std::string& s) {
    const char* spaces = " \t\n\v\f\r";
    const size_t from = s.find_first_not_of(spaces);
    return from == std::string::npos ? "" : s.substr(from, s.find_last_not_of(spaces) - from + 1);
}

// Takes the first `part` out of s; false when it is not there.
bool cut(std::string& s, const std::string& part) {
    const size_t at = s.find(part);
    if (at != std::string::npos) s.erase(at, part.size());
    return at != std::string::npos;
}

// The lines worth hearing: no code fences, no very long lines, no lines that are mostly drawing.
std::vector<std::string> speakable(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    std::string line;
    bool inFence = false;
    while (std::getline(in, line)) {
        const std::string t = trimmed(line);
        if (t.compare(0, 3, "```") == 0 || t.compare(0, 3, "---") == 0) {
            inFence = !inFence;
            continue;
        }
        if (inFence || line.empty() || line.size() > 120) continue;
        int alphaNum = 0;
        for (unsigned char c : line) if (std::isalnum(c)) ++alphaNum;
        if (alphaNum >= (int) (line.size() * 0.3)) out.push_back(line);
    }
    return out;
}

// say names a voice it does not have on stderr, and speaks in the default one.
bool voiceWorks(const std::string& voice) {
    FILE* p = popen(("say -v " + shell_quote(voice) + " \"\" 2>&1 >/dev/null").c_str(), "r");
    if (!p) return false;
    std::string said;
    char buf[256];
    while (fgets(buf, sizeof buf, p)) said += buf;
    pclose(p);
    return said.find("Could not retrieve voice") == std::string::npos;
}

// The first voice this Mac has: the Eloquence voices (Sandy, Grandpa) need Apple silicon.
std::string firstVoice(const std::vector<std::string>& wanted) {
    for (const auto& v : wanted) if (voiceWorks(v)) return v;
    return wanted.back();
}

const std::pair<std::string, std::string>& voices() {   // Wib's, Wob's
    static const std::pair<std::string, std::string> both(
        firstVoice({"Sandy", "Daniel"}), firstVoice({"Grandpa (English (UK))", "Fiona (Enhanced)"}));
    return both;
}

// One after another in the background, so Wib and Wob never talk over each other.
void speak(std::vector<Spoken> lines) {
    std::thread([lines]() {
        for (const auto& l : lines) {
            const std::string cmd = "say -v " + shell_quote(l.voice) + " -r " + std::to_string(l.rate) + " -- " +
                                    shell_quote(l.text);
            std::system(cmd.c_str());
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
    }).detach();
}

}  // namespace

namespace speech {

void sayAsPerson(const std::string& text) {
    std::string words;
    for (const auto& line : speakable(text)) words += line + "\n";
    if (!words.empty() && canSpeak()) speak({{"Daniel", 190, words}});
}

void sayReply(const std::string& text) {
    const std::vector<std::string> heard = speakable(text);
    if (heard.empty() || !repliesOn() || !canSpeak()) return;

    const std::string wibTag = "つ◕‿◕‿⚆༽つ";
    const std::string wobTag = "つ⚆‿◕‿◕༽つ";

    // The marks that say who is speaking, in the order they are taken out of the words.
    const std::pair<const char*, bool> marks[] = {   // the mark, whether it is Wib's
        {"**Wib**", true}, {"**Wob**", false}, {"*Wib*", true}, {"*Wob*", false},
        {"Wib:", true},    {"Wob:", false},    {"[Wib]", true}, {"[Wob]", false}};
    const std::string& wib = voices().first;
    const std::string& wob = voices().second;

    std::vector<Spoken> lines;
    std::string voice = wob;   // stays with whoever spoke last, so a paragraph keeps its voice
    for (const auto& line : heard) {
        std::string words = line;
        if (cut(words, wibTag)) voice = wib;
        else if (cut(words, wobTag)) voice = wob;
        else {
            bool isWib = false, isWob = false;
            for (const auto& m : marks)
                if (line.find(m.first) != std::string::npos) (m.second ? isWib : isWob) = true;
            if (isWib) voice = wib;
            else if (isWob) voice = wob;
        }
        for (const auto& m : marks) cut(words, m.first);
        words = trimmed(words);
        if (!words.empty()) lines.push_back({voice, 205, words});
    }
    if (!lines.empty()) speak(lines);
}

}  // namespace speech
