/*---------------------------------------------------------*/
/*                                                         */
/*   scramble_engine.h - Scramble Brain                    */
/*   Slash commands + Haiku LLM chat                       */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef SCRAMBLE_ENGINE_H
#define SCRAMBLE_ENGINE_H

#include "llm/base/command_pipe.h"

#include <ctime>
#include <functional>
#include <string>
#include <vector>

/*---------------------------------------------------------*/
/* ScrambleHaikuClient - curl/CLI Haiku LLM calls          */
/*---------------------------------------------------------*/

class ScrambleHaikuClient {
public:
    // The key from Tools > API Key: goes before the claude CLI and OpenRouter.
    void setApiKey(const std::string& key);

    // One question at a time: starts the call and returns; poll() delivers the reply ("" when it failed).
    using ResponseCallback = std::function<void(const std::string&)>;
    bool startAsync(const std::string& question, ResponseCallback callback);
    void poll();
    bool isBusy() const { return pipe.running(); }
    void cancelAsync();

    // The same, waiting for the reply: for tests, never from the event loop.
    std::string ask(const std::string& question);

    bool isAvailable() const { return backend() != Backend::None; }

    // Rate limiting: true when a model can be asked and enough time has passed since the last call.
    bool canCall() const;
    void markCalled() { lastCallTime = std::time(nullptr); }

private:
    enum class Backend { None, Cli, OpenRouter, Anthropic };

    std::string runtimeKey;
    time_t lastCallTime = 0;
    CommandPipe pipe;
    Backend asked = Backend::None;   // who the running call went to
    ResponseCallback pendingCallback;

    // Who would answer now: read from AuthConfig at every call, never kept, so the operator's safe
    // mode (None) counts at once, and ends at once.
    Backend backend() const;
};

/*---------------------------------------------------------*/
/* ScrambleEngine - slash commands + Haiku chat + voice    */
/*---------------------------------------------------------*/

class ScrambleEngine {
public:
    // Initialise: load her idle lines and the command list.
    void init(const std::string& projectRoot);

    // askAsync, waiting for the reply: for tests.
    std::string ask(const std::string& input);

    // Async ask: starts LLM call, returns "" for slash commands handled inline,
    // or starts async and returns empty. Callback fires when done.
    // Returns true if async started, false if handled synchronously (check syncResult).
    bool askAsync(const std::string& input, std::string& syncResult,
                  ScrambleHaikuClient::ResponseCallback callback);

    // Poll async completion. Call from timer/idle loop.
    void poll();

    // Is the engine waiting for an async LLM response?
    bool isBusy() const { return haikuClient.isBusy(); }

    // Get an idle observation (for unprompted speech).
    std::string idleObservation();

    // Access Haiku client (for testing).
    const ScrambleHaikuClient& haiku() const { return haikuClient; }
    ScrambleHaikuClient& haiku() { return haikuClient; }

    // Check if Haiku is available.
    bool hasLLM() const { return haikuClient.isAvailable(); }

    // Set API key at runtime (called when user sets key via Tools menu).
    void setApiKey(const std::string& key) { haikuClient.setApiKey(key); }

private:
    ScrambleHaikuClient haikuClient;
    std::vector<std::string> idlePool;
    std::string commandsList;   // populated from command registry for /commands

    // Handle a slash command. Input must start with '/'.
    std::string handleSlashCommand(const std::string& input) const;

    // Apply Scramble voice filter: enforce lowercase, append kaomoji if missing.
    std::string voiceFilter(const std::string& text) const;
    std::string voiceFilterDrawn(const std::string& text) const;

    // Pick a random kaomoji.
    std::string randomKaomoji() const;

    void loadIdleQuips();
};

#endif // SCRAMBLE_ENGINE_H
