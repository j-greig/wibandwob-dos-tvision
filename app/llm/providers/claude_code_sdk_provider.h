/*---------------------------------------------------------*/
/*                                                         */
/*   claude_code_sdk_provider.h - Claude Code SDK Provider */
/*   The Agent SDK, in a Node process (sdk_bridge/) that   */
/*   speaks one JSON object per line on its pipes          */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef CLAUDE_CODE_SDK_PROVIDER_H
#define CLAUDE_CODE_SDK_PROVIDER_H

#include "../base/illm_provider.h"

#include <string>
#include <sys/types.h>

// The Node process: lines in, lines out. A line of any length is read whole, over as many reads as it takes.
class BridgeProcess {
public:
    BridgeProcess() = default;
    ~BridgeProcess() { stop(); }
    BridgeProcess(const BridgeProcess&) = delete;
    BridgeProcess& operator=(const BridgeProcess&) = delete;

    bool start(const std::string& script);
    void stop();
    bool running() const { return pid > 0; }
    void sendLine(std::string line);
    // Takes the next whole line; false when none has arrived.
    bool readLine(std::string& line);
    // True when the process has ended on its own; status is its wait status.
    bool ended(int& status);

private:
    pid_t pid = -1;
    int in = -1, out = -1;
    std::string unread;
};

class ClaudeCodeSDKProvider : public ILLMProvider {
public:
    ~ClaudeCodeSDKProvider() override { cancel(); }

    bool sendQuery(const LLMRequest& request, ResponseCallback callback) override;
    // Starts the bridge and its session when there is none; the question then waits for the session.
    bool sendStreamingQuery(const std::string& query, StreamingCallback callback,
                            const std::string& systemPrompt) override;
    std::string problem() const override;
    bool isBusy() const override { return static_cast<bool>(activeCallback); }
    void cancel() override;
    void poll() override;

    std::string getProviderName() const override { return "claude_code_sdk"; }
    void configure(const ProviderConfig& config) override;

private:
    enum class Session { None, Starting, Active };

    BridgeProcess bridge;
    Session session = Session::None;
    StreamingCallback activeCallback;   // set from the question until its reply has ended
    std::string pendingQuery;           // the question that waits for the session

    std::string model = "claude-sonnet-4-6";
    std::string scriptPath = "app/llm/sdk_bridge/claude_sdk_bridge.js";
    int maxTurns = 50;

    void readLines();
    void handleLine(const std::string& line);
    void sendToBridge(const std::string& query);
    void bridgeEnded(int status);
    // The last chunk of a reply: the provider is free again before the callback runs.
    void finish(StreamChunk::Type type, const std::string& text);
};

#endif // CLAUDE_CODE_SDK_PROVIDER_H
