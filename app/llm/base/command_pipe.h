// A shell command whose output is read from the event loop, without waiting for it: the model CLIs, curl.
// Everything runs on the main thread but the reaping of a command that was stopped.
#ifndef COMMAND_PIPE_H
#define COMMAND_PIPE_H

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

// One word for sh, whatever is in it: nothing is special between single quotes but the single quote itself.
// Text from a command, a file name, a chat or a model goes into a shell command through here and no other way.
inline std::string shell_quote(const std::string& s)
{
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else if (c != '\0') out += c;
    }
    return out + "'";
}

inline void set_nonblocking(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

// Adds what a non-blocking fd has now to `into`; false when the other end has closed.
inline bool read_available(int fd, std::string& into)
{
    char buf[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof buf);
        if (n > 0) into.append(buf, static_cast<size_t>(n));
        else if (n < 0 && errno == EINTR) continue;
        else return n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK);
    }
}

class CommandPipe {
public:
    CommandPipe() = default;
    ~CommandPipe() { stop(); }
    CommandPipe(const CommandPipe&) = delete;
    CommandPipe& operator=(const CommandPipe&) = delete;

    std::string output;   // what the command has written so far
    int status = 0;       // pclose's answer, once finished() has said true

    bool running() const { return pipe_ != nullptr; }

    bool start(const std::string& command)
    {
        stop();
        output.clear();
        pipe_ = popen(command.c_str(), "r");
        if (!pipe_) return false;
        set_nonblocking(fileno(pipe_));
        return true;
    }

    // POSTs a JSON body with curl. The body goes through a private temp file, gone when the command is.
    bool startPost(const std::string& url, const std::vector<std::string>& headers, const std::string& body,
                   int maxSeconds, bool quiet)
    {
        stop();
        char path[] = "/tmp/wwdos_post_XXXXXX";
        const int fd = mkstemp(path);
        if (fd < 0) return false;
        const ssize_t written = write(fd, body.data(), body.size());
        close(fd);
        std::string command = "curl -sS --max-time " + std::to_string(maxSeconds) +
                              " -H \"Content-Type: application/json\"";
        for (const auto& h : headers) command += " -H " + shell_quote(h);
        command += " -X POST " + shell_quote(url) + " --data @" + path + (quiet ? " 2>/dev/null" : "");
        const bool ok = written == static_cast<ssize_t>(body.size()) && start(command);
        bodyFile_ = path;
        if (!ok) removeBody();
        return ok;
    }

    // Reads what has arrived; true once, when the command has ended.
    bool finished()
    {
        if (!pipe_ || read_available(fileno(pipe_), output)) return false;
        status = pclose(pipe_);
        pipe_ = nullptr;
        removeBody();
        return true;
    }

    // Ends the reading. The command may go on until it next writes, and pclose waits for it: that wait is not
    // the desktop's.
    void stop()
    {
        if (FILE* p = pipe_) std::thread([p] { pclose(p); }).detach();
        pipe_ = nullptr;
        removeBody();
    }

private:
    FILE* pipe_ = nullptr;
    std::string bodyFile_;

    void removeBody()
    {
        if (!bodyFile_.empty()) unlink(bodyFile_.c_str());
        bodyFile_.clear();
    }
};

#endif // COMMAND_PIPE_H
