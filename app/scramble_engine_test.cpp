/*---------------------------------------------------------*/
/*   scramble_engine_test.cpp - ctest for engine           */
/*---------------------------------------------------------*/

#include "scramble_engine.h"
#include "command_registry.h"
#include "resident_hands.h"
#include "resident_senses.h"

#include <iostream>
#include <string>
#include <cstdlib>

// The engine lists the commands it is given; the app's registry is the real source.
const std::vector<CommandCapability>& get_command_capabilities() {
    static const std::vector<CommandCapability> some = {
        {"cascade", "Cascade the windows", false}, {"open_scramble", "Show Scramble", false},
        {"scramble_pet", "Pet her", false}};
    return some;
}
// No desk around the engine: nobody to answer to, nothing logged.
namespace resident {
Who currentWho() { return Who(); }
std::string standingOf(const Who&) { return ""; }
std::string stampInstruction(const std::string& text, const std::string&) { return text; }
void addAct(const Who&, const std::string&, const std::string&, const std::string&, uint64_t, const std::string&) {}
std::string takeActs(const std::string& reply, const std::string&, std::vector<std::string>&) { return reply; }
std::string deskForPrompt() { return ""; }
}

static int failures = 0;

static void check(const char* name, bool cond) {
    if (cond) {
        std::cout << "  PASS: " << name << "\n";
    } else {
        std::cerr << "  FAIL: " << name << "\n";
        failures++;
    }
}

static bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

int main() {
    std::srand(42);

    std::cout << "=== ScrambleEngine Tests ===\n\n";

    // --- Slash command tests ---
    std::cout << "[Slash: /help]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        std::string r = engine.ask("/help");
        check("/help returns non-empty", !r.empty());
        check("/help mentions /who", contains(r, "/who"));
        check("/help mentions /cmds", contains(r, "/cmds"));
        check("/help has kaomoji", contains(r, "(=^..^=)") || contains(r, "ᐟ\\"));
    }

    std::cout << "\n[Slash: /who]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        std::string r = engine.ask("/who");
        check("/who returns non-empty", !r.empty());
        check("/who mentions scramble", contains(r, "scramble"));
        check("/who has kaomoji", contains(r, "(=^..^=)") || contains(r, "ᐟ\\"));
    }

    std::cout << "\n[Slash: /cmds]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        std::string r = engine.ask("/cmds");
        check("/cmds returns non-empty", !r.empty());
        check("/cmds mentions cascade", contains(r, "cascade"));
        check("/cmds mentions open_scramble", contains(r, "open_scramble"));
        check("/cmds mentions scramble_pet", contains(r, "scramble_pet"));
        check("/cmds has kaomoji", contains(r, "(=^..^=)") || contains(r, "ᐟ\\"));
    }

    std::cout << "\n[Slash: unknown command]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        std::string r = engine.ask("/nope");
        check("unknown slash returns non-empty", !r.empty());
        check("unknown slash mentions /help", contains(r, "/help"));
    }

    std::cout << "\n[Slash: aliases]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        std::string help1 = engine.ask("/help");
        std::string help2 = engine.ask("/h");
        std::string help3 = engine.ask("/?");
        check("/h same as /help", help1 == help2);
        check("/? same as /help", help1 == help3);

        std::string cmds1 = engine.ask("/cmds");
        std::string cmds2 = engine.ask("/commands");
        check("/commands same as /cmds", cmds1 == cmds2);
    }

    // --- Free text without Haiku key ---
    std::cout << "\n[LLM: no key fallback]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        // No API key set in test environment
        if (!engine.hasLLM()) {
            std::string r = engine.ask("hello cat");
            check("no-key returns non-empty fallback", !r.empty());
        } else {
            check("haiku available (skip no-key test)", true);
        }
    }

    // --- Haiku client unit tests ---
    std::cout << "\n[Haiku: unavailable without key]\n";
    {
        ScrambleHaikuClient client;
        check("unavailable without configure()", !client.isAvailable());
        check("canCall false without key", !client.canCall());
        check("ask returns empty without key", client.ask("test").empty());
    }

    std::cout << "\n[Haiku: rate limiter]\n";
    {
        ScrambleHaikuClient client;
        client.markCalled();
        check("canCall false after markCalled (no key)", !client.canCall());
    }

    // --- Idle observations ---
    std::cout << "\n[Engine: idle observations]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        std::string r = engine.idleObservation();
        check("idle returns non-empty", !r.empty());
        check("idle has kaomoji or emote", contains(r, "(=^") || contains(r, "ᐟ\\") || contains(r, "*"));
    }

    // --- Voice filter (applied to Haiku output) ---
    std::cout << "\n[Engine: voice filter]\n";
    {
        ScrambleEngine engine;
        engine.init(".");
        // Slash commands are pre-filtered; test idle (which is pre-lowercase already)
        std::string r = engine.ask("/who");
        bool hasUpper = false;
        for (size_t i = 0; i < r.size() && r[i] >= 0; ++i) {
            if (r[i] >= 'A' && r[i] <= 'Z') hasUpper = true;
        }
        check("/who response has no uppercase ASCII", !hasUpper);
    }

    std::cout << "\n=== Results: " << (failures == 0 ? "ALL PASSED" : "FAILURES") << " ===\n";
    return failures;
}
