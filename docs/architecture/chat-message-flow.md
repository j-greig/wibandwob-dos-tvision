# WibWob-DOS Chat Message Flow

> How a message gets in, how a reply gets out, where logs live.

## Forward path (message in)

```mermaid
sequenceDiagram
    participant A as Agent / API caller
    participant PY as FastAPI :8089<br/>(tools/api_server/)
    participant IPC as Unix socket<br/>/tmp/wwdos.sock
    participant REG as command_registry.cpp
    participant APP as wwdos_app.cpp<br/>api_wibwob_ask()
    participant TV as Turbo Vision<br/>main UI thread
    participant WIN as TWibWobWindow<br/>handleEvent()
    participant MV as TWibWobMessageView<br/>messages

    A->>PY: POST /menu/command<br/>{command: wibwob_ask, text: "hi"}
    PY->>IPC: send_cmd("exec_command",<br/>name=wibwob_ask text=hi)
    Note over IPC: polled by TTestPatternApp::idle()<br/>— always main UI thread
    IPC->>REG: exec_registry_command()
    REG->>APP: api_wibwob_ask(app, "hi")
    APP->>APP: findTargetWibWobWindow()<br/>(prefers deskTop->current)
    APP->>WIN: message(chatWin, evBroadcast, 0xF0F0, &text)
    WIN->>WIN: queued_.push_back(text, asker)<br/>ensureEngineInitialized()
    Note over WIN: drainQueue() on the next cmTimerExpired tick<br/>(every 50ms) with no reply in progress
    WIN->>WIN: processUserInput("hi")
    WIN->>MV: addMessage("User", "hi")
    WIN->>MV: startStreamingMessage("")<br/>(an empty message, marked is_streaming)
```

## Backward path (LLM reply out)

```mermaid
sequenceDiagram
    participant WIN as TWibWobWindow
    participant SDK as ClaudeCodeSDKProvider
    participant BR as BridgeProcess<br/>(Node, claude_sdk_bridge.js)
    participant MV as TWibWobMessageView<br/>messages
    participant LOG as logs/chat_*.log<br/>~/.claude/debug/latest

    WIN->>SDK: sendStreamingQuery(input, callback, prompt)
    SDK->>BR: start(), START_SESSION, then SEND_QUERY<br/>once SESSION_STARTED has come back
    loop every engine->poll() on the timer tick
        SDK->>BR: readLine() until no whole line is left<br/>(the pipe does not block)
        SDK->>WIN: callback(chunk)
    end
    WIN->>MV: appendToStreamingMessage(chunk.content)
    WIN->>MV: finishStreamingMessage()
    WIN->>LOG: logMessage() → logs/chat_*.log
    Note over LOG: ~/.claude/debug/latest<br/>has raw SDK events + errors
```

`AnthropicAPIProvider` and Scramble's engine work the same way with a `CommandPipe`
(`app/llm/base/command_pipe.h`) around `curl` or `claude -p`: started without blocking, read from `poll()`.
Which one answers is decided when the question is asked, from `AuthConfig`, never from a kept copy.

## Reading history back out

```mermaid
sequenceDiagram
    participant A as Agent
    participant PY as FastAPI :8089
    participant IPC as Unix socket
    participant APP as api_get_chat_history()
    participant MV as TWibWobMessageView<br/>messages

    A->>PY: POST /menu/command<br/>{command: get_chat_history}
    PY->>IPC: send_cmd("exec_command",<br/>name=get_chat_history)
    Note over IPC: main UI thread via idle()
    IPC->>APP: api_get_chat_history(app)
    APP->>APP: findTargetWibWobWindow()<br/>(same selector as wibwob_ask)
    APP->>MV: getHistoryJson()
    MV-->>APP: [{role,content}, ...]
    APP-->>IPC: {"messages":[...]}
    IPC-->>PY: JSON string
    PY-->>A: {"messages":[...]}
```

## Threads

The IPC server, the chat window, the providers and the history all run on the main UI thread, so none of
them takes a lock. The two exceptions touch no chat state: a cancelled command is reaped (`pclose`) on a
thread of its own, and replies are spoken (`say`) from another (`app/chat_speech.cpp`).

`get_chat_history` is made from the view's messages when it is asked for. Lines that still wait for the
reply in progress are left out until they are sent.

## Log files

| Log | What's in it | Path |
|---|---|---|
| Chat session log | Every message, stream chunk, timing | `logs/chat_YYYYMMDD_HHMMSS_ID.log` |
| Claude SDK debug | Raw SDK events, 403s, session writes | `~/.claude/debug/latest` |
| App stderr | IPC calls, wibwob_ask, history reads | `/tmp/wibwob_debug.log` |
| API server log | HTTP requests, IPC round-trips | `/tmp/wibwob_api.log` |
| tmux TUI pane | Visual screen state | `tmux capture-pane -t wibwob -p` |
