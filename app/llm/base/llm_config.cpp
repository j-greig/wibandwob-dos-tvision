/*---------------------------------------------------------*/
/*                                                         */
/*   llm_config.cpp - LLM Configuration                    */
/*                                                         */
/*---------------------------------------------------------*/

#include "llm_config.h"
#include "../../core/json_utils.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {

// The {...} that is the value of key, or "".
std::string objectField(const std::string& json, const std::string& key)
{
    const size_t open = json_find_value(json, key);
    if (open == std::string::npos || json[open] != '{') return "";
    int depth = 0;
    for (size_t i = open; i < json.size(); ++i) {
        if (json[i] == '"') {
            json_read_string(json, i, &i);
            --i;   // the loop steps past the closing quote
        } else if (json[i] == '{') {
            ++depth;
        } else if (json[i] == '}' && --depth == 0) {
            return json.substr(open, i - open + 1);
        }
    }
    return "";
}

// The value of key as text, whether it is written as a string, a number or a word; "" when there is none.
std::string scalarField(const std::string& json, const std::string& key)
{
    const size_t at = json_find_value(json, key);
    if (at == std::string::npos) return "";
    if (json[at] == '"') return json_read_string(json, at);
    return json.substr(at, json.find_first_of(", \t\r\n}", at) - at);
}

const char* const kDefaults = R"({
  "providers": {
    "claude_code_sdk": {
      "model": "claude-sonnet-4-6",
      "maxTurns": 50,
      "nodeScriptPath": "app/llm/sdk_bridge/claude_sdk_bridge.js"
    },
    "anthropic_api": {
      "model": "claude-sonnet-4-6",
      "endpoint": "https://api.anthropic.com/v1/messages",
      "apiKeyEnv": "ANTHROPIC_API_KEY"
    }
  }
})";

} // namespace

std::string LLMConfig::load(const std::string& path)
{
    std::ifstream file(path);
    std::stringstream text;
    text << file.rdbuf();
    if (!path.empty() && file.is_open() && parse(text.str())) return path;
    parse(kDefaults);
    return "the built-in defaults";
}

ProviderConfig LLMConfig::provider(const std::string& name) const
{
    auto it = providers.find(name);
    return it != providers.end() ? it->second : ProviderConfig{};
}

bool LLMConfig::parse(const std::string& json)
{
    providers.clear();
    const std::string all = objectField(json, "providers");
    if (all.empty()) return false;

    for (const char* name : {"claude_code_sdk", "anthropic_api"}) {
        const std::string one = objectField(all, name);
        if (one.empty()) continue;
        ProviderConfig c;
        const std::string enabled = scalarField(one, "enabled");
        c.enabled = enabled.empty() || enabled == "true" || enabled == "1";
        c.model = json_string_field(one, "model");
        c.endpoint = json_string_field(one, "endpoint");
        c.apiKeyEnv = json_string_field(one, "apiKeyEnv");
        c.nodeScriptPath = json_string_field(one, "nodeScriptPath");
        c.maxTurns = std::atoi(scalarField(one, "maxTurns").c_str());
        providers[name] = c;
    }

    const ProviderConfig api = provider("anthropic_api");
    return !providers.count("anthropic_api") || !api.enabled || !api.endpoint.empty();
}
