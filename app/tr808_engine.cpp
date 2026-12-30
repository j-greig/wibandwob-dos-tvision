#include "tr808_engine.h"
#include "core/words.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>
#include <utility>

namespace tr808 {

// ── Voices ────────────────────────────────────────────────────────────────

#define LVL {"level", "LVL", 0, 100, 80, 5}
#define TUN {"tune", "TUN", 0, 100, 50, 5}
#define DEC {"decay", "DEC", 0, 100, 50, 5}
#define ATK {"attack", "ATK", 0, 100, 50, 5}
#define TON {"tone", "TON", 0, 100, 50, 5}
#define SNP {"snappy", "SNP", 0, 100, 50, 5}

// The knobs on the panel come first; the ones after LVL are not on it (tr808_play.h, Knobs).
static const VoiceDef kDefs[kVoices] = {
    {"bd", "Bass Drum",     "BD", 5, {TON, DEC, LVL, TUN, ATK}},
    {"sd", "Snare Drum",    "SD", 5, {TON, SNP, LVL, TUN, DEC}},
    {"lt", "Low Tom",       "LT", 3, {TUN, LVL, DEC}},
    {"mt", "Mid Tom",       "MT", 3, {TUN, LVL, DEC}},
    {"ht", "Hi Tom",        "HT", 3, {TUN, LVL, DEC}},
    {"rs", "Rim Shot",      "RS", 1, {LVL}},
    {"cb", "Cowbell",       "CB", 1, {LVL}},
    {"cp", "Hand Clap",     "CP", 2, {LVL, SNP}},
    {"ma", "Maracas",       "MA", 1, {LVL}},
    {"cl", "Claves",        "CL", 1, {LVL}},
    {"cy", "Cymbal",        "CY", 4, {TON, DEC, LVL, TUN}},
    {"oh", "Open Hi-Hat",   "OH", 2, {DEC, LVL}},
    {"ch", "Closed Hi-Hat", "CH", 1, {LVL}},
    {"lc", "Low Conga",     "LC", 3, {TUN, LVL, DEC}},
    {"mc", "Mid Conga",     "MC", 3, {TUN, LVL, DEC}},
    {"hc", "Hi Conga",      "HC", 3, {TUN, LVL, DEC}},
};

#undef LVL
#undef TUN
#undef DEC
#undef ATK
#undef TON
#undef SNP

const VoiceDef& voiceDef(int v) { return kDefs[std::max(0, std::min(kVoices - 1, v))]; }

using core::lower;

int voiceIndex(const std::string& raw) {
    std::string id = lower(raw);
    if (id == "accent" || id == "ac") return kAccentSel;
    for (int v = 0; v < kVoices; ++v)
        if (id == kDefs[v].id) return v;
    return -1;
}

int paramIndex(int v, const std::string& raw) {
    if (v < 0 || v >= kVoices) return -1;
    std::string id = lower(raw);
    const VoiceDef& d = kDefs[v];
    for (int i = 0; i < d.nParams; ++i)
        if (id == d.params[i].id) return i;
    return -1;
}

Pattern::Pattern() {
    for (int v = 0; v < kVoices; ++v)
        for (int i = 0; i < kDefs[v].nParams; ++i)
            params[v][i] = kDefs[v].params[i].def;
}

const char* scaleId(Scale s) {
    switch (s) {
        case Scale::S16: return "16th";
        case Scale::S32: return "32nd";
        case Scale::T8: return "8th-triplet";
    }
    return "16th";
}

const char* scaleLabel(Scale s) {
    switch (s) {
        case Scale::S16: return "16th";
        case Scale::S32: return "32nd";
        case Scale::T8: return "8T";
    }
    return "16th";
}

bool parseScale(const std::string& raw, Scale& out) {
    std::string s = lower(raw);
    if (s == "16th" || s == "16") { out = Scale::S16; return true; }
    if (s == "32nd" || s == "32") { out = Scale::S32; return true; }
    if (s == "8th-triplet" || s == "8t" || s == "triplet") { out = Scale::T8; return true; }
    return false;
}

// ── Presets (same data and order as engine.ts) ───────────────────────────

struct PresetRow { const char* inst; std::vector<int> steps; };
struct Preset { const char* name; std::vector<PresetRow> rows; };

// Rhythms people know from records, as step numbers from 1. The steps are from Paul Wenzel's "Pocket Operations"
// (revision 3.1, 2024, shittyrecording.studio), except where `about` says otherwise. The book gives no tempo, accents or
// knobs: those are ours, the tempo near the record's. `b` is the second bar (variation B); without one B is A again.
struct Famous {
    PresetInfo info;
    std::vector<std::pair<const char*, const char*>> a, b;
    std::vector<std::pair<const char*, int>> knobs;      // "bd.decay"
};

static const std::vector<Famous>& famous() {
    static const char* const kAll = "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16";
    static const char* const kOdd = "1 3 5 7 9 11 13 15";
    static const std::vector<Famous> f = {
        {{"planet-rock", "electro", 127, "Planet Rock, Afrika Bambaataa & the Soulsonic Force, 1982"},
         {{"ch", "1 3 4 5 7 8 9 11 12 13 14 15 16"}, {"cb", "1 3 5 7 8 10 12 13 15"}, {"sd", "5 13"}, {"cp", "5 13"}, {"bd", "1 7"}, {"ac", "1 5 13"}},
         {{"ch", "1 3 4 5 7 8 9 11 12 13 14 15 16"}, {"cb", "1 3 5 7 8 10 12 13 15"}, {"sd", "5 13"}, {"cp", "5 13"}, {"bd", "1 7 11 14"}, {"ac", "1 5 13"}},
         {{"bd.decay", 70}, {"cb.level", 65}}},
        {{"siberian-nights", "electro", 130, "Siberian Nights, Twilight 22, 1983"},
         {{"ch", "1 3 4 5 7 8 9 11 12 13 15 16"}, {"sd", "5 13"}, {"bd", "1 7"}, {"ac", "1 5 13"}}, {}, {{"bd.decay", 65}}},
        {{"electro-funk", "electro", 126, "the electro bass drum on 1, 7, 11 and 14; the hats and clap are ours"},
         {{"ch", kAll}, {"oh", "15"}, {"sd", "5 13"}, {"cp", "5 13"}, {"bd", "1 7 11 14"}, {"ac", "5 13"}},
         {{"ch", kAll}, {"oh", "3 15"}, {"sd", "5 13"}, {"cp", "5 13"}, {"bd", "1 7 12 14"}, {"ac", "5 13"}},
         {{"bd.decay", 60}, {"ch.level", 65}}},
        {{"back-to-cali", "hip hop", 100, "Going Back to Cali, LL Cool J, 1988"},
         {{"ch", kOdd}, {"sd", "5 13"}, {"bd", "1 7"}, {"cp", "5 7 9 13 15"}, {"ac", "1 5 13"}},
         {{"ch", "1 3 5 7 9 11 15"}, {"oh", "13"}, {"sd", "5 13"}, {"bd", "1 7 11 14"}, {"cp", "1 5 7 9 13"}, {"ac", "1 5 13"}},
         {{"bd.decay", 85}}},
        {{"inna-club", "hip hop", 90, "In Da Club, 50 Cent, 2003"},
         {{"oh", kOdd}, {"sd", "5 13"}, {"bd", "3 8 11 16"}, {"cp", "5 13"}, {"ac", "5 13"}}, {}, {{"oh.decay", 25}, {"oh.level", 60}, {"bd.decay", 60}}},
        {{"ice", "hip hop", 116, "Ice Ice Baby, Vanilla Ice, 1990"},
         {{"sd", "5 13"}, {"bd", "1 7 11 15"}, {"ma", kOdd}, {"ac", "5 13"}}, {}, {}},
        {{"boom-bap", "hip hop", 90, "boom bap, New York, around 1990; written at half time"},
         {{"cb", "9"}, {"oh", "15"}, {"ch", kAll}, {"cp", "3 7 11 15"}, {"sd", "3 7 11 15"}, {"bd", "1 3 6 10 14"}, {"ac", kOdd}}, {}, {{"cb.level", 45}}},
        {{"rock-the-planet", "electro", 125, "Pocket Operations' own, between Planet Rock and house"},
         {{"bd", "1 4 7"}, {"sd", "5 13"}, {"ch", "1 3 4 5 7 8 9 11 12 13 14 15 16"}, {"ac", "1 5 13"}}, {}, {{"bd.decay", 65}}},
        {{"house", "house", 122, "house, Chicago, from 1984"},
         {{"bd", "1 5 9 13"}, {"sd", "5 13"}, {"ch", kAll}, {"oh", "3 6 11 14"}, {"ac", "1 5 9 13"}}, {}, {{"ch.level", 60}}},
        {{"deep-house", "house", 120, "deep house, Chicago, from 1985"},
         {{"bd", "1 5 9 13"}, {"cp", "5 13"}, {"ch", "2 8 10"}, {"oh", "3 7 11 15"}, {"ac", "5 13"}}, {}, {{"bd.tone", 30}}},
        {{"french-house", "house", 124, "French house, Paris, the 1990s"},
         {{"bd", "1 5 9 13"}, {"cp", "5 13"}, {"ma", "1 2 3 5 7 8 9 10 11 13 15 16"}, {"ch", kAll}, {"oh", "2 4 6 8 10 12 14 16"}, {"ac", "1 5 9 13"}},
         {}, {{"oh.decay", 20}, {"oh.level", 60}, {"ch.level", 60}}},
        {{"dirty-house", "house", 126, "house with a broken bass drum"},
         {{"bd", "1 3 5 9 11 13 16"}, {"sd", "5 13"}, {"cp", "3 5 9 11 13"}, {"ch", "11 16"}, {"oh", "3 11 15"}, {"ac", "1 13"}}, {}, {}},
        {{"footwork", "house", 160, "footwork, Chicago, from the 1990s"},
         {{"bd", "1 4 7 9 12 15"}, {"cp", "13"}, {"lt", "1 7 11 15"}, {"ch", kOdd}, {"ac", "1 13"}}, {}, {{"bd.decay", 60}, {"lt.tune", 30}}},
        {{"amen", "breaks", 136, "Amen, Brother, The Winstons, 1969 (drums: G. C. Coleman)"},
         {{"bd", "1 3 11 12"}, {"sd", "5 8 10 13 16"}, {"ch", kOdd}, {"ac", "1 5 13"}},
         {{"bd", "1 3 11"}, {"sd", "2 5 8 10 15"}, {"ch", "1 3 5 7 9 13 15"}, {"cy", "11"}, {"ac", "1 5 11"}}, {{"cy.level", 60}}},
        {{"funky-drummer", "breaks", 101, "Funky Drummer, James Brown, 1970 (drums: Clyde Stubblefield)"},
         {{"bd", "1 3 7 11 14"}, {"sd", "5 8 10 12 13 16"}, {"ch", "1 2 3 4 5 6 7 9 10 11 12 13 15 16"}, {"oh", "8 14"}, {"ac", "5 13"}}, {},
         {{"oh.decay", 20}, {"ch.level", 60}}},
        {{"impeach", "breaks", 96, "Impeach the President, The Honey Drippers, 1973"},
         {{"bd", "1 8 9 15"}, {"sd", "5 13"}, {"ch", "1 3 5 7 8 9 13 15"}, {"oh", "11"}, {"ac", "5 13"}}, {}, {}},
        {{"levee", "breaks", 71, "When the Levee Breaks, Led Zeppelin, 1971 (drums: John Bonham)"},
         {{"bd", "1 2 8 11 12"}, {"sd", "5 13"}, {"ch", kOdd}, {"ac", "1 5 13"}}, {}, {{"bd.decay", 60}, {"sd.snappy", 70}}},
        {{"big-beat", "breaks", 98, "The Big Beat, Billy Squier, 1980"},
         {{"bd", "1 4 7 9"}, {"sd", "5 13"}, {"ch", "5 13"}, {"ac", "1 5 13"}}, {}, {{"bd.decay", 60}, {"sd.snappy", 65}}},
    };
    return f;
}

static const std::vector<Preset>& presets() {
    static const std::vector<Preset> p = {
        {"classic-house", {{"bd", {0, 4, 8, 12}}, {"sd", {4, 12}}, {"ch", {0, 2, 4, 6, 8, 10, 12, 14}},
                           {"oh", {2, 6, 10, 14}}, {"cp", {4, 12}}, {"accent", {0, 4, 8, 12}}}},
        {"electro", {{"bd", {0, 3, 6, 10, 12}}, {"sd", {4, 12}}, {"ch", {0, 2, 4, 6, 8, 10, 12, 14}},
                     {"cp", {4, 12}}, {"cb", {0, 4, 8, 12}}, {"rs", {2, 10}}, {"accent", {0, 6, 12}}}},
        {"trap", {{"bd", {0, 7, 8, 11}}, {"sd", {4, 12}},
                  {"ch", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}},
                  {"oh", {6, 14}}, {"accent", {0, 4, 8, 12}}}},
        {"bossa", {{"bd", {0, 6, 10}}, {"rs", {2, 5, 8, 12}}, {"ch", {0, 2, 4, 6, 8, 10, 12, 14}},
                   {"ma", {1, 3, 5, 7, 9, 11, 13, 15}}, {"accent", {0, 6, 10}}}},
        {"breakbeat", {{"bd", {0, 6, 10}}, {"sd", {4, 12}}, {"ch", {0, 2, 4, 6, 8, 10, 12, 14}},
                       {"oh", {3, 11}}, {"lt", {14}}, {"mt", {13}}, {"accent", {0, 4, 10, 12}}}},
        {"reggaeton", {{"bd", {0, 3, 4, 7, 8, 11, 12, 15}}, {"sd", {4, 12}},
                       {"ch", {0, 2, 4, 6, 8, 10, 12, 14}}, {"rs", {2, 6, 10, 14}},
                       {"accent", {0, 4, 8, 12}}}},
        {"minimal", {{"bd", {0, 8}}, {"ch", {0, 2, 4, 6, 8, 10, 12, 14}}, {"rs", {4, 12}},
                     {"accent", {0, 8}}}},
        {"afrobeat", {{"bd", {0, 5, 10}}, {"sd", {4, 12}},
                      {"ch", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}},
                      {"cb", {2, 6, 10, 14}}, {"cl", {3, 7, 11, 15}}, {"ht", {1, 9}},
                      {"accent", {0, 4, 10}}}},
    };
    return p;
}

const std::vector<std::string>& presetNames() {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> n;
        for (const auto& p : presets()) n.push_back(p.name);
        for (const auto& f : famous()) n.push_back(f.info.name);
        return n;
    }();
    return names;
}

const PresetInfo* presetInfo(const std::string& raw) {
    for (const auto& f : famous()) if (lower(raw) == f.info.name) return &f.info;
    return nullptr;
}

// ── MIDI numbers ──────────────────────────────────────────────────────────

namespace {
struct Cc { int cc, voice; const char* param; };
// Roland's TR-08 chart (8 August 2017). A conga is on its tom's numbers, the claves on the rim shot's, the maracas on the
// hand clap's, as on the panel. Knobs the TR-08 lacks: attack is on its bass drum compression (22), snare tuning on its
// snare compression (27), the clap's snap on its decay (59), and the cymbal's tuning on 89, which it leaves free.
const Cc kCcs[] = {
    {20, BD, "tune"}, {21, BD, "tone"}, {22, BD, "attack"}, {23, BD, "decay"}, {24, BD, "level"},
    {25, SD, "tone"}, {26, SD, "snappy"}, {27, SD, "tune"}, {28, SD, "decay"}, {29, SD, "level"},
    {46, LT, "tune"}, {47, LT, "decay"}, {48, LT, "level"}, {49, MT, "tune"}, {50, MT, "decay"}, {51, MT, "level"},
    {52, HT, "tune"}, {53, HT, "decay"}, {54, HT, "level"}, {57, RS, "level"}, {59, CP, "snappy"}, {60, CP, "level"},
    {63, CH, "level"}, {81, OH, "decay"}, {82, OH, "level"}, {83, CY, "tone"}, {84, CY, "decay"}, {85, CY, "level"},
    {89, CY, "tune"}, {88, CB, "level"},
};
int panelMate(int v) { return v >= LC ? LT + v - LC : v == CL ? RS : v == MA ? CP : v; }
}  // namespace

int ccOf(int v, const std::string& id) {
    if (v == kAccentSel) return kCcAccent;
    for (const auto& c : kCcs) if (c.voice == panelMate(v) && id == c.param && paramIndex(v, id) >= 0) return c.cc;
    return -1;
}

bool ccMeans(int cc, int& voice, std::string& id) {
    for (const auto& c : kCcs) if (c.cc == cc) { voice = c.voice; id = c.param; return true; }
    return false;
}

int noteVoice(int note) {
    switch (note) {
        case 35: case 36: return BD; case 38: case 40: return SD; case 41: case 43: return LT; case 45: case 47: return MT;
        case 48: case 50: return HT; case 37: return RS; case 51: case 56: return CB; case 39: return CP; case 70: return MA;
        case 75: return CL; case 49: return CY; case 46: return OH; case 42: case 44: return CH; case 64: return LC;
        case 63: return MC; case 62: return HC; default: return -1;
    }
}

// ── Engine ────────────────────────────────────────────────────────────────

Engine::Engine() {
    struct Row { int fill, voice; std::vector<int> steps; };
    static const std::vector<Row> rows = {
        {0, BD, {0, 6}}, {0, SD, {4, 7, 10, 12, 13, 14, 15}}, {0, CH, {0, 2, 4, 6}},
        {1, BD, {0, 8}}, {1, HT, {0, 1, 2, 3}}, {1, MT, {4, 5, 6, 7}}, {1, LT, {8, 10, 12, 14}}, {1, CP, {12, 14}},
        {2, HC, {0, 3, 8}}, {2, MC, {2, 5, 10, 11}}, {2, LC, {6, 12, 13}}, {2, BD, {0, 8}}, {2, CL, {0, 3, 6, 10, 12}},
        {3, BD, {0, 3, 6, 9, 12, 14}}, {3, CB, {0, 3, 6, 9, 12, 14}}, {3, CP, {4, 12, 15}}, {3, CY, {0}},
    };
    for (const auto& r : rows) for (int s : r.steps) fills_[(size_t)r.fill].steps[(size_t)r.voice][(size_t)s] = true;
    for (auto& f : fills_) f.accent[0] = f.accent[12] = true;
}

void Engine::factoryRhythms() {
    static const char* const on[11] = {"planet-rock", "siberian-nights", "electro-funk", "back-to-cali", "inna-club", "boom-bap",
                                       "house", "deep-house", "footwork", "amen", "funky-drummer"};
    const char bank = bank_, var = variation_;
    const int number = number_;
    const bool chain = chain_;
    for (int i = 0; i < 11; ++i) { setSlot(i + 2 > 8 ? 'B' : 'A', (i + 1) % 8 + 1, 'A'); loadPreset(on[i]); }
    setSlot(bank, number, var);
    chain_ = chain;
}

void Engine::cue(char bank, int number) {
    if (number < 1 || number > 8 || (bank != 'A' && bank != 'B')) return;
    if (!playing_) { setSlot(bank, number, 0); cueNumber_ = 0; return; }
    cueBank_ = bank;
    cueNumber_ = number;
}

void Engine::setAutoFill(int bars) { autoFill_ = std::max(0, std::min(16, bars)); }
void Engine::tapFill() { fillNext_ = playing_; }

void Engine::barEnds() {
    if (filling_) filling_ = false;
    if (cueNumber_) { setSlot(cueBank_, cueNumber_, 0); cueNumber_ = 0; }
    if (chain_) variation_ = variation_ == 'A' ? 'B' : 'A';
    ++bars_;
    if (fillNext_ || (autoFill_ > 0 && bars_ % autoFill_ == autoFill_ - 1 && autoFill_ > 1)) filling_ = true;
    fillNext_ = false;
}

int Engine::nearestStep(double nowMs) const {
    if (!playing_) return -1;
    const double gap = gapAfter(step_);
    return nextAt_ - nowMs < gap / 2 ? (step_ + 1) % std::max(1, pattern().lastStep) : step_;
}

int Engine::slotIndex() const {
    return ((bank_ == 'B') ? 16 : 0) + (number_ - 1) * 2 + ((variation_ == 'B') ? 1 : 0);
}

Pattern& Engine::pattern() { return patterns_[slotIndex()]; }
const Pattern& Engine::pattern() const { return patterns_[slotIndex()]; }

void Engine::setSlot(char bank, int number, char variation) {
    bank = (char)std::toupper((unsigned char)bank);
    variation = (char)std::toupper((unsigned char)variation);
    if (bank == 'A' || bank == 'B') bank_ = bank;
    if (number >= 1 && number <= 8) number_ = number;
    if (variation == 'A' || variation == 'B') variation_ = variation;
}

std::string Engine::slotLabel() const {
    std::string s;
    s += bank_;
    s += (char)('0' + number_);
    s += '-';
    s += variation_;
    return s;
}

bool Engine::toggleStep(int step, int sel) {
    if (sel < 0) sel = selected_;
    if (step < 0 || step >= kSteps || sel > kAccentSel) return false;
    Pattern& p = pattern();
    bool& cell = (sel == kAccentSel) ? p.accent[step] : p.steps[sel][step];
    cell = !cell;
    return true;
}

bool Engine::setStep(int step, bool on, int sel) {
    if (sel < 0) sel = selected_;
    if (step < 0 || step >= kSteps || sel > kAccentSel) return false;
    Pattern& p = pattern();
    ((sel == kAccentSel) ? p.accent[step] : p.steps[sel][step]) = on;
    return true;
}

bool Engine::getStep(int step, int sel) const {
    if (sel < 0) sel = selected_;
    if (step < 0 || step >= kSteps || sel > kAccentSel) return false;
    const Pattern& p = pattern();
    return (sel == kAccentSel) ? p.accent[step] : p.steps[sel][step];
}

int Engine::countSteps(int sel) const {
    int n = 0;
    for (int i = 0; i < kSteps; ++i) n += getStep(i, sel) ? 1 : 0;
    return n;
}

int Engine::getParam(int v, const std::string& id) const {
    int i = paramIndex(v, id);
    return i < 0 ? 0 : pattern().params[v][i];
}

bool Engine::setParam(int v, const std::string& id, int value) {
    int i = paramIndex(v, id);
    if (i < 0) return false;
    const ParamDef& d = kDefs[v].params[i];
    pattern().params[v][i] = std::max(d.min, std::min(d.max, value));
    return true;
}

void Engine::toggleMute(int v) { if (v >= 0 && v < kVoices) muted_[v] = !muted_[v]; }
void Engine::toggleSolo(int v) { if (v >= 0 && v < kVoices) soloed_[v] = !soloed_[v]; }

bool Engine::hasSolo() const {
    return std::any_of(soloed_.begin(), soloed_.end(), [](bool b) { return b; });
}

bool Engine::shouldPlay(int v) const {
    if (hasSolo()) return soloed_[v];
    return !muted_[v];
}

void Engine::setTempo(int bpm, double nowMs) {
    tempo_ = std::max(35, std::min(300, bpm));
    if (playing_) nextAt_ = nowMs + gapAfter(step_);
}

void Engine::setAccentLevel(int v) { accentLevel_ = std::max(0, std::min(100, v)); }
void Engine::setMaster(int v) { master_ = std::max(0, std::min(100, v)); }
void Engine::setSwing(int v) { swing_ = std::max(0, std::min(100, v)); }

double Engine::baseStepMs() const {
    const double beat = 60000.0 / tempo_;
    switch (scale_) {
        case Scale::S16: return beat / 4;
        case Scale::S32: return beat / 8;
        case Scale::T8: return beat / 3;
    }
    return beat / 4;
}

double Engine::gapAfter(int step) const {
    const double base = baseStepMs();
    if (swing_ == 50) return base;
    const int last = std::max(1, pattern().lastStep);
    const int next = ((step < 0 ? -1 : step) + 1) % last;
    const double r = swing_ / 100.0 - 0.5;
    return (next % 2 == 1) ? base * (1 + r) : base * (1 - r);
}

StepEvent Engine::advance() {
    const int len = std::max(1, filling_ ? kSteps : pattern().lastStep);
    if (step_ >= 0 && step_ + 1 >= len) { barEnds(); step_ = -1; }
    ++step_;
    const Pattern& p = filling_ ? fills_[(size_t)fillNumber_ - 1] : pattern();
    StepEvent ev;
    ev.fill = filling_;
    ev.step = step_;
    for (int v = 0; v < kVoices; ++v)
        if (p.steps[v][step_] && shouldPlay(v)) ev.voices.push_back(v);
    ev.accent = p.accent[step_];
    ev.gapMs = gapAfter(step_);
    return ev;
}

StepEvent Engine::start(double nowMs) {
    if (playing_) stop();
    playing_ = true;
    step_ = -1;
    bars_ = 0;
    fillNext_ = filling_ = false;
    StepEvent ev = advance();
    ev.atMs = nowMs;
    nextAt_ = nowMs + ev.gapMs;
    return ev;
}

void Engine::stop() {
    playing_ = false;
    step_ = -1;
    nextAt_ = 0;
    filling_ = fillNext_ = false;
    if (cueNumber_) { setSlot(cueBank_, cueNumber_, 0); cueNumber_ = 0; }
}

std::vector<StepEvent> Engine::poll(double nowMs) {
    std::vector<StepEvent> out;
    if (!playing_) return out;
    if (nowMs - nextAt_ > std::max(40.0, baseStepMs())) {
        // Stalled (window hidden, debugger, sleep): skip ahead, play one step.
        StepEvent ev = advance();
        ev.atMs = nowMs;
        nextAt_ = nowMs + ev.gapMs;
        out.push_back(ev);
        return out;
    }
    // 0.5 ms tolerance: timers fire on the ms grid.
    while (nowMs + 0.5 >= nextAt_) {
        StepEvent ev = advance();
        ev.atMs = nextAt_;
        nextAt_ += ev.gapMs;
        out.push_back(ev);
    }
    return out;
}

double Engine::msUntilNext(double nowMs) const {
    if (!playing_) return -1;
    return std::max(0.0, nextAt_ - nowMs);
}

void Engine::clearInstrument(int sel) {
    if (sel < 0) sel = selected_;
    Pattern& p = pattern();
    if (sel == kAccentSel) p.accent.fill(false);
    else if (sel < kVoices) p.steps[sel].fill(false);
}

void Engine::clearPattern() {
    Pattern& p = pattern();
    for (auto& row : p.steps) row.fill(false);
    p.accent.fill(false);
    p.name.clear();
}

void Engine::setLastStep(int n) { pattern().lastStep = std::max(1, std::min(kSteps, n)); }

bool Engine::loadPreset(const std::string& raw) {
    const std::string name = lower(raw);
    for (const auto& pr : presets()) {
        if (name != pr.name) continue;
        Pattern& p = pattern();
        if (presetInfo(p.name)) p = Pattern();     // that rhythm brought its own knobs
        clearPattern();
        for (const auto& row : pr.rows) {
            int sel = voiceIndex(row.inst);
            for (int s : row.steps) {
                if (sel == kAccentSel) p.accent[s] = true;
                else if (sel >= 0) p.steps[sel][s] = true;
            }
        }
        p.name = pr.name;
        return true;
    }
    for (const auto& f : famous()) {
        if (name != f.info.name) continue;
        const char was = variation_;
        for (char v : {'A', 'B'}) {
            variation_ = v;
            Pattern& p = pattern() = Pattern();
            p.name = f.info.name;
            for (const auto& row : v == 'B' && !f.b.empty() ? f.b : f.a) {
                std::istringstream steps(row.second);
                for (int s; steps >> s;) setStep(s - 1, true, voiceIndex(row.first));
            }
            for (const auto& k : f.knobs) setParam(voiceIndex(std::string(k.first, 2)), k.first + 3, k.second);
        }
        variation_ = was;
        chain_ = !f.b.empty();                     // two different bars are played in turn
        return true;
    }
    return false;
}

void Engine::copyPattern() {
    clip_ = pattern();
    hasClip_ = true;
}

bool Engine::pastePattern() {
    if (!hasClip_) return false;
    Pattern& p = pattern();
    p.steps = clip_.steps;
    p.accent = clip_.accent;
    p.lastStep = clip_.lastStep;
    return true;
}

void Engine::randomize(double density) {
    std::uniform_real_distribution<double> U(0.0, 1.0);
    clearPattern();
    Pattern& p = pattern();
    p.steps[BD][0] = true;
    if (U(rng_) > 0.3) p.steps[BD][8] = true;
    p.steps[SD][4] = true;
    p.steps[SD][12] = true;
    const bool eighths = U(rng_) > 0.5;
    for (int i = 0; i < kSteps; ++i)
        if (!eighths || i % 2 == 0) p.steps[CH][i] = true;
    for (int v = 0; v < kVoices; ++v) {
        if (v == BD || v == SD || v >= CH) continue;
        for (int i = 0; i < kSteps; ++i)
            if (U(rng_) < density * 0.5) p.steps[v][i] = true;
    }
    for (int i = 0; i < kSteps; ++i)
        if (i != 0 && i != 8 && U(rng_) < density) p.steps[BD][i] = true;
    for (int i = 0; i < kSteps; ++i)
        if (U(rng_) < density * 0.4) p.accent[i] = true;
}

}  // namespace tr808
