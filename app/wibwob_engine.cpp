/*---------------------------------------------------------*/
/*                                                         */
/*   wibwob_engine.cpp - LLM Provider Integration Engine  */
/*                                                         */
/*---------------------------------------------------------*/

#include "wibwob_engine.h"
#include "llm/base/auth_config.h"
#include "llm/base/path_search.h"
#include "llm/providers/anthropic_api_provider.h"
#include "llm/providers/claude_code_sdk_provider.h"

#include <cstdio>

const LLMConfig& WibWobEngine::settings() {
    if (!config) {
        config = std::make_unique<LLMConfig>();
        // The app is commonly launched from either the repo root or build/app.
        const std::string from = config->load(ww_find_first_existing_upwards(
            {"app/llm/config/llm_config.json", "llm/config/llm_config.json"}, 6));
        fprintf(stderr, "[wibwob] LLM config from %s\n", from.c_str());
    }
    return *config;
}

ILLMProvider* WibWobEngine::provider() {
    if (current) return current.get();

    problem.clear();
    const AuthConfig& auth = AuthConfig::instance();
    if (!auth.hasAuth()) {
        fprintf(stderr, "[wibwob] No auth available — LLM disabled. "
                        "Run 'claude /login' or set ANTHROPIC_API_KEY.\n");
        return nullptr;
    }
    std::unique_ptr<ILLMProvider> made;
    if (auth.isClaudeCode()) made = std::make_unique<ClaudeCodeSDKProvider>();
    else made = std::make_unique<AnthropicAPIProvider>();
    // One switched off in the config is not configured: the direct API then reads no key and cannot run.
    const ProviderConfig c = settings().provider(made->getProviderName());
    if (c.enabled) made->configure(c);
    problem = made->problem();
    fprintf(stderr, "[wibwob] Auth mode %s, provider %s: %s\n", auth.modeName(), made->getProviderName().c_str(),
            problem.empty() ? "ready" : problem.c_str());
    if (problem.empty()) current = std::move(made);
    return current.get();
}

bool WibWobEngine::sendQuery(const std::string& query, ILLMProvider::ResponseCallback callback) {
    if (!provider() || query.empty()) {
        LLMResponse response;
        response.is_error = true;
        response.error_message = "No provider available or empty query";
        if (callback) callback(response);
        return false;
    }
    LLMRequest request;
    request.message = query;
    request.system_prompt = systemPrompt;
    return current->sendQuery(request, callback);
}

std::string WibWobEngine::getCurrentProvider() {
    return provider() ? current->getProviderName() : "none";
}

std::string WibWobEngine::getCurrentModel() {
    if (!provider()) return "unknown";
    if (current->getProviderName() == "claude_code_sdk") return "sonnet";   // the alias the CLI is asked for
    const std::string model = settings().provider(current->getProviderName()).model;
    return model.empty() ? "unknown" : model;
}

void WibWobEngine::setApiKey(const std::string& key) {
    if (key.empty()) return;
    auto made = std::make_unique<AnthropicAPIProvider>();
    made->configure(settings().provider(made->getProviderName()));
    made->setApiKey(key);
    current = std::move(made);
    fprintf(stderr, "[wibwob] anthropic_api provider active with the given key (len=%zu)\n", key.size());
}
