/*---------------------------------------------------------*/
/*                                                         */
/*   claude_code_sdk_provider.cpp - Claude Code SDK        */
/*   Provider                                              */
/*                                                         */
/*---------------------------------------------------------*/

#include "claude_code_sdk_provider.h"
#include "../base/command_pipe.h"
#include "../base/path_search.h"
#include "../../core/json_utils.h"
#include "../../desk_status.h"
#include "../../resident_senses.h"

#include <cerrno>
#include <cstdio>
#include <thread>

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

// ---- the Node process

bool BridgeProcess::start(const std::string& script) {
    if (running()) return true;

    int toChild[2], fromChild[2];
    if (pipe(toChild) == -1) return false;
    if (pipe(fromChild) == -1) {
        close(toChild[0]); close(toChild[1]);
        return false;
    }

    pid = fork();
    if (pid == 0) {
        dup2(toChild[0], STDIN_FILENO);
        dup2(fromChild[1], STDOUT_FILENO);
        for (int fd : {toChild[0], toChild[1], fromChild[0], fromChild[1]}) close(fd);
        execl("/usr/bin/env", "env", "node", script.c_str(), nullptr);
        _exit(1);
    }

    close(toChild[0]);
    close(fromChild[1]);
    in = toChild[1];
    out = fromChild[0];
    if (pid == -1) {
        stop();
        return false;
    }
    set_nonblocking(out);
    return true;
}

void BridgeProcess::stop() {
    if (in >= 0) close(in);
    if (out >= 0) close(out);
    in = out = -1;
    if (pid > 0) {
        kill(pid, SIGTERM);
        const pid_t gone = pid;   // Node takes a moment to end; unwaited, each closed chat would leave a zombie
        std::thread([gone] { waitpid(gone, nullptr, 0); }).detach();
    }
    pid = -1;
    unread.clear();
}

// A bridge that has gone does not fail here: poll() finds it ended and tells the reply's reader.
void BridgeProcess::sendLine(std::string line) {
    line += '\n';
    for (size_t sent = 0; sent < line.size();) {
        const ssize_t n = write(in, line.data() + sent, line.size() - sent);
        if (n > 0) sent += static_cast<size_t>(n);
        else if (errno != EINTR) return;
    }
}

bool BridgeProcess::readLine(std::string& line) {
    size_t eol = unread.find('\n');
    if (eol == std::string::npos && out >= 0) {
        read_available(out, unread);
        eol = unread.find('\n');
    }
    if (eol == std::string::npos) return false;
    line = unread.substr(0, eol);
    unread.erase(0, eol + 1);
    return true;
}

bool BridgeProcess::ended(int& status) {
    if (!running() || waitpid(pid, &status, WNOHANG) != pid) return false;
    pid = -1;
    return true;
}

// ---- the provider

std::string ClaudeCodeSDKProvider::problem() const {
    if (ww_find_on_path("node").empty()) return "The chat needs Node.js (node on PATH).";
    // Searched upward, so this works from the repo root or build/app.
    const std::string script = ww_find_first_existing_upwards({scriptPath}, 6);
    if (script.empty()) return "The chat's bridge script is missing: " + scriptPath;
    // Its packages: a fresh checkout or worktree has none until npm install has run there.
    const std::string dir = script.substr(0, script.find_last_of('/'));
    if (!ww_file_readable(dir + "/node_modules/@anthropic-ai/claude-agent-sdk/package.json"))
        return "The chat's bridge is not installed. Run: npm install --prefix " + dir + "  then reopen the chat.";
    return "";
}

void ClaudeCodeSDKProvider::configure(const ProviderConfig& config) {
    if (config.maxTurns) maxTurns = config.maxTurns;
    if (!config.model.empty())
        model = config.model.find("opus") != std::string::npos ? "claude-opus-4-6" : "claude-sonnet-4-6";
    if (!config.nodeScriptPath.empty()) scriptPath = config.nodeScriptPath;
    const std::string found = ww_find_first_existing_upwards({scriptPath}, 6);
    if (!found.empty()) scriptPath = found;
    fprintf(stderr, "[SDK] Configured model: %s (from %s)\n", model.c_str(), config.model.c_str());
}

bool ClaudeCodeSDKProvider::sendQuery(const LLMRequest& request, ResponseCallback callback) {
    if (isBusy()) return false;

    auto reply = [this, callback](const std::string& text, bool isError) {
        LLMResponse r;
        r.provider_name = getProviderName();
        r.is_error = isError;
        (isError ? r.error_message : r.result) = text;
        if (callback) callback(r);
    };
    const bool sent = isAvailable() && sendStreamingQuery(request.message, [reply](const StreamChunk& chunk) {
        if (chunk.type == StreamChunk::MESSAGE_COMPLETE) reply(chunk.content, false);
        else if (chunk.type == StreamChunk::ERROR_OCCURRED) reply(chunk.error_message, true);
    }, request.system_prompt);
    if (!sent) reply("SDK unavailable and no fallback provider", true);
    return sent;
}

bool ClaudeCodeSDKProvider::sendStreamingQuery(const std::string& query, StreamingCallback callback,
                                               const std::string& systemPrompt) {
    if (isBusy()) return false;
    if (session == Session::None) {
        if (!bridge.start(scriptPath)) {
            fprintf(stderr, "[SDK] ERROR: the bridge did not start\n");
            return false;
        }
        const std::string prompt = systemPrompt.empty() ? "You are a helpful AI assistant." : systemPrompt;
        bridge.sendLine(R"({"type":"START_SESSION","data":{"customSystemPrompt":")" + json_escape(prompt) +
                        R"(","maxTurns":)" + std::to_string(maxTurns) +
                        R"(,"allowedTools":["Read","Write","Grep","WebSearch","WebFetch"],"model":")" + model + R"("}})");
        session = Session::Starting;
        fprintf(stderr, "[SDK] START_SESSION sent, prompt=%zu chars\n", prompt.size());
    }

    activeCallback = callback;
    if (session == Session::Active) sendToBridge(query);
    else pendingQuery = query;   // SESSION_STARTED sends it
    return true;
}

void ClaudeCodeSDKProvider::sendToBridge(const std::string& query) {
    bridge.sendLine(R"({"type":"SEND_QUERY","data":{"query":")" + json_escape(query) + R"("}})");
    fprintf(stderr, "[SDK] SEND_QUERY sent, %zu chars\n", query.size());
}

void ClaudeCodeSDKProvider::finish(StreamChunk::Type type, const std::string& text) {
    StreamingCallback callback = std::move(activeCallback);
    activeCallback = nullptr;
    pendingQuery.clear();
    if (!callback) return;
    StreamChunk chunk;
    chunk.type = type;
    (type == StreamChunk::ERROR_OCCURRED ? chunk.error_message : chunk.content) = text;
    callback(chunk);
}

void ClaudeCodeSDKProvider::cancel() {
    finish(StreamChunk::ERROR_OCCURRED, "Request cancelled by user");
}

void ClaudeCodeSDKProvider::poll() {
    if (!bridge.running()) return;
    int status = 0;
    const bool ended = bridge.ended(status);
    readLines();   // after the check, so a bridge's last words are read
    if (ended) bridgeEnded(status);
}

void ClaudeCodeSDKProvider::readLines() {
    std::string line;
    while (bridge.readLine(line)) handleLine(line);
}

// {"type":"...","data":{...},"timestamp":...}, one line each, as sdk_bridge/claude_sdk_bridge.js writes them.
void ClaudeCodeSDKProvider::handleLine(const std::string& line) {
    const std::string type = json_string_field(line, "type");
    const bool isError = type.compare(0, 5, "ERROR") == 0;

    if (session == Session::Starting) {
        if (type == "SESSION_STARTED") {
            fprintf(stderr, "[SDK] Session started\n");
            session = Session::Active;
            if (!pendingQuery.empty()) {
                sendToBridge(pendingQuery);
                pendingQuery.clear();
            }
        } else if (isError) {
            fprintf(stderr, "[SDK] Session start failed: %s\n", line.c_str());
            session = Session::None;
            finish(StreamChunk::ERROR_OCCURRED, "Session start failed");
        }
        return;
    }
    if (!activeCallback) return;   // the rest of a cancelled reply

    if (type == "CONTENT_DELTA") {
        StreamChunk chunk;
        chunk.type = StreamChunk::CONTENT_DELTA;
        chunk.content = json_string_field(line, "content");
        activeCallback(chunk);
    } else if (type == "MESSAGE_COMPLETE") {
        finish(StreamChunk::MESSAGE_COMPLETE, json_string_field(line, "fullResponse"));
    } else if (isError) {
        const std::string message = json_string_field(line, "message");
        finish(StreamChunk::ERROR_OCCURRED, message.empty() ? line : message);
    }
}

// A bridge process that ended is a system line in the act log (the Feed) and in the chat, not a silent stall.
void ClaudeCodeSDKProvider::bridgeEnded(int status) {
    const std::string how = WIFEXITED(status) ? "exit " + std::to_string(WEXITSTATUS(status))
                          : WIFSIGNALED(status) ? "signal " + std::to_string(WTERMSIG(status))
                          : "status " + std::to_string(status);
    resident::addAct(resident::Who{"app", resident::Source::App}, "the chat's bridge process ended (" + how + ")", "",
                     "child process died");
    pstatus::Record r;
    r.id = "chat";
    r.state = "error";
    r.app = "wibwob";
    r.msg = "The chat's bridge process ended (" + how + ")";
    deskstatus::report(r);

    bridge.stop();
    session = Session::None;
    finish(StreamChunk::ERROR_OCCURRED, r.msg);
}
