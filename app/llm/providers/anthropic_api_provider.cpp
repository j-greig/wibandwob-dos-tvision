/*---------------------------------------------------------*/
/*                                                         */
/*   anthropic_api_provider.cpp - Anthropic API Provider   */
/*                                                         */
/*---------------------------------------------------------*/

#include "anthropic_api_provider.h"
#include "../base/auth_config.h"
#include "../../core/json_utils.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>

AnthropicAPIProvider::~AnthropicAPIProvider() {
    cancel();
}

std::string AnthropicAPIProvider::apiKey() const {
    if (AuthConfig::instance().safe()) return "";
    if (!runtimeKey.empty()) return runtimeKey;
    const char* env = keyEnv.empty() ? nullptr : std::getenv(keyEnv.c_str());
    return env ? env : "";
}

LLMResponse AnthropicAPIProvider::blankResponse() const {
    LLMResponse r;
    r.provider_name = getProviderName();
    r.model_used = model;
    return r;
}

LLMResponse AnthropicAPIProvider::errorResponse(const std::string& why) const {
    LLMResponse r = blankResponse();
    r.is_error = true;
    r.error_message = why;
    return r;
}

bool AnthropicAPIProvider::sendQuery(const LLMRequest& request, ResponseCallback callback) {
    if (isBusy() || request.message.empty()) return false;

    const std::string key = apiKey();
    std::string why = problem();
    if (why.empty() && !pipe.startPost(endpoint, {"x-api-key: " + key, "anthropic-version: 2023-06-01"},
                                       requestJson(request), 30, false))
        why = "Failed to execute curl";
    if (!why.empty()) {
        if (callback) callback(errorResponse(why));
        return false;
    }

    // The key itself never goes to the log.
    fprintf(stderr, "DEBUG: Anthropic API call (async): POST %s (key len=%zu)\n", endpoint.c_str(), key.size());
    pendingCallback = callback;
    pendingMessage = request.message;
    return true;
}

void AnthropicAPIProvider::cancel() {
    if (!isBusy()) return;
    pipe.stop();
    ResponseCallback callback = std::move(pendingCallback);
    pendingCallback = nullptr;
    if (callback) callback(errorResponse("Request cancelled by user"));
}

void AnthropicAPIProvider::poll() {
    if (!pipe.finished()) return;

    LLMResponse response;
    if (pipe.status != 0 || pipe.output.empty())
        response = errorResponse("Curl failed or empty response. Exit code: " + std::to_string(pipe.status));
    else
        response = parseResponse(pipe.output);

    if (!response.is_error) {
        conversation.push_back({"user", pendingMessage});
        if (!response.result.empty()) conversation.push_back({"assistant", response.result});
    }

    ResponseCallback callback = std::move(pendingCallback);
    pendingCallback = nullptr;
    if (callback) callback(response);
}

void AnthropicAPIProvider::configure(const ProviderConfig& config) {
    if (!config.model.empty()) model = config.model;
    if (!config.endpoint.empty()) endpoint = config.endpoint;
    keyEnv = config.apiKeyEnv.empty() ? "ANTHROPIC_API_KEY" : config.apiKeyEnv;
    if (apiKey().empty())
        fprintf(stderr, "INFO: Anthropic API key not in env (%s); it can be set in Tools > API Key\n", keyEnv.c_str());
}

std::string AnthropicAPIProvider::requestJson(const LLMRequest& request) const {
    std::ostringstream json;
    json << "{\"model\":\"" << json_escape(model) << "\",\"max_tokens\":4096";
    if (!request.system_prompt.empty())
        json << ",\"system\":\"" << json_escape(request.system_prompt) << "\"";
    json << ",\"messages\":[";
    for (const auto& turn : conversation)
        json << "{\"role\":\"" << turn.first << "\",\"content\":\"" << json_escape(turn.second) << "\"},";
    json << "{\"role\":\"user\",\"content\":\"" << json_escape(request.message) << "\"}]}";
    return json.str();
}

// {"content":[{"type":"text","text":"..."}], ...}
LLMResponse AnthropicAPIProvider::parseResponse(const std::string& raw) const {
    const std::string shown = "RAW_RESPONSE: " + (raw.size() > 800 ? raw.substr(0, 800) + "..." : raw);
    const size_t content = json_find_value(raw, "content");
    if (content == std::string::npos) return errorResponse("No content found in response. Raw: " + shown);

    size_t end = 0;
    LLMResponse r = blankResponse();
    r.result = json_string_field(raw, "text", content, &end);
    return end == std::string::npos ? errorResponse("No text field found. Raw: " + shown) : r;
}
