#include "desk_app_make.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <vector>

#include "desk_app.h"
#include "shelf.h"
#include "window_type_registry.h"

namespace deskapp {
namespace {

using Words = std::vector<std::string>;

std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\n,.;:!?"), b = s.find_last_not_of(" \t\n,.;:!?");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::string sentence(std::string s) { if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]); return s; }
// Words of a sentence that go into a line of an app: nothing the language would read.
std::string plain(std::string s) {
    for (char& c : s) if (c == '"' || c == '{' || c == '}' || c == ':' || c == ';' || c == '\n' || c == '\r') c = ' ';
    return trim(s).substr(0, 60);
}
std::string quoted(const std::string& s) { return "\"" + plain(s) + "\""; }

struct Wish {
    std::string all, low;                 // as typed; in small letters with blanks round it
    std::vector<double> numbers;
    bool has(const char* w) const {       // whole words; "x*" is the start of a word
        std::string t = w;
        const bool start = t.back() == '*';
        if (start) t.pop_back();
        for (size_t p = 0; (p = low.find(t, p)) != std::string::npos; ++p) {
            const bool a = !std::isalnum((unsigned char)low[p - 1]), b = start || !std::isalnum((unsigned char)low[p + t.size()]);
            if (a && b) return true;
        }
        return false;
    }
    bool any(std::initializer_list<const char*> ws) const { for (const char* w : ws) if (has(w)) return true; return false; }
    double number(double otherwise, size_t n = 0) const { return n < numbers.size() ? numbers[n] : otherwise; }
};

const struct { const char* word; double n; } kNumbers[] = {
    {"one", 1}, {"two", 2}, {"three", 3}, {"four", 4}, {"five", 5}, {"six", 6}, {"seven", 7}, {"eight", 8}, {"nine", 9}, {"ten", 10}, {"twelve", 12}, {"fifteen", 15},
    {"twenty", 20}, {"twenty-five", 25}, {"thirty", 30}, {"forty", 40}, {"forty-five", 45}, {"fifty", 50}, {"sixty", 60}, {"ninety", 90}, {"hundred", 100}, {"half", 0.5}};

Wish read(const std::string& about) {
    Wish w;
    w.all = trim(about);
    w.low = " " + lower(w.all) + " ";
    std::string t;
    for (char c : w.low) {
        if (std::isalnum((unsigned char)c) || c == '-' || (c == '.' && !t.empty())) { t += c; continue; }
        while (!t.empty() && t.back() == '.') t.pop_back();
        if (!t.empty() && std::isdigit((unsigned char)t[0])) w.numbers.push_back(std::atof(t.c_str()));
        else for (const auto& n : kNumbers) if (t == n.word) w.numbers.push_back(n.n);
        t.clear();
    }
    return w;
}

// The part of the sentence after the first of these words, as it was typed.
std::string after(const Wish& w, std::initializer_list<const char*> ws) {
    for (const char* t : ws) {
        const std::string s = std::string(" ") + t + (std::string(t) == ":" ? "" : " ");
        size_t p = std::string(t) == ":" ? w.low.find(':') : w.low.find(s);
        if (p == std::string::npos) continue;
        p += std::string(t) == ":" ? 1 : s.size();
        return trim(w.all.substr(std::min(w.all.size(), p - 1)));
    }
    return "";
}
// "tea, coffee and a walk" as three things.
Words things(std::string s) {
    Words out;
    for (const char* t : {" and ", " or ", "\n", ";"}) for (size_t p; (p = lower(s).find(t)) != std::string::npos;) s.replace(p, std::string(t).size(), ",");
    for (size_t p = 0; p <= s.size() && out.size() < 40;) {
        size_t e = s.find(',', p);
        if (e == std::string::npos) e = s.size();
        const std::string one = plain(s.substr(p, e - p));
        if (!one.empty()) out.push_back(one);
        p = e + 1;
    }
    return out;
}
std::string listOf(const Words& ws) { std::string s; for (const auto& w : ws) s += (s.empty() ? " = " : ", ") + quoted(w); return s; }

// What the app is about, without the asking: "make me an app that counts cups of tea" -> "counts cups of tea".
std::string subject(const Wish& w) {
    std::string s = w.all;
    static const char* const asking[] = {"please ", "can you ", "could you ", "i want ", "i need ", "i would like ", "i'd like ", "give me ", "make me ", "make ", "build me ", "build ", "create ",
        "write me ", "write ", "an app ", "a app ", "app ", "a small ", "a little ", "a tiny ", "a simple ", "a window ", "a program ", "a tool ", "something ", "that ", "which ", "to ", "for ", "can ", "lets me ", "a ", "an ", "the "};
    for (bool more = true; more;) {
        more = false;
        for (const char* a : asking) { const std::string t = a; if (s.size() > t.size() && lower(s.substr(0, t.size())) == t) { s = trim(s.substr(t.size())); more = true; } }
    }
    const size_t p = s.find(':');
    return plain(p == std::string::npos || p < 3 ? s : s.substr(0, p));
}
std::string title(const Wish& w, const std::string& otherwise = "") {
    for (const char* t : {" called ", " named "}) {
        const size_t p = w.low.find(t);
        if (p != std::string::npos) return sentence(plain(w.all.substr(p - 1 + std::string(t).size())).substr(0, 30));
    }
    std::string s = otherwise.empty() ? subject(w) : otherwise;
    if (s.size() > 30) { s = s.substr(0, 30); const size_t p = s.rfind(' '); if (p != std::string::npos && p > 8) s = s.substr(0, p); }
    return sentence(s);
}

// A small drawing for a few things people time, count and list.
std::string art(const Wish& w) {
    static const struct { const char* words; const char* art; } kArt[] = {
        {"tea coffee cup cups brew", "      ) ) )\n     _______\n    |       |]\n    |       |\n     \\_____/"},
        {"plant plants water garden seed seeds", "       _\n    _ ( )_\n   ( `-|-'_)\n    `--|--'\n     [___]"},
        {"book books read reading", "     _______ _______\n    /   ~ ~ V ~ ~   \\\n   /  ~ ~ ~ | ~ ~ ~  \\\n   ---------^---------"},
        {"bread bake cake oven", "      ________\n     (  / / / )\n     |        |\n     |________|"},
        {"star stars sky moon", "    .    *       .\n  *    .    .  *\n     .   *       ."},
    };
    for (const auto& a : kArt) {
        std::string word;
        for (const char* p = a.words;; ++p) {
            if (*p && *p != ' ') { word += *p; continue; }
            if (w.has(word.c_str())) return "art\n" + std::string(a.art) + "\nend\n";
            word.clear();
            if (!*p) break;
        }
    }
    return "";
}

std::string number(double n) { return Value(n).text(); }

// ---------------------------------------------------------------- the shapes

struct Shape { const char* name; bool (*fits)(const Wish&); std::string (*text)(const Wish&); };

double seconds(const Wish& w, double otherwise) {
    if (w.numbers.empty()) return otherwise * 60;
    const double n = w.numbers[0];
    return std::max(1.0, w.any({"second", "seconds", "sec", "secs"}) ? n : w.any({"hour", "hours"}) ? n * 3600 : n * 60);
}

const Shape kShapes[] = {
    {"pomodoro", [](const Wish& w) { return w.any({"pomodoro", "focus timer", "work timer"}); }, [](const Wish& w) {
        return "app " + title(w, "Pomodoro") + "\nabout Work, then rest, then again.\nsize 38\ncan sound\nkeep work = " + number(w.number(25)) + "\nkeep rest = " + number(w.number(5, 1)) +
               "\nkeep done = 0\nlet left = work * 60\nlet going = 0\nlet resting = 0\ntext {if(resting, \"rest\", \"work\")}{if(going, \"\", \", stopped\")}\nbig {mmss(left)}\n"
               "meter left of if(resting, rest, work) * 60\ntext {repeat(\"* \", done)}\nbutton Start : going = 1\nbutton Stop : going = 0\nbutton Skip : left = 0\n"
               "every 1 if going : left = max(0, left - 1)\n"
               "when left == 0 : ring; done = done + if(resting, 0, 1); resting = not resting; left = if(resting, rest, work) * 60\nkey space : going = not going\n"; }},
    {"stopwatch", [](const Wish& w) { return w.any({"stopwatch", "stop watch", "lap", "laps", "how long"}); }, [](const Wish& w) {
        return "app " + title(w, "Stopwatch") + "\nabout How long something takes.\nsize 36\nlet t = 0\nlet going = 0\nlist laps\nbig {mmss(t)}\nbutton Go : going = 1\nbutton Stop : going = 0\n"
               "button Lap : add laps mmss(t)\nbutton Zero : t = 0; clear laps\nshow laps 5\nevery 1 if going : t = t + 1\nkey space : going = not going\n"; }},
    {"timer", [](const Wish& w) { return w.any({"timer", "countdown", "count down", "remind", "reminder", "alarm", "minutes", "steep", "egg"}); }, [](const Wish& w) {
        const double s = seconds(w, w.has("egg") ? 6 : w.has("tea") ? 4 : 10);
        std::string what = after(w, {"remind me to", "remind me about"});
        const size_t in = lower(what).find(" in ");
        if (in != std::string::npos) what = trim(what.substr(0, in));
        return "app " + title(w, what) + "\nabout Counts down and rings.\nsize 36\ncan sound\nkeep length = " + number(s) + "\nlet left = 0\n" + art(w) + "big {mmss(if(left > 0, left, length))}\nmeter left of length\n"
               "text {if(left > 0, \"counting\", if(rang, " + quoted(what.empty() ? "It is time." : sentence(what) + ".") + ", \"ready\"))}\nlet rang = 0\n"
               "button Start : left = length; rang = 0\nbutton Stop : left = 0\nbutton + : length = length + if(length < 60, 5, 60)\nbutton - : length = max(5, length - if(length <= 60, 5, 60))\n"
               "every 1 if left > 0 : left = left - 1; rang = 1 if left == 0; ring if left == 0\nkey space : left = if(left > 0, 0, length); rang = 0\n"; }},
    {"cards", [](const Wish& w) { return w.any({"flash card*", "flashcard*", "quiz", "learn", "test me"}) && w.all.find('=') != std::string::npos; }, [](const Wish& w) {
        Words front, back;
        for (const auto& t : things(after(w, {":", "on", "with"}))) { const size_t e = t.find('='); if (e != std::string::npos) { front.push_back(trim(t.substr(0, e))); back.push_back(trim(t.substr(e + 1))); } }
        return "app " + title(w, "Cards") + "\nabout One side, then the other.\nsize 40\nlist fronts" + listOf(front) + "\nlist backs" + listOf(back) +
               "\nlet n = 1\nlet turned = 0\nkeep right = 0\nkeep tried = 0\ngap\nbig {item(fronts, n)}\ngap\ntext {if(turned, item(backs, n), \"?\")}\ngap\nbutton Turn : turned = 1\n"
               "button I knew it : right = right + 1; tried = tried + 1; turned = 0; n = random(1, count(fronts))\nbutton Not yet : tried = tried + 1; turned = 0; n = random(1, count(fronts))\n"
               "text {right} of {tried}\nkey space : turned = not turned\n"; }},
    {"oracle", [](const Wish& w) { return w.any({"oracle", "8 ball", "eight ball", "8-ball", "fortune", "answers my question*", "yes or no"}); }, [](const Wish& w) {
        Words a = things(after(w, {":"}));
        if (a.size() < 2) a = {"yes", "no", "not yet", "ask the cat", "yes, slowly", "only on a Tuesday", "it already did", "look under the desk"};
        return "app " + title(w, "Oracle") + "\nabout Ask it something.\nsize 40\nlist answers" + listOf(a) + "\nlet said_it = \"...\"\nfield question Ask : said_it = pick(answers) if question != \"\"\ngap\nbig {said_it}\ngap\nbutton Ask : said_it = pick(answers)\n"; }},
    {"pick", [](const Wish& w) { return w.any({"dice", "die", "roll", "coin", "flip", "pick", "picker", "choose", "decide", "decides", "random"}); }, [](const Wish& w) {
        if (w.has("coin")) return "app " + title(w, "Coin") + "\nabout Heads or tails.\nsize 34\nlet side = \"?\"\nkeep heads = 0\nkeep tails = 0\nbig {side}\ngap\nbutton Flip : side = if(random(0, 1), \"heads\", \"tails\"); heads = heads + 1 if side == \"heads\"; tails = tails + 1 if side == \"tails\"\n"
                                          "text heads {heads}   tails {tails}\nkey space : side = if(random(0, 1), \"heads\", \"tails\"); heads = heads + 1 if side == \"heads\"; tails = tails + 1 if side == \"tails\"\n";
        if (w.any({"dice", "die", "roll"})) {
            const int many = w.has("two") || w.has("2") || (w.has("dice") && w.numbers.empty()) ? 2 : 1;
            const double sides = !w.numbers.empty() && w.numbers.back() > 2 ? w.numbers.back() : 6;
            const std::string roll = "a = random(1, sides); " + std::string(many == 2 ? "b = random(1, sides); add rolls a + \" + \" + b + \" = \" + (a + b)" : "add rolls a");
            return "app " + title(w, "Dice") + "\nabout Rolls " + (many == 2 ? "two dice" : "a die") + ".\nsize 34\nkeep sides = " + number(sides) + "\nlet a = 0\nlet b = 0\nlist rolls\nbig " + (many == 2 ? "{a}  {b}" : "{a}") +
                   "\nbutton Roll : " + roll + "\nbutton Clear : clear rolls\nshow rolls 5\nkey space : " + roll + "\n";
        }
        Words c = things(after(w, {":", "between", "from", "one of", "out of", "of"}));
        return "app " + title(w, "Pick one") + "\nabout Picks one for you.\nsize 40\nlist choices" + (c.size() > 1 ? listOf(c) : "") + "\nlet chosen = \"\"\nfield more Add : add choices more; more = \"\"\nshow choices 6\nbutton Pick : chosen = pick(choices)\ngap\nbig {chosen}\n"; }},
    {"bill", [](const Wish& w) { return w.any({"bill", "tip", "split"}); }, [](const Wish& w) {
        return "app " + title(w, "Split the bill") + "\nabout Who owes what.\nsize 36\nkeep bill = 40\nkeep people = " + number(std::max(1.0, w.number(2))) + "\nkeep tip = 10\nfield bill Bill\nfield people People\nfield tip Tip %\ngap\nbig {money(bill * (1 + tip / 100) / max(1, people))}\ntext for each of {people}, {money(bill * (1 + tip / 100))} in all\n"; }},
    {"convert", [](const Wish& w) { return w.any({"convert", "converter", "miles", "celsius", "fahrenheit", "kilos", "pounds", "inches"}); }, [](const Wish& w) {
        struct Unit { const char *a, *b, *there, *back, *word; };
        static const Unit u[] = {{"miles", "km", "x * 1.609344", "x / 1.609344", "mile*"}, {"celsius", "fahrenheit", "x * 9 / 5 + 32", "(x - 32) * 5 / 9", "celsius"}, {"celsius", "fahrenheit", "x * 9 / 5 + 32", "(x - 32) * 5 / 9", "fahrenheit"},
                                 {"inches", "cm", "x * 2.54", "x / 2.54", "inch*"}, {"pounds", "kilos", "x * 0.45359237", "x / 0.45359237", "pound*"}, {"kilos", "pounds", "x / 0.45359237", "x * 0.45359237", "kilo*"}};
        const Unit* k = &u[0];
        for (const auto& i : u) if (w.has(i.word)) { k = &i; break; }
        return "app " + title(w, sentence(k->a) + " and " + k->b) + "\nabout Turns " + k->a + " into " + k->b + ", and back.\nsize 38\nkeep x = 1\nlet other = 0\nfield x Number\ngap\nbig {round(if(other, " + k->back + ", " + k->there + "), 2)}\ntext {x} {if(other, \"" + k->b + "\", \"" + k->a + "\")} in {if(other, \"" +
               k->a + "\", \"" + k->b + "\")}\nbutton Other way : other = not other\n"; }},
    {"breathe", [](const Wish& w) { return w.any({"breathe", "breathing", "calm"}); }, [](const Wish& w) {
        const std::string n = number(std::max(2.0, std::min(20.0, w.number(4))));
        return "app " + title(w, "Breathe") + "\nabout In, and hold, and out.\nsize 34\nlet t = 0\nkeep n = " + n + "\ngap\nbig {if(floor(t / n) % 4 == 0, \"in\", if(floor(t / n) % 4 == 2, \"out\", \"hold\"))}\ngap\n"
               "meter if(floor(t / n) % 4 == 0, t % n + 1, if(floor(t / n) % 4 == 1, n, if(floor(t / n) % 4 == 2, n - t % n - 1, 0))) of n\nevery 1 : t = t + 1\nbutton Slower : n = n + 1; t = 0\nbutton Faster : n = max(2, n - 1); t = 0\n"; }},
    {"tracker", [](const Wish& w) { return w.any({"log", "diary", "journal", "track", "tracker", "record", "keep track"}); }, [](const Wish& w) {
        return "app " + title(w) + "\nabout Each line with its day.\nsize 46\nlist entries\nfield now Now : add entries date() + \" \" + clock() + \"  \" + now if now != \"\"; now = \"\"\nshow entries 10\ntext {count(entries)} so far\n"; }},
    {"count", [](const Wish& w) { return w.any({"count", "counts", "counter", "tally", "how many", "score"}); }, [](const Wish& w) {
        const std::string what = after(w, {"count", "counts", "counter for", "tally of", "tally", "how many", "score of", "score"});
        return "app " + title(w, what) + "\nabout Counts them, and starts again each day.\nsize 34\nkeep n = 0\nkeep best = 0\nkeep today = date()\n" + art(w) + "big {n}\ntext " + (what.empty() ? "so far" : plain(what)) + "{if(best > 0, \", most in a day \" + best, \"\")}\nbutton + : n = n + 1; best = max(best, n)\nbutton - : n = max(0, n - 1)\nbutton Zero : n = 0\n"
               "start : n = 0 if today != date(); today = date()\nkey space : n = n + 1; best = max(best, n)\n"; }},
    {"list", [](const Wish& w) { return w.any({"list", "todo", "to-do", "to do", "shopping", "checklist", "tasks", "chores", "packing"}); }, [](const Wish& w) {
        Words t = things(after(w, {":", "with"}));
        return "app " + title(w) + "\nabout Space ticks a line, Del takes it out.\nsize 40\nlist things" + (t.empty() ? "" : listOf(t)) + "\n" + art(w) + "field more Add : add things more; more = \"\"\nshow things 8\nmeter ticked(things) of max(1, count(things))\ntext {ticked(things)} of {count(things)} done\nbutton Clear done : drop things ticked\n"; }},
    {"buttons", [](const Wish& w) { return w.any({"button", "buttons", "opens", "open", "launcher", "launch"}); }, [](const Wish& w) {
        std::string s = "app " + title(w, "Buttons") + "\nabout Opens things.\nsize 40\ncan desk\n";
        int n = 0;
        for (const auto& t : all_window_type_specs()) {
            std::string words = t.type;
            std::replace(words.begin(), words.end(), '_', ' ');
            if (n < 8 && t.spawnable() && words != "app" && w.has(words.c_str()) && ww::scopeOf("open_" + std::string(t.type)) == ww::Scope::Desk) { s += "button " + sentence(words) + " : run open_" + t.type + "\n"; ++n; }
        }
        return n ? s + "button Tidy : run tile\n" : std::string(); }},
    {"clock", [](const Wish& w) { return w.any({"clock", "time", "date"}); }, [](const Wish& w) {
        return "app " + title(w, "Clock") + "\nabout What time it is.\nsize 34\ngap\nbig {clock()}\ngap\ntext {day()}, {date()}\nmeter second() of 60\n"; }},
};

}  // namespace

Made make(const std::string& about) {
    const Wish w = read(about);
    for (const auto& s : kShapes) {
        if (!s.fits(w)) continue;
        const std::string text = s.text(w);
        App a;
        if (text.empty() || !a.parse(text).empty()) continue;
        return Made{ww::slug(a.title).empty() ? "app" : ww::slug(a.title, 24), text, s.name, true};
    }
    const std::string t = title(w, w.all.empty() ? "Jotter" : "");
    return Made{ww::slug(t).empty() ? "app" : ww::slug(t, 24), "app " + (t.empty() ? "Jotter" : t) + "\nabout Somewhere to put it.\nsize 44\nlist notes\n" + art(w) + "field now Note : add notes now; now = \"\"\nshow notes 9\n", "jotter", false};
}

std::string prompt() {
    return "You write very small apps for WibWob-DOS, a text-mode desktop that looks like 1988. Reply with one app and nothing else: no explanation, no code fence.\n"
           "It must do what is wished for the first time it is opened, with real words in it, never placeholders. Keep it small: 6 to 25 lines. Prefer one big thing, one control and one line of text. "
           "Dry wit is welcome, exclamation marks are not. A drawing, when it helps, is yours and at most 8 rows of plain ASCII. Use only what is in this language.\n\n" + language();
}

std::string onlyApp(const std::string& reply) {
    size_t p = reply.compare(0, 4, "app ") == 0 ? 0 : reply.find("\napp ");
    if (p == std::string::npos) return reply;
    if (reply[p] == '\n') ++p;
    const size_t fence = reply.find("\n```", p);
    return reply.substr(p, fence == std::string::npos ? fence : fence - p + 1);
}

}  // namespace deskapp
