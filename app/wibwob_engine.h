/*---------------------------------------------------------*/
/*                                                         */
/*   wibwob_engine.h - LLM Provider Integration Engine    */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef WIBWOB_ENGINE_H
#define WIBWOB_ENGINE_H

#include "llm/base/illm_provider.h"

#include <memory>
#include <string>

// Picks the provider that fits how the person is signed in (AuthConfig) and hands questions to it.
// The choice is made when a provider is first needed, and again each time until one can be used.
class WibWobEngine {
public:
    ~WibWobEngine() { cancel(); }

    bool sendQuery(const std::string& query, ILLMProvider::ResponseCallback callback);
    void poll() { if (current) current->poll(); }
    void cancel() { if (current) current->cancel(); }
    bool isBusy() const { return current && current->isBusy(); }

    void setSystemPrompt(const std::string& prompt) { systemPrompt = prompt; }
    const std::string& getSystemPrompt() const { return systemPrompt; }

    // The provider in use, or null when none can be; providerProblem() then says why, when a provider was
    // tried and could not run.
    ILLMProvider* provider();
    const std::string& providerProblem() const { return problem; }
    std::string getCurrentProvider();
    std::string getCurrentModel();

    // The key from Tools > API Key: switches to the direct API.
    void setApiKey(const std::string& key);

private:
    std::unique_ptr<LLMConfig> config;
    std::unique_ptr<ILLMProvider> current;
    std::string problem;
    std::string systemPrompt = "You are wib&wob, a helpful AI assistant integrated into a Turbo Vision TUI application.";

    const LLMConfig& settings();
};

#endif // WIBWOB_ENGINE_H
