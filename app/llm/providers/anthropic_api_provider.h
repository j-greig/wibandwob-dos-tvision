/*---------------------------------------------------------*/
/*                                                         */
/*   anthropic_api_provider.h - Anthropic API Provider     */
/*   The Messages API through curl, one reply at a time    */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef ANTHROPIC_API_PROVIDER_H
#define ANTHROPIC_API_PROVIDER_H

#include "../base/command_pipe.h"
#include "../base/illm_provider.h"

#include <string>
#include <utility>
#include <vector>

class AnthropicAPIProvider : public ILLMProvider {
public:
    ~AnthropicAPIProvider() override;

    bool sendQuery(const LLMRequest& request, ResponseCallback callback) override;
    std::string problem() const override { return apiKey().empty() ? "API key not configured" : ""; }
    bool isBusy() const override { return pipe.running(); }
    void cancel() override;
    void poll() override;

    std::string getProviderName() const override { return "anthropic_api"; }
    void configure(const ProviderConfig& config) override;
    // The key given in Tools > API Key.
    void setApiKey(const std::string& key) { runtimeKey = key; }

private:
    std::string endpoint = "https://api.anthropic.com/v1/messages";
    std::string model = "claude-sonnet-4-6";
    std::string keyEnv;       // the environment variable that holds the key; none until configured
    std::string runtimeKey;   // given in Tools > API Key: goes before the environment's

    CommandPipe pipe;
    ResponseCallback pendingCallback;
    std::string pendingMessage;
    std::vector<std::pair<std::string, std::string>> conversation;   // role, text

    // Read at every call, never kept: "" while the operator's safe mode is on.
    std::string apiKey() const;
    std::string requestJson(const LLMRequest& request) const;
    LLMResponse blankResponse() const;
    LLMResponse errorResponse(const std::string& why) const;
    LLMResponse parseResponse(const std::string& raw) const;
};

#endif // ANTHROPIC_API_PROVIDER_H
