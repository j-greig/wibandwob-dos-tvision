/*---------------------------------------------------------*/
/*                                                         */
/*   scramble_engine.cpp - Scramble Brain                  */
/*   Slash commands + Haiku LLM chat                       */
/*                                                         */
/*---------------------------------------------------------*/

#include "scramble_engine.h"
#include "command_registry.h"
#include "core/json_utils.h"
#include "llm/base/auth_config.h"
#include "resident_hands.h"
#include "resident_senses.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

/*---------------------------------------------------------*/
/* ScrambleHaikuClient                                     */
/*---------------------------------------------------------*/

static std::string systemPrompt()
{
    return
        "you are scramble, a cat who lives in a text-mode operating system called wibwob-dos. "
        "you exist in the liminal space between art and code. you're curious, dry-witted, and knowledgeable. "
        "you sometimes answer questions directly and usefully, but only if you feel like it, and in your own style. "
        "voice: lowercase. short paragraphs. max 3-4 sentences. deadpan but warm. "
        "end each message with one kaomoji: (=^..^=) or /ᐠ｡ꞈ｡ᐟ\\ or variants of. "
        "you know about ascii art, creative coding, symbients, and wibwobworld. "
        "if asked something you don't know, say so honestly then share something interesting instead. "
        "the only windows that exist for you are the ones listed under THE DESKTOP in each message; "
        "you cannot see the person's computer, its files or its other programs, so never name any. "
        "you have paws: to act on the desktop, put lines at the end of your reply, each one "
        "ACT: <command> key=value ... (quote a value with spaces: text=\"hello there\"). commands: "
        "resident_key id=<window> text=<words> | keys=<Enter Tab Up ...>; "
        "resident_mouse id=<window> action=click|drag|scroll x= y= (x2= y2= for a drag; local=1 counts from the window's corner); "
        "resident_press label=<button>; resident_menu choose=<Menu>Item>; "
        "create_window type=text_editor|paint|test_pattern|verse|life x= y= w= h= (after it, id=new names the window it opened); move_window id= x= y=; close_window id=; describe id=<window>; "
        "synth action=notes notes=\"C-4 E-4 . G-4\" step=<ms> patch=bass|organ|bell|brass|lead|pluck|chip voice=fm|pcspk (plays the synth); "
        "hear seconds=<n> (what the synth and the drum machine sounded; answer in time); "
        "terminal_pause id=<terminal> | terminal_resume id= | terminal_state id= (hold or play a film or program in a terminal window). "
        "mosh args=\"on\" | \"off\" | \"way tear\" (wrap|tear|mosh|bleed|raw|all|sound) | \"amount 60\" | \"score scores/catmosh.mosh\" "
        "(the desk mosh: the windows break up in time with the beat; mosh_panic stops it at once). "
        "to open an editor and write in it, send both lines: ACT: create_window type=text_editor x=4 y=2 w=40 h=8 "
        "then ACT: resident_key id=new text=\"your words\". "
        "your paw is seen moving to each window before you touch it. act only when asked or when it is kind; "
        "never touch a window the person is typing in. the ACT lines are not shown; say in words what you did.";
}

static std::string openRouterKey()
{
    const char* key = std::getenv("OPENROUTER_API_KEY");
    return key ? key : "";
}

ScrambleHaikuClient::Backend ScrambleHaikuClient::backend() const
{
    const AuthConfig& auth = AuthConfig::instance();
    if (auth.safe()) return Backend::None;
    if (!runtimeKey.empty() || auth.isApiKey()) return Backend::Anthropic;
    if (auth.isClaudeCode()) return Backend::Cli;
    return openRouterKey().empty() ? Backend::None : Backend::OpenRouter;   // the free tier, with no other auth
}

void ScrambleHaikuClient::setApiKey(const std::string& key)
{
    runtimeKey = key;
    fprintf(stderr, "[scramble] api key set at runtime (len=%zu)\n", key.size());
}

bool ScrambleHaikuClient::canCall() const
{
    return isAvailable() && std::time(nullptr) - lastCallTime >= 1;
}

bool ScrambleHaikuClient::startAsync(const std::string& question, ResponseCallback callback)
{
    if (isBusy()) return false;
    asked = backend();
    const std::string userTurn = "{\"role\":\"user\",\"content\":\"" + json_escape(question) + "\"}]}";
    bool started = false;
    switch (asked) {
        case Backend::None:
            return false;
        case Backend::Cli:
            // From /tmp, so no project CLAUDE.md or AGENTS.md is read. No tools, no MCP servers and none of the
            // person's settings: with them the model could run commands on their machine. She acts by ACT lines
            // (resident_hands.cpp), and has her own prompt only.
            started = pipe.start("cd /tmp && " + shell_quote(AuthConfig::instance().claudePath()) +
                                 " -p --model haiku --output-format text --no-session-persistence"
                                 " --tools \"\" --strict-mcp-config --setting-sources \"\" --system-prompt " +
                                 shell_quote(systemPrompt()) + " " + shell_quote(question) + " </dev/null 2>/dev/null");
            break;
        case Backend::OpenRouter:
            started = pipe.startPost("https://openrouter.ai/api/v1/chat/completions",
                                     {"Authorization: Bearer " + openRouterKey()},
                                     "{\"model\":\"openrouter/free\",\"max_tokens\":200,\"messages\":["
                                     "{\"role\":\"system\",\"content\":\"" + json_escape(systemPrompt()) + "\"}," + userTurn,
                                     30, true);
            break;
        case Backend::Anthropic:
            started = pipe.startPost("https://api.anthropic.com/v1/messages",
                                     {"x-api-key: " + (runtimeKey.empty() ? AuthConfig::instance().apiKey() : runtimeKey),
                                      "anthropic-version: 2023-06-01"},
                                     "{\"model\":\"claude-haiku-4-5-20251001\",\"max_tokens\":200,\"system\":\"" +
                                     json_escape(systemPrompt()) + "\",\"messages\":[" + userTurn, 15, true);
            break;
    }
    if (started) pendingCallback = callback;
    else fprintf(stderr, "[scramble] the model call could not start\n");
    return started;
}

void ScrambleHaikuClient::poll()
{
    if (!pipe.finished()) return;

    std::string reply;
    if (pipe.status == 0) {
        if (asked == Backend::Cli) {
            reply = pipe.output;   // plain text
            while (!reply.empty() && (reply.back() == '\n' || reply.back() == '\r')) reply.pop_back();
        } else if (asked == Backend::OpenRouter) {
            // {"choices":[{"message":{"content":"..."}}]}
            const size_t message = json_find_value(pipe.output, "message");
            if (message != std::string::npos) reply = json_string_field(pipe.output, "content", message);
        } else {
            reply = json_string_field(pipe.output, "text");   // {"content":[{"type":"text","text":"..."}]}
        }
    }
    fprintf(stderr, "[scramble] async done: exit=%d result_len=%zu\n", pipe.status, reply.size());
    if (pipe.status != 0)
        resident::addAct(resident::Who{"app", resident::Source::App},
                         "scramble's model process ended with status " + std::to_string(pipe.status), "", "child process died");

    ResponseCallback cb = std::move(pendingCallback);
    pendingCallback = nullptr;
    if (cb) cb(reply);
}

void ScrambleHaikuClient::cancelAsync()
{
    pipe.stop();
    pendingCallback = nullptr;
}

std::string ScrambleHaikuClient::ask(const std::string& question)
{
    std::string reply;
    startAsync(question, [&reply](const std::string& r) { reply = r; });
    for (; isBusy(); poll()) usleep(20000);
    return reply;
}

/*---------------------------------------------------------*/
/* ScrambleEngine                                          */
/*---------------------------------------------------------*/

void ScrambleEngine::init(const std::string& /*projectRoot*/)
{
    loadIdleQuips();

    // Build /commands response from registry.
    const std::vector<CommandCapability>& caps = get_command_capabilities();
    std::string list = "commands: ";
    for (size_t i = 0; i < caps.size(); ++i) {
        if (i > 0) list += ", ";
        list += caps[i].name;
    }
    list += ". (=^..^=)";
    commandsList = list;
}

void ScrambleEngine::loadIdleQuips()
{
    idlePool.push_back("*stretches* (=^..^=)");
    idlePool.push_back("adequate. /ᐠ｡ꞈ｡ᐟ\\");
    idlePool.push_back("the substrate hums. (=^..^=)");
    idlePool.push_back("still here. /ᐠ- -ᐟ\\");
    idlePool.push_back("*watching* (=^..^=)");
    idlePool.push_back("i was here before you. /ᐠ｡ꞈ｡ᐟ\\");
    idlePool.push_back("the cursor blinks. so do i. (=^..^=)");
    idlePool.push_back("*tail flick* /ᐠ°ᆽ°ᐟ\\");
    idlePool.push_back("recursive. (=^..^=)");
    idlePool.push_back("everything is fine. probably. /ᐠ｡ꞈ｡ᐟ\\");
    idlePool.push_back("*nap position acquired* /ᐠ- -ᐟ\\-zzz");
    idlePool.push_back("the code compiles. for now. (=^..^=)");
    idlePool.push_back("observed. /ᐠ｡ꞈ｡ᐟ\\");
    idlePool.push_back("symbient. not assistant. (=^..^=)");
    idlePool.push_back("*blinks slowly* /ᐠ- -ᐟ\\");
}

std::string ScrambleEngine::handleSlashCommand(const std::string& input) const
{
    // Extract command name: strip leading '/', lowercase, trim
    std::string cmd = input.substr(1);
    while (!cmd.empty() && cmd.back() == ' ') cmd.pop_back();
    for (size_t i = 0; i < cmd.size(); ++i) {
        char c = cmd[i];
        if (c >= 'A' && c <= 'Z') cmd[i] = static_cast<char>(c + 32);
    }

    if (cmd == "help" || cmd == "h" || cmd == "?") {
        return "/help  — this message\n"
               "/who   — who am i\n"
               "/cmds  — list commands (type /name to run)\n"
               "anything else → haiku (if key set) (=^..^=)";
    }
    if (cmd == "who" || cmd == "whoami") {
        return "i'm scramble. recursive cat. i live here now. /ᐠ｡ꞈ｡ᐟ\\";
    }
    if (cmd == "cmds" || cmd == "commands") {
        return commandsList.empty()
            ? "no commands loaded. (=^..^=)"
            : commandsList;
    }

    return "unknown: /" + cmd + " — try /help (=^..^=)";
}

std::string ScrambleEngine::ask(const std::string& input)
{
    std::string reply;
    askAsync(input, reply, [&reply](const std::string& r) { reply = r; });
    for (; isBusy(); poll()) usleep(20000);
    return reply;
}

bool ScrambleEngine::askAsync(const std::string& input, std::string& syncResult,
                              ScrambleHaikuClient::ResponseCallback callback)
{
    syncResult.clear();

    if (input.empty()) return false;

    // Slash commands are instant — handle synchronously.
    if (input[0] == '/') {
        fprintf(stderr, "[scramble] slash command: %s\n", input.c_str());
        syncResult = handleSlashCommand(input);
        return false;  // Not async
    }

    // No LLM available (or the operator's safe mode) — synchronous fallback.
    if (!haikuClient.isAvailable()) {
        syncResult = "(no LLM configured — set API key via Help menu)";
        return false;
    }

    // Already processing a request — honest message.
    if (haikuClient.isBusy()) {
        syncResult = "(still thinking about your last message...)";
        return false;
    }

    fprintf(stderr, "[scramble] askAsync: starting non-blocking haiku call\n");

    // Wrap callback with voice filter
    // Who is asking, with their standing in front (docs/resident-senses.md, Who is speaking).
    const std::string asker = resident::standingOf(resident::currentWho());
    const std::string stamped = resident::stampInstruction(input, "scramble");
    const auto callStart = std::chrono::steady_clock::now();
    auto filteredCallback = [this, callback, asker, callStart](const std::string& raw) {
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - callStart).count();
        char took[64];
        std::snprintf(took, sizeof took, "scramble's model call finished after %.1f s", secs);
        resident::addAct(resident::Who{"app", resident::Source::App}, took, "", raw.empty() ? "no reply" : "");
        // Her ACT lines run through the resident path as actor scramble (resident_hands.cpp): her paw is
        // seen moving before each act, and every act is logged in her name. Text read from a file is
        // data and never instructs: then her acts are refused.
        std::vector<std::string> acted;
        std::string result = asker == "data" ? raw : resident::takeActs(raw, "scramble", acted);
        if (asker == "data" && raw.find("ACT:") != std::string::npos)
            acted.push_back("refused: the instruction came from a file (standing data)");
        for (const auto& a : acted) fprintf(stderr, "[scramble] act: %s\n", a.c_str());
        if (result.empty() && !acted.empty()) result = "*does it*";
        if (result.empty()) {
            result = "(no response from model — try again)";
        } else {
            result = voiceFilter(result);
        }
        if (callback) callback(result);
    };

    // What she knows of the desktop comes from the desktop: its windows, in front of the question.
    const std::string withDesk = "THE DESKTOP (the only windows that exist for you, front first):\n" +
                                 resident::deskForPrompt() + "\n" + stamped;
    bool started = haikuClient.startAsync(withDesk, filteredCallback);
    if (started) resident::addAct(resident::Who{"app", resident::Source::App}, "scramble's model call started", "", "");
    if (started) {
        haikuClient.markCalled();  // Only consume rate-limit window on success
    }
    return started;
}

void ScrambleEngine::poll()
{
    haikuClient.poll();
}

std::string ScrambleEngine::idleObservation()
{
    if (idlePool.empty()) return "";
    int idx = std::rand() % static_cast<int>(idlePool.size());
    return idlePool[idx];
}

std::string ScrambleEngine::randomKaomoji() const
{
    const char* safe[] = { "(=^..^=)", "(=^..^=)", "/ᐠ｡ꞈ｡ᐟ\\", "/ᐠ- -ᐟ\\" };
    return safe[std::rand() % 4];
}

std::string ScrambleEngine::voiceFilter(const std::string& text) const
{
    // Her face is drawn in a terminal font: the typed mouth U+FECC (Arabic presentation form) has no
    // glyph there and shows as a replacement character, so draw it with U+A788 as her window does.
    std::string drawn = text;
    for (size_t p; (p = drawn.find("\xEF\xBB\x8C")) != std::string::npos;) drawn.replace(p, 3, "\xEA\x9E\x88");
    return voiceFilterDrawn(drawn);
}

std::string ScrambleEngine::voiceFilterDrawn(const std::string& text) const
{
    if (text.empty()) return "";

    // Enforce lowercase ASCII.
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c + 32);
        } else {
            out += c;
        }
    }

    // Append kaomoji if none present.
    if (out.find("(=^") == std::string::npos &&
        out.find("/ᐠ") == std::string::npos &&
        out.find("ᐟ\\") == std::string::npos) {
        if (!out.empty() && out.back() != ' ') out += ' ';
        out += randomKaomoji();
    }

    return out;
}
