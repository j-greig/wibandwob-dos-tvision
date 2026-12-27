#include "cards.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "stuff.h"

namespace land {

extern const char* const kCardsText;

Cards::Cards() { add(kCardsText); }
const Card* Cards::find(const std::string& name) const { auto i = all.find(name); return i == all.end() ? nullptr : &i->second; }
std::vector<std::string> Cards::names() const { std::vector<std::string> out; for (auto& c : all) out.push_back(c.first); return out; }

namespace {
void finish(Card& card) {
    for (auto& d : card.sizes) {
        for (int p = 1; p < 4; ++p) {           // step, other and sit give only the last rows
            auto& q = d.poses[p];
            if (q.empty()) { q = d.poses[0]; continue; }
            const size_t lack = d.poses[0].size() > q.size() ? d.poses[0].size() - q.size() : 0;
            q.insert(q.begin(), d.poses[0].begin(), d.poses[0].begin() + lack);
        }
        d.rows = (int) d.poses[0].size();
        for (auto& q : d.poses) for (auto& r : q) d.cols = std::max(d.cols, (int) r.size());
        for (auto& q : d.poses) for (auto& r : q) r.resize(d.cols, ' ');
        const auto& g = d.poses[0];
        d.head = card.solid ? d.rows : 0;
        for (auto& r : g) d.mouths += std::count(r.begin(), r.end(), (uint32_t) '%');
        for (int y = 0; y < d.rows && !card.solid; ++y) for (uint32_t c : g[y]) if (c == 0x252C || c == 0x2534) { d.head = y + 1; break; }     // ┬ ┴
        if (!card.solid && d.rows == 2) d.head = 1;
        d.inside.assign((size_t) d.rows * d.cols, 0);
        for (int y = 0; y < d.head; ++y) {      // a cell is inside when there is ink on both sides of it, and above or below
            int a = 0, b = d.cols - 1;
            while (a < d.cols && g[y][a] == ' ') ++a;
            while (b >= 0 && g[y][b] == ' ') --b;
            for (int x = a; x <= b; ++x) {
                bool above = card.full || g[y][x] != ' ';
                for (int k = 0; k < y; ++k) above |= g[k][x] != ' ';
                d.inside[(size_t) y * d.cols + x] = above;
            }
            d.face = std::max(d.face, b - a + 1);
        }
    }
}
}  // namespace

std::string Cards::add(const std::string& text) {
    std::istringstream in(text);
    std::string line;
    Card card;
    int left = 0, pose = 0;
    auto end = [&] { if (!card.name.empty()) { finish(card); all[card.name] = card; } card = Card(); };
    while (std::getline(in, line)) {
        if (left > 0) { card.sizes.back().poses[0].push_back(glyphs(line)); if (!--left) pose = 0; continue; }
        const std::string word = line.substr(0, line.find(' '));
        if (word == "card") {
            end();
            std::istringstream head(line.substr(5));
            std::string colour, extra;
            head >> card.name >> colour >> card.tall;
            if (colour.size() != 7) return "a card starts with: card NAME #colour TALL";
            card.colour = hex((uint32_t) std::strtoul(colour.c_str() + 1, nullptr, 16));
            while (head >> extra) {
                card.solid |= extra == "solid";
                card.full |= extra == "full";
                card.flag |= extra == "flag";
                card.glow |= extra == "glow";
                if (!extra.compare(0, 6, "foot=#") && extra.size() > 13) { card.foot = hex((uint32_t) std::strtoul(extra.substr(6, 6).c_str(), nullptr, 16)); card.footPart = std::strtof(extra.c_str() + 13, nullptr); }
                if (!extra.compare(0, 5, "ega=#")) card.ega = hex((uint32_t) std::strtoul(extra.c_str() + 5, nullptr, 16));
            }
        } else if (word == "size") {
            left = std::atoi(line.substr(4).c_str());
            if (card.name.empty() || left < 1) return "size N comes after a card line, and N rows come after it";
            card.sizes.emplace_back();
        } else if (line == "step") pose = kStep;
        else if (line == "other") pose = kOther;
        else if (line == "sit") pose = kSit;
        else if (line.empty() || line[0] == '#') pose = 0;
        else if (pose && !card.sizes.empty()) card.sizes.back().poses[pose].push_back(glyphs(line));
        else return "this row of a card has no size line before it: " + line;
    }
    end();
    return "";
}

std::string Cards::draw(const Card& looks, const std::vector<std::string>& rows) {
    if (all.count(looks.name) && !brought.count(looks.name)) return "there is a card called " + looks.name + " already: give yours another name";
    Card card = looks;
    if (brought.count(looks.name)) card.sizes = all[looks.name].sizes;
    Drawing d;
    for (auto& r : rows) d.poses[0].push_back(glyphs(r));
    for (auto& q : card.sizes) if (q.poses[0].size() == rows.size()) return looks.name + " has a size of " + std::to_string(rows.size()) + " rows already";
    card.sizes.push_back(d);
    std::sort(card.sizes.begin(), card.sizes.end(), [](auto& a, auto& b) { return a.poses[0].size() < b.poses[0].size(); });
    finish(card);
    all[card.name] = card;
    brought.insert(card.name);
    return "";
}

Pick fitting(const Card& c, float rows) {
    const int n = (int) c.sizes.size();
    for (int i = 0; i + 1 < n; ++i) {
        const float a = c.sizes[i].rows + (i == 0 && c.sizes[1].rows == c.sizes[0].rows ? -.5f : 0), b = (float) c.sizes[i + 1].rows, half = std::sqrt(std::max(a, .3f) * b);
        if (rows < half * 1.005f) return {i, i + 1, clamp((rows / half - .995f) / .01f)};
    }
    return {n - 1, n - 1, 0};
}

}  // namespace land
