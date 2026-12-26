#include "mind.h"

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

#include "llm/base/auth_config.h"

namespace mind {

struct Job {
    std::mutex m;
    bool done = false;
    int code = -1;
    std::string out;
};

namespace {
std::string g_cli;
long g_waitMs = 20000;
}

void start(const std::string& cli) {
    const char* off = std::getenv("WWDOS_MIND");
    if (off && std::string(off) == "0") return;
    const char* cmd = std::getenv("WWDOS_MIND_CMD");
    g_cli = cmd && *cmd ? cmd : cli;
    const char* wait = std::getenv("WWDOS_MIND_WAIT_MS");
    if (wait && *wait) g_waitMs = std::atol(wait);
}
bool on() { return !g_cli.empty() && !AuthConfig::instance().safe(); }
long waitMs() { return g_waitMs; }

std::string shellQuote(const std::string& s) {
    std::string o = "\"";
    for (char c : s) { if (c == '"' || c == '\\' || c == '$' || c == '`') o += '\\'; o += c; }
    return o + "\"";
}

std::string command(const std::string& cli, const std::string& system, const std::string& prompt, const char* model) {
    return "cd /tmp && " + shellQuote(cli) + " -p --model " + model + " --output-format text --no-session-persistence"
           " --tools \"\" --strict-mcp-config --setting-sources \"\" --system-prompt " + shellQuote(system) + " " + shellQuote(prompt) + " </dev/null 2>/dev/null";
}

Asked ask(const std::string& system, const std::string& prompt, const char* model) { return run(command(g_cli, system, prompt, model)); }

Asked run(const std::string& line) {
    auto job = std::make_shared<Job>();
    std::thread([job, line]() {
        std::string out;
        int code = -1;
        if (FILE* p = popen(line.c_str(), "r")) {
            char buf[4096];
            while (fgets(buf, sizeof buf, p)) out += buf;
            code = pclose(p);
        }
        std::lock_guard<std::mutex> lk(job->m);
        job->out = out;
        job->code = code;
        job->done = true;
    }).detach();
    return job;
}

bool done(const Asked& job) {
    if (!job) return true;
    std::lock_guard<std::mutex> lk(job->m);
    return job->done;
}

bool reply(const Asked& job, std::string& out) {
    if (!job) return false;
    std::lock_guard<std::mutex> lk(job->m);
    if (!job->done || job->code != 0) return false;
    out = job->out;
    return out.find_first_not_of(" \t\r\n") != std::string::npos;
}

}  // namespace mind
