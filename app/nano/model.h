// The small model that turns a sentence into a program (docs/ask.md): an encoder and a decoder of a few hundred thousand
// weights, trained in tools/local_agent/nano, compiled into every build. No network, no key, no thread: a sentence takes a
// few hundredths of a second. It either says a word of its language or points at a word of the sentence, so names and
// numbers it has never seen come through as they were typed.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "grammar.h"

namespace nano {

Words tokens(const std::string& sentence);

class Model {
public:
    // The file runtime.py export writes. False when it is not one.
    bool load(const unsigned char* data, size_t size);
    bool ready() const { return !tensors.empty(); }
    const Table& table() const { return language; }
    // The program for a sentence, and in sure, when asked for, how sure it was of its least sure word (0 to 1).
    Words program(const std::string& sentence, double* sure = nullptr) const;

private:
    struct Tensor { int rows = 0, cols = 0; std::vector<float> v; const float* row(int i) const { return v.data() + (size_t)i * cols; } };
    using Rows = std::vector<std::vector<float>>;
    struct Memory { std::vector<float> k, v; int n = 0; };
    const Tensor& at(const std::string& name) const { return tensors.at(name); }
    std::vector<float> times(const std::string& name, const std::vector<float>& x) const;       // weight x, and its bias when it has one
    std::vector<float> norm(const std::string& name, const std::vector<float>& x) const;
    std::vector<float> feed(const std::string& layer, const std::vector<float>& x) const;
    void remember(const std::string& attn, const std::vector<float>& x, Memory& m) const;
    std::vector<float> attend(const std::string& attn, const std::vector<float>& x, const Memory& m) const;
    Rows encode(const Words& in) const;
    int number(const char* key) const { return cfg.at(key); }

    std::map<std::string, int> cfg, inputs, outputs;
    Words says;                                            // the words it can say
    std::map<std::string, bool> own;                       // those that belong to the language
    std::map<std::string, Tensor> tensors;
    Table language;
};

// The model this program was built with.
const Model& builtIn();

}  // namespace nano
