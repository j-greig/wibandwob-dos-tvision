/*---------------------------------------------------------*/
/*                                                         */
/*   llm_config.h - LLM Configuration                      */
/*                                                         */
/*---------------------------------------------------------*/

#ifndef LLM_CONFIG_H
#define LLM_CONFIG_H

#include <map>
#include <string>

// One provider's section of llm_config.json. An empty or zero field leaves the provider's own default.
struct ProviderConfig {
    bool enabled = true;
    std::string model;
    std::string endpoint;
    std::string apiKeyEnv;
    std::string nodeScriptPath;
    int maxTurns = 0;
};

class LLMConfig {
public:
    // Reads the file at path; the built-in defaults when it is missing or not usable.
    // Returns where the settings came from, for the log.
    std::string load(const std::string& path);

    ProviderConfig provider(const std::string& name) const;

private:
    std::map<std::string, ProviderConfig> providers;
    bool parse(const std::string& json);
};

#endif // LLM_CONFIG_H
