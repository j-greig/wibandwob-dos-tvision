// Running the small model: model.h. The arithmetic is runtime.py's, one row at a time.
#include "model.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

extern const unsigned char kNanoModel[];                   // app/nano/embed.cmake makes it from nano.bin
extern const unsigned kNanoModelSize;

namespace nano {
namespace {

float half(const unsigned char* p) {
    const unsigned h = p[0] | p[1] << 8, e = h >> 10 & 31, m = h & 1023;
    const float v = e == 0 ? std::ldexp((float)m, -24) : e == 31 ? INFINITY : std::ldexp((float)(m + 1024), (int)e - 25);
    return h & 0x8000 ? -v : v;
}
float dot(const float* a, const float* b, int n) { float s = 0; for (int i = 0; i < n; ++i) s += a[i] * b[i]; return s; }
void add(std::vector<float>& a, const std::vector<float>& b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; }
void add(std::vector<float>& a, const float* b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; }
void soften(std::vector<float>& x) {
    const float top = *std::max_element(x.begin(), x.end());
    float sum = 0;
    for (float& v : x) sum += v = std::exp(v - top);
    for (float& v : x) v /= sum;
}

std::string lower(std::string s) { for (char& c : s) c = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); return s; }
int shape(const std::string& t) {
    const auto has = [&](int (*f)(int)) { return std::any_of(t.begin(), t.end(), [&](unsigned char c) { return c < 128 && f(c); }); };
    const unsigned char c = (unsigned char)t[0];
    if (std::isdigit(c)) return 1;
    if (t.size() > 1 && has(std::isupper) && !has(std::islower)) return 2;
    if (c < 128 && std::isupper(c)) return 3;
    if (t == "'" || t == "\"") return 4;
    return c < 128 && std::isalnum(c) ? 0 : 5;
}
// Where a copied word came from: its first place after the last one copied, else its first.
int place(const Words& in, const std::string& w, int last) {
    int first = -1;
    for (int i = 0; i < (int)in.size(); ++i) if (in[i] == w) { if (i > last) return i; if (first < 0) first = i; }
    return first;
}

}  // namespace

Words tokens(const std::string& s) {
    Words out;
    const auto word = [](unsigned char c) { return c < 128 && (std::isalpha(c) || c == '_' || c == '$'); };
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        size_t e = i + 1;
        if (std::isspace(c)) { i = e; continue; }
        if (word(c)) while (e < s.size() && word((unsigned char)s[e])) ++e;
        else if (std::isdigit(c)) while (e < s.size() && std::isdigit((unsigned char)s[e])) ++e;
        else if (c >= 0xC0) while (e < s.size() && ((unsigned char)s[e] & 0xC0) == 0x80) ++e;
        out.push_back(s.substr(i, e - i));
        i = e;
    }
    return out;
}

bool Model::load(const unsigned char* data, size_t size) {
    *this = Model();
    const char* text = (const char*)data;
    static const char kMark[] = "\nend\n";
    const char* end = size > 6 && !std::memcmp(text, "NANO2\n", 6) ? std::search(text, text + size, kMark, kMark + 5) : text + size;
    if (end == text + size) return false;
    const unsigned char* body = (const unsigned char*)end + 5;
    const size_t have = size - (size_t)(body - data);
    std::string line;
    for (const char* p = text + 6; p <= end; ++p) {
        if (*p != '\n') { line += *p; continue; }
        const Words w = split(line);
        line.clear();
        if (w.size() < 2) continue;
        const Words rest(w.begin() + 2, w.end()), all(w.begin() + 1, w.end());
        if (w[0] == "cfg") cfg[w[1]] = std::atoi(rest.at(0).c_str());
        else if (w[0] == "in") for (const auto& x : all) { const int n = (int)inputs.size(); inputs[x] = n; }
        else if (w[0] == "out") for (const auto& x : all) { outputs[x] = (int)says.size(); says.push_back(x); }
        else if (w[0] == "own") for (const auto& x : all) own[x] = true;
        else if (w[0] == "set") language.sets[w[1]] = rest;
        else if (w[0] == "verb") language.verbs[w[1]] = rest;
        else if ((w[0] == "q8" || w[0] == "f16") && rest.size() == 3) {
            Tensor t;
            t.rows = std::atoi(rest[0].c_str()); t.cols = std::atoi(rest[1].c_str());
            const size_t n = (size_t)t.rows * t.cols, off = (size_t)std::atol(rest[2].c_str());
            const bool q8 = w[0] == "q8";
            if (off + (q8 ? n + 2 * (size_t)t.rows : 2 * n) > have) { *this = Model(); return false; }
            t.v.resize(n);
            for (size_t i = 0; i < n; ++i) t.v[i] = q8 ? (float)(int8_t)body[off + i] * half(body + off + n + 2 * (i / t.cols)) : half(body + off + 2 * i);
            tensors[w[1]] = std::move(t);
        }
    }
    return ready();
}

std::vector<float> Model::times(const std::string& name, const std::vector<float>& x) const {
    const Tensor& w = at(name + "weight");
    const auto b = tensors.find(name + "bias");
    std::vector<float> out((size_t)w.rows);
    for (int i = 0; i < w.rows; ++i) out[i] = dot(w.row(i), x.data(), w.cols) + (b == tensors.end() ? 0 : b->second.v[i]);
    return out;
}

std::vector<float> Model::norm(const std::string& name, const std::vector<float>& x) const {
    const Tensor &w = at(name + "weight"), &b = at(name + "bias");
    float mean = 0, var = 0;
    for (float v : x) mean += v;
    mean /= x.size();
    for (float v : x) var += (v - mean) * (v - mean);
    const float k = 1 / std::sqrt(var / x.size() + 1e-5f);
    std::vector<float> out(x.size());
    for (size_t i = 0; i < x.size(); ++i) out[i] = (x[i] - mean) * k * w.v[i] + b.v[i];
    return out;
}

std::vector<float> Model::feed(const std::string& p, const std::vector<float>& x) const {
    auto h = times(p + "linear1.", x);
    for (float& v : h) v = std::max(0.f, v);
    return times(p + "linear2.", h);
}

// One matrix holds what to ask, what to be found by and what to give, one under the other.
void Model::remember(const std::string& p, const std::vector<float>& x, Memory& m) const {
    const Tensor &w = at(p + "in_proj_weight"), &b = at(p + "in_proj_bias");
    const int d = w.cols;
    for (int i = 0; i < d; ++i) m.k.push_back(dot(w.row(d + i), x.data(), d) + b.v[d + i]);
    for (int i = 0; i < d; ++i) m.v.push_back(dot(w.row(2 * d + i), x.data(), d) + b.v[2 * d + i]);
    ++m.n;
}

std::vector<float> Model::attend(const std::string& p, const std::vector<float>& x, const Memory& m) const {
    const Tensor &w = at(p + "in_proj_weight"), &b = at(p + "in_proj_bias");
    const int d = w.cols, heads = number("heads"), wide = d / heads;
    std::vector<float> q((size_t)d), out((size_t)d, 0.f), score((size_t)m.n);
    for (int i = 0; i < d; ++i) q[i] = dot(w.row(i), x.data(), d) + b.v[i];
    for (int h = 0; h < heads; ++h) {
        const int o = h * wide;
        for (int j = 0; j < m.n; ++j) score[j] = dot(&q[o], &m.k[(size_t)j * d + o], wide) / std::sqrt((float)wide);
        soften(score);
        for (int j = 0; j < m.n; ++j) for (int i = 0; i < wide; ++i) out[o + i] += score[j] * m.v[(size_t)j * d + o + i];
    }
    return times(p + "out_proj.", out);
}

Model::Rows Model::encode(const Words& in) const {
    const Tensor &words = at("in_emb.weight"), &shapes = at("shape_emb.weight"), &places = at("in_pos.weight");
    Rows x;
    for (size_t i = 0; i < in.size(); ++i) {
        const auto id = inputs.find(lower(in[i]));
        const float* e = words.row(id == inputs.end() ? inputs.at("<unk>") : id->second);
        x.emplace_back(e, e + words.cols);
        add(x.back(), shapes.row(shape(in[i])));
        add(x.back(), places.row((int)i));
    }
    for (int l = 0; l < number("enc_layers"); ++l) {
        const std::string p = "enc.layers." + std::to_string(l) + ".";
        Memory m;
        Rows h;
        for (const auto& r : x) { h.push_back(norm(p + "norm1.", r)); remember(p + "self_attn.", h.back(), m); }
        for (size_t i = 0; i < x.size(); ++i) {
            add(x[i], attend(p + "self_attn.", h[i], m));
            add(x[i], feed(p, norm(p + "norm2.", x[i])));
        }
    }
    return x;
}

// Words copied from inside quotation marks in the request are copied to the closing mark: the model may not stop at
// "hello" when the request says "hello from the page". A line break or a change of words in between lifts the rule.
class Quote {
public:
    explicit Quote(const Words& in) : in(in) {}
    void feed(const std::string& w, int from) {
        if (w == "\"") { open = first = !open; at = -1; return; }
        if (!open) return;
        const bool starts = first && from > 0 && (in[from - 1] == "\"" || in[from - 1] == "'");
        if (starts) mark = in[from - 1];
        at = from >= 0 && (starts || (at >= 0 && from == at + 1)) ? from : -1;
        first = false;
    }
    bool unfinished() const {
        if (!open || at < 0 || at + 1 >= (int)in.size() || in[at + 1] == mark) return false;
        return std::find(in.begin() + at + 1, in.end(), mark) != in.end();
    }

private:
    const Words& in;
    std::string mark;
    bool open = false, first = false;
    int at = -1;                                           // the word last copied, while the rule holds
};

Words Model::program(const std::string& sentence, double* sure) const {
    Words in = tokens(sentence), out;
    if (sure) *sure = 1;
    if (!ready() || in.empty()) return out;
    if ((int)in.size() > number("max_in")) in.resize((size_t)number("max_in"));
    const Rows seen = encode(in);
    const int layers = number("dec_layers"), d = number("d"), V = (int)says.size();
    std::vector<Memory> past((size_t)layers), cross((size_t)layers);
    const auto layer = [](int l) { return "dec.layers." + std::to_string(l) + "."; };
    for (int l = 0; l < layers; ++l) for (const auto& r : seen) remember(layer(l) + "multihead_attn.", r, cross[l]);
    Constraint may(language);
    const Tensor &words = at("out_emb.weight"), &places = at("out_pos.weight");
    int before = outputs.at("<s>"), copied = -1, last = -1;
    Quote quote(in);
    for (int step = 0; step < number("max_out") - 1; ++step) {
        std::vector<float> x = copied >= 0 ? times("copy_in.", seen[copied]) : std::vector<float>(words.row(before), words.row(before) + d);
        add(x, places.row(step));
        for (int l = 0; l < layers; ++l) {
            const std::string p = layer(l);
            const auto h = norm(p + "norm1.", x);
            remember(p + "self_attn.", h, past[l]);
            add(x, attend(p + "self_attn.", h, past[l]));
            add(x, attend(p + "multihead_attn.", norm(p + "norm2.", x), cross[l]));
            add(x, feed(p, norm(p + "norm3.", x)));
        }
        const auto h = norm("norm.", x), points = times("ptr_q.", h);
        std::vector<float> score;
        for (int i = 0; i < V; ++i) score.push_back(dot(words.row(i), h.data(), d));
        for (const auto& r : seen) score.push_back(dot(r.data(), points.data(), d) / std::sqrt((float)d));
        const auto word = [&](int i) -> const std::string& { return i < V ? says[i] : in[i - V]; };
        int best = -1;
        for (int i = 0; i < (int)score.size(); ++i) {
            if (!may.ok(word(i)) || (word(i) == "\"" && quote.unfinished())) score[i] = -1e9f;
            else if (best < 0 || score[i] > score[best]) best = i;
        }
        if (best < 0) return {};
        const std::string w = word(best);
        if (sure) {
            // Saying a word and pointing at it are the same answer.
            soften(score);
            double p = 0;
            for (int i = 0; i < (int)score.size(); ++i) if (word(i) == w) p += score[i];
            *sure = std::min(*sure, p);
        }
        if (w == kEnd) return out;
        may.feed(w);
        out.push_back(w);
        const auto id = outputs.find(w);
        before = id == outputs.end() ? outputs.at("<unk>") : id->second;
        copied = own.count(w) ? -1 : best >= V ? best - V : place(in, w, last);
        if (copied >= 0) last = copied;
        quote.feed(w, copied);
    }
    return {};                                             // it never came to an end
}

const Model& builtIn() {
    static Model m;
    static const bool once = m.load(kNanoModel, kNanoModelSize);
    (void)once;
    return m;
}

}  // namespace nano
