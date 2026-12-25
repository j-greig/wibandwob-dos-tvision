/*---------------------------------------------------------*/
/*                                                         */
/*   illm_provider.h - Abstract LLM Provider Interface    */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef ILLM_PROVIDER_H
#define ILLM_PROVIDER_H

#include "llm_config.h"

#include <functional>
#include <string>

struct LLMResponse {
    std::string result;
    bool is_error = false;
    std::string error_message;
    std::string model_used;
    std::string provider_name;
};

struct LLMRequest {
    std::string message;
    std::string system_prompt;
};

struct StreamChunk {
    enum Type { CONTENT_DELTA, MESSAGE_COMPLETE, ERROR_OCCURRED };
    Type type;
    std::string content;         // the new words, or the whole reply for MESSAGE_COMPLETE
    std::string error_message;
};

using StreamingCallback = std::function<void(const StreamChunk&)>;

// Every method runs on the main thread; answers are delivered from poll().
class ILLMProvider {
public:
    using ResponseCallback = std::function<void(const LLMResponse&)>;

    virtual ~ILLMProvider() = default;

    // False when the question could not be sent; the callback has then been told why.
    virtual bool sendQuery(const LLMRequest& request, ResponseCallback callback) = 0;
    // Sends the reply as it is written; false when it could not be sent, or this provider cannot stream.
    virtual bool sendStreamingQuery(const std::string& /*query*/, StreamingCallback /*callback*/,
                                    const std::string& /*systemPrompt*/) { return false; }
    // Why it cannot run, as one line for the person ("" when it can).
    virtual std::string problem() const = 0;
    virtual bool isBusy() const = 0;
    virtual void cancel() = 0;
    virtual void poll() = 0;

    virtual std::string getProviderName() const = 0;
    virtual void configure(const ProviderConfig& config) = 0;

    bool isAvailable() const { return problem().empty(); }
};

#endif // ILLM_PROVIDER_H
