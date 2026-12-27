#define Uses_TEventQueue
#include <tvision/tv.h>

#include "api_ipc.h"
#include "app_api.h"
#include "command_params.h"
#include "moan.h"
#include "command_registry.h"
#include "command_scope.h"
#include "core/base64_util.h"
#include "core/json_utils.h"
#include "generative_lab_view.h"
#include "paint/paint_window.h"
#include "resident_room.h"
#include "resident_senses.h"
#include "desk_feature.h"
#include "desk_windows.h"
#include "resident_teach.h"
#include "room_chat_view.h"
#include "window_type_registry.h"

#ifndef _WIN32
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <sys/time.h>
#endif

#if defined(__EMSCRIPTEN__)
// Browser build: the IPC server never starts, so no HMAC library is linked.
#elif defined(__APPLE__)
#include <CommonCrypto/CommonHMAC.h>
#else
#include <openssl/hmac.h>
#endif

#include <cstring>
#include <cstdlib>
#include <sstream>
#include <map>
#include <vector>
#include <fstream>
#include <random>

using KV = std::map<std::string, std::string>;

// Percent-decode IPC values (%20 -> space, %0A -> newline, etc.)
static std::string percent_decode(const std::string& s) {
    auto hexval = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + c - 'a';
        if (c >= 'A' && c <= 'F') return 10 + c - 'A';
        return -1;
    };
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        int h = -1, l = -1;
        if (s[i] == '%' && i + 2 < s.size()) { h = hexval(s[i + 1]); l = hexval(s[i + 2]); }
        if (h >= 0 && l >= 0) { out += static_cast<char>((h << 4) | l); i += 2; }
        else out += s[i];
    }
    return out;
}

// "cmd:<name> key=value ..." into its name and parameters; a word that is neither is dropped.
KV parse_line(const std::string& line, std::string& cmd) {
    KV kv;
    cmd.clear();
    std::istringstream words(line);
    std::string word;
    while (words >> word) {
        size_t eq;
        if (word.rfind("cmd:", 0) == 0) cmd = word.substr(4);
        else if ((eq = word.find('=')) != std::string::npos) kv[word.substr(0, eq)] = percent_decode(word.substr(eq + 1));
    }
    return kv;
}

static std::string decode_if_base64(const std::string& value) {   // "base64:<...>", or the text itself
    return value.rfind("base64:", 0) == 0 ? ww::base64Decode(value.substr(7)) : value;
}

#ifndef _WIN32
static bool safe_write(int fd, const void* buf, size_t len) {
    const char* p = static_cast<const char*>(buf);
#ifdef SO_NOSIGPIPE
    int one = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
    size_t written = 0;
    while (written < len) {
#ifdef MSG_NOSIGNAL
        ssize_t n = ::send(fd, p + written, len - written, MSG_NOSIGNAL);
#else
        ssize_t n = ::send(fd, p + written, len - written, 0);
#endif
        if (n > 0) {
            written += static_cast<size_t>(n);
            continue;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        return false;
    }
    return true;
}
#endif

// Convert bytes to hex string.
static std::string bytes_to_hex(const unsigned char* data, size_t len) {
    static const char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out += hex[(data[i] >> 4) & 0xf];
        out += hex[data[i] & 0xf];
    }
    return out;
}

ApiIpcServer::ApiIpcServer(TWwdosApp* app) : app_(app) {
    // Read auth secret from environment.
    const char* secret = std::getenv("WIBWOB_AUTH_SECRET");
    if (secret && secret[0] != '\0') {
        auth_secret_ = secret;
        fprintf(stderr, "[ipc] Auth enabled (secret length=%zu)\n", auth_secret_.size());
    }
}

std::string ApiIpcServer::generate_nonce() {
    std::random_device rd;
    unsigned char bytes[16];
    for (int i = 0; i < 16; ++i)
        bytes[i] = static_cast<unsigned char>(rd());
    return bytes_to_hex(bytes, 16);
}

std::string ApiIpcServer::compute_hmac(const std::string& nonce) {
    unsigned char result[32]; // SHA-256 = 32 bytes
#if defined(__EMSCRIPTEN__)
    memset(result, 0, sizeof(result));
#elif defined(__APPLE__)
    CCHmac(kCCHmacAlgSHA256,
           auth_secret_.data(), auth_secret_.size(),
           nonce.data(), nonce.size(),
           result);
#else
    unsigned int len = 32;
    HMAC(EVP_sha256(),
         auth_secret_.data(), auth_secret_.size(),
         reinterpret_cast<const unsigned char*>(nonce.data()), nonce.size(),
         result, &len);
#endif
    return bytes_to_hex(result, 32);
}

bool ApiIpcServer::authenticate_connection(int fd) {
    if (!auth_required()) return true;

    // pollOne() has given fd a one second read timeout: a failed probe must not freeze the TUI event loop.
    // Send challenge: {"type":"challenge","nonce":"<hex>"}\n
    std::string nonce = generate_nonce();
    std::string challenge = "{\"type\":\"challenge\",\"nonce\":\"" + nonce + "\"}\n";
    if (!safe_write(fd, challenge.c_str(), challenge.size())) return false;

    // Read auth response — loop until we have a full newline-terminated frame.
    char buf[512];
    std::string response;
    while (response.find('\n') == std::string::npos) {
        ssize_t n = ::read(fd, buf, sizeof(buf) - 1);
        if (n <= 0) {
            fprintf(stderr, "[ipc] Auth read returned %zd (errno=%d)\n", n, errno);
            return false;
        }
        buf[n] = '\0';
        response += buf;
        if (response.size() > 4096) {
            fprintf(stderr, "[ipc] Auth response too large\n");
            return false;
        }
    }
    fprintf(stderr, "[ipc] Auth response (%zu bytes): %s\n", response.size(), response.c_str());

    // Parse HMAC from response — handle both "hmac":"..." and "hmac": "..."
    size_t hmac_pos = response.find("\"hmac\":");
    if (hmac_pos == std::string::npos) {
        fprintf(stderr, "[ipc] Auth failed: no hmac field in response\n");
        return false;
    }
    hmac_pos = response.find('"', hmac_pos + 7); // find opening quote of HMAC value
    if (hmac_pos == std::string::npos) return false;
    hmac_pos += 1; // skip opening quote
    size_t hmac_end = response.find('"', hmac_pos);
    if (hmac_end == std::string::npos) return false;
    std::string client_hmac = response.substr(hmac_pos, hmac_end - hmac_pos);

    // Check nonce replay
    if (used_nonces_.count(nonce)) {
        fprintf(stderr, "[ipc] Auth failed: nonce replay detected\n");
        return false;
    }

    // Verify HMAC
    std::string expected = compute_hmac(nonce);
    if (client_hmac != expected) {
        fprintf(stderr, "[ipc] Auth failed: HMAC mismatch\n");
        return false;
    }

    // Mark nonce as used
    used_nonces_.insert(nonce);
    // Prune old nonces (keep last 1000)
    if (used_nonces_.size() > 1000) {
        auto it = used_nonces_.begin();
        std::advance(it, used_nonces_.size() - 1000);
        used_nonces_.erase(used_nonces_.begin(), it);
    }

    // Send auth_ok so client knows to proceed with commands.
    std::string ok_msg = "{\"type\":\"auth_ok\"}\n";
    (void)safe_write(fd, ok_msg.c_str(), ok_msg.size());

    fprintf(stderr, "[ipc] Auth OK for connection\n");
    return true;
}

ApiIpcServer::~ApiIpcServer() { stop(); }

static struct sockaddr_un unix_address(const std::string& path) {
    struct sockaddr_un addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path.c_str());
    return addr;
}

// Probe a Unix socket to check if a listener is active.
// Returns true if a process is listening (connection succeeds).
static bool probe_socket_live(const std::string& path) {
    int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return false;

    struct sockaddr_un addr = unix_address(path);
    bool live = (::connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0);
    ::close(fd);
    return live;
}

bool ApiIpcServer::start(const std::string& path) {
#ifdef _WIN32
    (void)path; return false;
#else
    sock_path_ = path;

    // Check for existing socket file before touching it.
    struct stat st;
    if (::stat(sock_path_.c_str(), &st) == 0) {
        if (probe_socket_live(sock_path_)) {
            // Another instance is listening on this socket — do not steal it.
            fprintf(stderr, "[ipc] ERROR: socket %s is already in use by another instance. "
                    "Set WIBWOB_INSTANCE to a unique value or stop the other instance.\n",
                    sock_path_.c_str());
            return false;
        }
        // Stale socket (no listener) — safe to clean up.
        fprintf(stderr, "[ipc] Cleaning up stale socket: %s\n", sock_path_.c_str());
        ::unlink(sock_path_.c_str());
    }

    fd_listen_ = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd_listen_ < 0)
        return false;
    // Non-blocking
    int flags = ::fcntl(fd_listen_, F_GETFL, 0);
    ::fcntl(fd_listen_, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_un addr = unix_address(sock_path_);
    if (::bind(fd_listen_, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        ::close(fd_listen_);
        fd_listen_ = -1;
        return false;
    }
    if (::listen(fd_listen_, 16) < 0) {
        ::close(fd_listen_);
        fd_listen_ = -1;
        return false;
    }
    // Wake the event loop the moment a client connects, instead of waiting for the next
    // 20 ms idle tick: each IPC round trip drops from ~25 ms to ~1 ms.
    stopWake_ = false;
    int lfd = fd_listen_;
    wakeThread_ = std::thread([this, lfd] {
        while (!stopWake_.load()) {
            struct pollfd p = {lfd, POLLIN, 0};
            int r = ::poll(&p, 1, 100);
            if (r > 0 && (p.revents & POLLIN)) {
                TEventQueue::wakeUp();
                ::usleep(1000);   // the main thread accepts within a tick; do not spin
            } else if (r < 0 && errno != EINTR) {
                break;
            }
        }
    });
    return true;
#endif
}

void ApiIpcServer::poll() {
#ifdef _WIN32
    return;
#else
    if (fd_listen_ < 0 || !app_) return;
    // Serve every connection that is waiting (a client often sends several in a row).
    for (int k = 0; k < 32; ++k)
        if (!pollOne()) break;
    serveGestures();
#endif
}

bool ApiIpcServer::pollOne() {
#ifdef _WIN32
    return false;
#else
    int fd = ::accept(fd_listen_, nullptr, nullptr);
    if (fd < 0) {
        return false; // EAGAIN expected in non-blocking mode
    }
    // The accepted fd inherits O_NONBLOCK from the listener; the command may not have
    // arrived yet (the wake thread accepts as soon as the client connects), so read
    // blocking with a short timeout.
    {
        int fl = ::fcntl(fd, F_GETFL, 0);
        if (fl & O_NONBLOCK) ::fcntl(fd, F_SETFL, fl & ~O_NONBLOCK);
        struct timeval tv = {1, 0};
        ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    }
    // macOS Unix socket default SO_SNDBUF is 8192 — too small for
    // JSON responses like get_capabilities (~9KB with 75+ commands).
    int sndbuf = 65536;
    ::setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));

    // Authenticate if secret is set.
    if (auth_required()) {
        if (!authenticate_connection(fd)) {
            std::string err = "{\"error\":\"auth_failed\"}\n";
            (void)safe_write(fd, err.c_str(), err.size());
            ::close(fd);
            return true;
        }
    }

    // Read one newline-terminated command (any length: batches carry many).
    std::string line;
    {
        char buf[8192];
        while (line.find('\n') == std::string::npos && line.size() < (8u << 20)) {
            ssize_t n = ::read(fd, buf, sizeof(buf));
            if (n <= 0) break;
            line.append(buf, (size_t)n);
        }
    }
    if (line.empty()) {
        ::close(fd);
        return true;
    }
    size_t nl = line.find('\n');
    if (nl != std::string::npos) line.resize(nl);

    std::string cmd;
    std::string resp = run_command_line(*app_, line, cmd);

    if (cmd.compare(0, 9, "resident_") == 0) {
        // wait=1: the answer comes when everything this command queued has been delivered or refused.
        const KV kv = parse_line(line, cmd);
        const Params given(kv);
        Waiter wt;
        if (given.on("wait") && resident::queuedRange(resp, wt.since, wt.upTo)) {
            wt.fd = fd;
            wt.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::max(0, std::min(given.num("ms", 10000), 60000)));
            waiters_.push_back(wt);
            return true;
        }
    }

    if ((cmd == "person_wait" || cmd == "room_wait") && resp.find("\"count\":0,") != std::string::npos) {
        // Nothing yet: hold the connection; poll() answers when a gesture arrives or the time is up.
        Waiter wt;
        wt.fd = fd;
        const KV kv = parse_line(line, cmd);
        const Params given(kv);
        wt.since = std::strtoull(given.str("since").c_str(), nullptr, 10);
        wt.kinds = given.str("kinds");
        wt.limit = std::max(1, given.num("limit", wt.limit));
        int ms = std::max(0, std::min(given.num("ms", 10000), 60000));
        if (cmd == "room_wait") wt.room = given.str("actor").empty() ? "visitor" : given.str("actor");
        wt.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        waiters_.push_back(wt);
        return true;
    }

    if (cmd == "subscribe_events") {
        // Keep this fd open — the client will receive pushed events.
#ifdef SO_NOSIGPIPE
        int one = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
        // Send initial ack so the client knows subscription is active.
        const char* ack = "{\"type\":\"subscribed\"}\n";
        if (!safe_write(fd, ack, std::strlen(ack))) {
            ::close(fd);
            return true;
        }
        // Set non-blocking so publish_event doesn't stall the event loop.
        ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
        event_subscribers_.push_back(fd);
        return true; // do NOT write resp or close fd
    }

    // Track command timestamp for connection status indicator
    last_command_time_ = std::chrono::steady_clock::now();
    ++total_commands_;

    if (resp.size() > 4096)
        fprintf(stderr, "[ipc] large response: %zu bytes for cmd=%s\n", resp.size(), cmd.c_str());
    // For large responses, set SO_LINGER so close() blocks until all
    // data is delivered to the client (macOS drops unread data on close).
    if (resp.size() > 4096) {
        struct linger lg = { 1, 2 };  // linger on, 2 second timeout
        ::setsockopt(fd, SOL_SOCKET, SO_LINGER, &lg, sizeof(lg));
    }
    bool ok = safe_write(fd, resp.c_str(), resp.size());
    if (!ok)
        fprintf(stderr, "[ipc] ERROR: safe_write failed for %zu bytes\n", resp.size());
    ::shutdown(fd, SHUT_WR);
    // Drain client's FIN so close doesn't RST and discard buffered data.
    char drain[64];
    while (::read(fd, drain, sizeof(drain)) > 0) {}
    ::close(fd);
    return true;
#endif
}

// ── The socket's own verbs ───────────────────────────────────────────────────
// Those the registry does not have, and those that answer differently here than by exec_command: other parameter
// names, "ok" instead of a new window's id, or paint cells taken as they are. Every other registry command is
// reached by its own name through the registry.

namespace {

struct Call : Params {
    TWwdosApp& app;
    Call(TWwdosApp& app, const KV& kv) : Params(kv), app(app) {}
};

struct Verb {
    const char* name;
    const char* needs;   // Params::missing, checked before it runs
    std::string (*run)(Call& c);
};

template <std::string (*F)(TWwdosApp&)>
std::string says(Call& c) { return F(c.app); }

std::string execCommand(Call& c) {
    const std::string name = c.str("name");
    fprintf(stderr, "[ipc] exec_command name=%s\n", name.c_str());
    std::string resp = exec_registry_command(c.app, name, c.kv);
    std::string said;   // a feature that words its own act keeps its answer off stderr too (a notebook's page)
    if (!ww::featuresSay(name, c.kv, said)) fprintf(stderr, "[ipc] exec_command result: %.80s\n", resp.c_str());
    return resp;
}

std::string createWindow(Call& c) {
    const std::string type = c.str("type"), colour = c.str("colour"), ink = c.str("ink");
    const WindowTypeSpec* spec = find_window_type_by_name(type);
    if (!spec) return resident::unknownWindowType(type);
    if (!spec->spawnable()) return "err unsupported type";
    (void)api_take_last_registered_window_id(c.app);   // forget a window registered before this one
    if (const char* err = spec->open(c.app, c.kv)) return err;
    std::string id = api_take_last_registered_window_id(c.app);
    if (id.empty()) return "{\"success\":true}";
    if (c.kv.count("title") && !Params::wasRead("title")) api_window_title(c.app, id, c.str("title"));      // a type that takes no title of its own
    if (c.has("x") && c.has("y") && !c.sized()) api_move_window(c.app, id, c.num("x"), c.num("y"));      // a type that only takes a place with a size
    std::string painted = colour.empty() && ink.empty() ? "" : api_window_colour(c.app, id, colour, ink);
    return "{\"success\":true,\"id\":\"" + id + "\"" +
           (painted.rfind("err", 0) == 0 ? ",\"colour_error\":\"" + painted + "\"" : "") + "}";
}

std::string patternMode(Call& c) {   // continuous|tiled
    if (c.str("mode") != "continuous" && c.str("mode") != "tiled") return "err mode is continuous or tiled";
    api_set_pattern_mode(c.app, c.str("mode"));
    return "ok";
}

std::string openWorkspace(Call& c) {
    return api_open_workspace_path(c.app, c.str("path")) ? "ok" : "err open workspace failed";
}

// moves = "id,x,y[,w,h];id,x,y;..." applied in one IPC round trip (glide, fall).
std::string moveMany(Call& c) {
    int applied = 0;
    std::istringstream all(c.str("moves"));
    std::string item, field;
    while (std::getline(all, item, ';')) {
        std::vector<std::string> f;
        std::istringstream one(item);
        while (std::getline(one, field, ',')) f.push_back(field);
        if (f.size() < 3) continue;
        api_move_window(c.app, f[0], std::atoi(f[1].c_str()), std::atoi(f[2].c_str()));
        if (f.size() >= 5)
            api_resize_window(c.app, f[0], std::atoi(f[3].c_str()), std::atoi(f[4].c_str()));
        ++applied;
    }
    return "{\"success\":true,\"applied\":" + std::to_string(applied) + "}";
}

std::string exportState(Call& c) {
    std::string path = c.str("path");
    if (path.empty()) path = "workspace_state.json";
    bool ok = api_save_workspace_path(c.app, path);
    fprintf(stderr, "[ipc] export_state path=%s ok=%s\n", path.c_str(), ok ? "true" : "false");
    return ok ? "ok" : "err export failed";
}

std::string importState(Call& c) {
    const std::string path = c.str("path");
    std::ifstream in(path.c_str());
    if (!in.is_open()) return "err cannot open import path";
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::string content = buffer.str();
    if (content.find("\"version\"") == std::string::npos || content.find("\"windows\"") == std::string::npos)
        return "err invalid snapshot";
    if (api_open_workspace_path(c.app, path)) return "ok";
    // A state snapshot has "rect" where a workspace has "bounds": try it again under that name.
    if (content.find("\"bounds\"") == std::string::npos)
        for (size_t pos = 0; (pos = content.find("\"rect\"", pos)) != std::string::npos; pos += 8)
            content.replace(pos, 6, "\"bounds\"");
    const std::string tmp = path + ".wwd-import-tmp.json";
    std::ofstream out(tmp.c_str(), std::ios::out | std::ios::trunc);
    if (!out.is_open()) return "err cannot write import temp";
    out << content;
    out.close();
    bool ok = api_open_workspace_path(c.app, tmp);
    ::unlink(tmp.c_str());
    return ok ? "ok" : "err import apply failed";
}

template <typename Draw>
std::string onCanvas(Call& c, Draw draw) {
    TPaintCanvasView* canvas = api_find_paint_canvas(c.app, c.str("id"));
    if (!canvas) return "err paint window not found";
    draw(*canvas);
    return "ok";
}

std::string paintCell(Call& c) {
    return onCanvas(c, [&](TPaintCanvasView& v) { v.putCell(c.num("x"), c.num("y"), c.num("fg", 15), c.num("bg")); });
}
std::string paintText(Call& c) {
    return onCanvas(c, [&](TPaintCanvasView& v) { v.putText(c.num("x"), c.num("y"), c.str("text"), c.num("fg", 15), c.num("bg")); });
}
template <void (TPaintCanvasView::*Shape)(int, int, int, int, bool)>
std::string paintShape(Call& c) {
    return onCanvas(c, [&](TPaintCanvasView& v) {
        (v.*Shape)(c.num("x0"), c.num("y0"), c.num("x1"), c.num("y1"), c.str("erase") == "1");
    });
}

std::string paintExport(Call& c) {   // into path=, or in the answer
    std::string text, path = c.str("path");
    std::string r = onCanvas(c, [&](TPaintCanvasView& v) { text = v.exportText(); });
    if (r != "ok") return r;
    if (path.empty()) return "{\"text\":\"" + json_escape(text) + "\"}";
    std::ofstream out(path.c_str());
    if (!out.is_open()) return "err cannot write file";
    out << text;
    return "ok";
}

std::string genLab(Call& c) {
    TGenerativeLabView* view = api_find_gen_lab_view(c.app, c.str("id"));
    return view ? view->handleApiAction(c.str("action"), c.kv) : "err gen_lab window not found";
}

const Verb kVerbs[] = {
    {"get_capabilities", "", [](Call&) { return get_command_capabilities_json(); }},
    {"get_window_types", "", [](Call&) { return get_window_types_json(); }},
    {"get_state", "", says<api_get_state>},
    {"get_canvas_size", "", says<api_get_canvas_size>},
    {"exec_command", "name!", execCommand},
    {"create_window", "", createWindow},
    {"move_window", "id/x/y", [](Call& c) { return api_move_window(c.app, c); }},
    {"resize_window", "", [](Call& c) {
        return c.has("id") && c.sized() ? api_resize_window(c.app, c) : "err missing id/width/height"; }},
    {"move_many", "moves", moveMany},
    {"pattern_mode", "", patternMode},
    {"open_workspace", "path!", openWorkspace},
    {"export_state", "", exportState},
    {"import_state", "path!", importState},
    {"send_text", "id or content", [](Call& c) {
        return api_send_text(c.app, c.str("id"), decode_if_base64(c.str("content")), c.str("mode", "append"), c.str("position", "end")); }},
    {"send_figlet", "id or text", [](Call& c) {
        return api_send_figlet(c.app, c.str("id"), c.str("text"), c.str("font", "standard"), c.num("width"), c.str("mode", "append")); }},
    {"room_chat_receive", "text!", [](Call& c) {
        return api_room_chat_receive(c.app, c.str("sender", "remote"), c.str("text"), normaliseMsgTs(c.str("ts"))); }},
    {"room_chat_pending", "", says<api_get_room_chat_pending>},
    {"room_chat_display_name", "", says<api_get_room_chat_display_name>},
    {"browser_fetch", "url", [](Call& c) { return api_browser_fetch(c.app, c.str("url")); }},
    {"paint_cell", "id/x/y", paintCell},
    {"paint_text", "id/x/y/text", paintText},
    {"paint_line", "id/x0/y0/x1/y1", paintShape<&TPaintCanvasView::putLine>},
    {"paint_rect", "id/x0/y0/x1/y1", paintShape<&TPaintCanvasView::putRect>},
    {"paint_export", "id", paintExport},
    {"gen_lab", "id or action", genLab},
};

std::string runVerb(TWwdosApp& app, const std::string& cmd, const KV& kv) {
    for (const Verb& verb : kVerbs) {
        if (cmd != verb.name) continue;
        Call c(app, kv);
        std::string refusal = c.missing(verb.needs);
        return refusal.empty() ? verb.run(c) : refusal;
    }
    for (const auto& c : get_command_capabilities())
        if (cmd == c.name) return exec_registry_command(app, cmd, kv);
    if (cmd.compare(0, 5, "open_") == 0 && find_window_type_by_name(cmd.substr(5))) return exec_registry_command(app, cmd, kv);   // any window type
    return resident::unknownCommand(cmd);
}

}  // namespace

// Many commands in one message, run in order in this one tick:
// lines=base64:<"cmd:a k=v\ncmd:b k=v\n...">. Returns {"results":["<resp a>","<resp b>",...]}.
static std::string runBatch(TWwdosApp& app, const std::string& lines) {
    std::string out = "{\"results\":[";
    std::istringstream in(lines);
    std::string line, cmd;
    const char* comma = "";
    int count = 0;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        bool allowed = line.rfind("cmd:batch", 0) != 0 && line.rfind("cmd:subscribe_events", 0) != 0 && ++count <= 200;
        std::string r = allowed ? run_command_line(app, line, cmd) : "err not allowed in a batch";
        while (!r.empty() && (r.back() == '\n' || r.back() == '\r')) r.pop_back();
        out += std::string(comma) + "\"" + json_escape(r) + "\"";
        comma = ",";
    }
    return out + "]}";
}

// Somebody with a pass changes only the windows they opened (docs/agent-api.md).
static std::string notTheirs(TWwdosApp& app, const std::string& cmd, const KV& kv) {
    if (ww::scopeOf(cmd, kv) != ww::Scope::Desk) return "";
    for (const char* k : {"id", "win", "window_id"}) {
        TWindow* w = kv.count(k) ? ww::deskFind(app, kv.at(k)) : nullptr;
        const std::string owner = w ? resident::ownerName(w) : "";
        if (w && owner != resident::currentWho().actor) return "err may: " + kv.at(k) + " is " + (owner.empty() ? "the person's" : owner + "'s") + ", and a pass changes only its own windows";
    }
    return "";
}

// id=Bank is the window called Bank, when one window and no id is called that.
static void idsOfNames(TWwdosApp& app, KV& kv) {
    auto lower = [](std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; };
    for (const char* k : {"id", "win", "window_id"}) {
        auto it = kv.find(k);
        if (it == kv.end() || it->second.empty() || ww::deskFind(app, it->second)) continue;
        const std::string wanted = lower(it->second);
        TWindow* found = nullptr;
        int n = 0;
        for (TWindow* w : ww::deskWindows()) if (const char* t = w->getTitle(200)) if (lower(t) == wanted) { found = w; ++n; }
        if (n == 1) it->second = ww::deskIdOf(app, found);
    }
}

std::string run_command_line(TWwdosApp& app, const std::string& line, std::string& cmd) {
    KV kv = parse_line(line, cmd);
    idsOfNames(app, kv);
    resident::ipcBegin(cmd, kv);
    const bool pass = kv.count("may");
    std::set<std::string> outer;                    // one command can run another: each has its own list of what it read
    outer.swap(Params::read());
    std::string resp = ww::refusal(cmd, kv);
    if (pass && resp.empty()) resp = notTheirs(app, cmd, kv);
    if (!resp.empty()) {
        // not on the caller's pass
    } else if (cmd == "batch") {
        resp = runBatch(app, decode_if_base64(kv["lines"]));
    } else {
        // The Laws of Jam: a resident in WITNESS may not act; in FOLLOW it acts only after someone else.
        resp = resident::modeGate(cmd == "exec_command" ? kv["name"] : cmd, kv);
        if (resp.empty()) {
            // The act log shows these two as empty when they are left out.
            if (cmd == "create_window") kv["type"];
            if (cmd == "pattern_mode") kv["mode"];
            resp = runVerb(app, cmd, kv);
        }
    }
    if (cmd != "batch") {
        const std::string unread = ww::moanAbout(cmd == "exec_command" ? kv["name"] : cmd, kv, resp);
        if (!unread.empty() && resp.compare(0, 2, "{\"") == 0 && resp.back() == '}')      // so they hear of it now
            resp.insert(resp.size() - 1, ",\"not_read\":\"" + unread + "\"");
        else if (!unread.empty() && resp == "ok") resp += " (not read: " + unread + ")";
    }
    outer.swap(Params::read());
    resp += "\n";
    resident::ipcEnd(cmd, kv, resp);
    return resp;
}

ApiIpcServer::ConnectionStatus ApiIpcServer::getConnectionStatus() const {
    ConnectionStatus s;
    s.listening = (fd_listen_ >= 0);
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - last_command_time_).count();
    s.api_active = (total_commands_ > 0 && elapsed < 10);
    s.client_count = static_cast<int>(event_subscribers_.size());
    return s;
}

// The person's gestures: push new ones to subscribers ("gesture" events) and answer the
// person_wait connections that have one, or whose time is up.
void ApiIpcServer::serveGestures() {
#ifndef _WIN32
    uint64_t last = resident::gestureLast();
    if (gesturePublished_ > last) gesturePublished_ = last;
    while (gesturePublished_ < last) {
        ++gesturePublished_;
        std::string g = resident::gestureJson(gesturePublished_);
        if (!g.empty()) publish_event("gesture", g);
    }
    if (waiters_.empty()) return;
    auto now = std::chrono::steady_clock::now();
    for (auto it = waiters_.begin(); it != waiters_.end();) {
        if (it->upTo) {
            bool done = false;
            const std::string resp = resident::resultsOf(it->since, it->upTo, done) + "\n";
            if (!done && now < it->deadline) { ++it; continue; }
            (void)safe_write(it->fd, resp.c_str(), resp.size());
            ::shutdown(it->fd, SHUT_WR);
            ::close(it->fd);
            it = waiters_.erase(it);
            continue;
        }
        int count = 0;
        bool room = !it->room.empty();
        std::string list = room ? resident::roomSince(it->since, it->room, count)
                                : resident::gesturesSince(it->since, it->limit, it->kinds, count);
        bool late = now >= it->deadline;
        if (!count && !late) { ++it; continue; }
        std::string resp = "{\"last\":" + std::to_string(room ? resident::roomLast() : last) + ",\"count\":" +
                           std::to_string(count) + ",\"timeout\":" + (count ? "false" : "true") +
                           (room ? ",\"messages\":" : ",\"gestures\":") + list + "}\n";
        (void)safe_write(it->fd, resp.c_str(), resp.size());
        ::shutdown(it->fd, SHUT_WR);
        ::close(it->fd);
        it = waiters_.erase(it);
    }
#endif
}

void ApiIpcServer::publish_event(const char* event_type, const std::string& payload_json) {
#ifndef _WIN32
    if (event_subscribers_.empty()) return;
    std::string msg = "{\"type\":\"event\",\"seq\":" + std::to_string(next_event_seq_++) + ",\"event\":\"" +
                      event_type + "\",\"payload\":" + payload_json + "}\n";
    // The sockets do not block: a subscriber that has gone, or whose buffer is full, is dropped rather than
    // stalling the event loop.
    for (auto it = event_subscribers_.begin(); it != event_subscribers_.end();) {
        if (safe_write(*it, msg.data(), msg.size())) {
            ++it;
        } else {
            ::close(*it);
            it = event_subscribers_.erase(it);
        }
    }
#endif
}

void ApiIpcServer::stop() {
#ifndef _WIN32
    stopWake_ = true;
    if (wakeThread_.joinable()) wakeThread_.join();
    for (auto& w : waiters_) ::close(w.fd);
    waiters_.clear();
    // Close all event subscriber fds.
    for (int sub_fd : event_subscribers_) ::close(sub_fd);
    event_subscribers_.clear();

    if (fd_listen_ >= 0) {
        ::close(fd_listen_);
        fd_listen_ = -1;
    }
    if (!sock_path_.empty()) {
        ::unlink(sock_path_.c_str());
    }
#endif
}
