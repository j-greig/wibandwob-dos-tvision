// Monster portal: heads tiled like bricks that come apart as the glitch grows.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

// Emoji palette extracted from primer.
static const char* kMoji[] = {
    u8"🕳️", u8"👁️", u8"💀", u8"👂", u8"👃", u8"👅", u8"💧",
    u8"🦴", u8"🕸️", u8"🦇", u8"🔥", u8"⚡", u8"👻"
};
static const int kMojiCount = (int)(sizeof(kMoji)/sizeof(kMoji[0]));

// Structural glyphs used as noise during decomposition.
static const char* kNoise[] = { u8"∿", u8"◊", u8"╱", u8"╲", u8"═", u8"│", u8"▼", u8"╲", u8"╱" };
static const int kNoiseCount = (int)(sizeof(kNoise)/sizeof(kNoise[0]));

int wrapi(int x, int n) { int m = n? x % n : 0; return m < 0 ? m + n : m; }

// Simple LCG for deterministic pseudorandom per-frame jitters.
uint32_t lcg(uint32_t &s){ s = s*1664525u + 1013904223u; return s; }

class TGenerativeMonsterPortalView : public TArtView {
public:
    explicit TGenerativeMonsterPortalView(const TRect& r) : TArtView(r, "monster_portal", 90) {}
    void draw() override;
    std::string describeState() const override;
private:
    bool key(char ch) override;
    void step() override;
    void restart() override { frame = 0; glitch = 0.f; }
    float glitch {0.f};    // 0..1 growing
    float glitchSpeed {0.0025f};
    int scroll {0};        // horizontal drift

    // Episode system (BREATHE -> HAUNT -> FLAME -> COLLAPSE)
    enum Episode { EP_BREATHE=0, EP_HAUNT=1, EP_FLAME=2, EP_COLLAPSE=3 };
    Episode episode {EP_BREATHE};
    int epFrame {0};
    int epDuration {1200}; // ~108s at 90ms (~1.8m per episode)

    // Layout controls
    int tileW {32};
    int tileH {12};
    float density {0.55f};    // overall emoji density cap (0..1)
    float crownRigidity {0.8f}; // 0..1 higher = straighter rails
    float whitespaceBias {0.35f}; // higher -> more spaces/punctuation

    // Smooth temporal evolution
    float time {0.f};
    float timeSpeed {0.0015f}; // lower = slower evolution (very slow by default)
};

} // namespace

void TGenerativeMonsterPortalView::step(){
    ++frame;
    time += timeSpeed;
    // Slightly slower glitch progression; modulated by a breathe wave for smoothness
    float breathe = 0.5f + 0.5f*std::sin(time*0.8f);
    glitch = std::fmin(1.f, glitch + glitchSpeed * (0.4f + 0.6f*breathe));
    // Convert time into a very slow scroll phase (integer used for lattice wrap)
    scroll = (int)std::floor(time * 4.0f) % 4096;
    // Episode cycling
    ++epFrame;
    if (epFrame >= epDuration){ epFrame = 0; episode = (Episode)(((int)episode + 1) & 3); }
}

void TGenerativeMonsterPortalView::draw(){
    int W = size.x, H = size.y; if (W<=0||H<=0) return;
    // Black background with neutral FG (emoji are colored by terminal generally).
    TColorAttr attr(TColorRGB(220,220,220), TColorRGB(0,0,0));

    // Build each row as a string, with brick offset on odd tile rows. Overlay rules:
    //   1) Head motif (top ╱╲╱╲... ; blank ; 👁️  ═══  👁️) placed sparsely via hashed coarse grid.
    //   2) Arms/legs diagonals: oriented bands of ╱ and ╲ based on (x±y) stripes.
    //   3) Base emoji tile with gradual decomposition.
    for (int y=0; y<H; ++y){
        std::string line;
        int next = 0;                               // the first column that nothing is in yet
        line.reserve((size_t)W*4);

        // Tile coordinates and brick offset.
        int tileRow = y / tileH;
        int rowShift = (tileRow % 2) ? (tileW/2) : 0; // 50% tile offset

        // Deterministic per-row seed so pattern is stable but evolves with frame.
        uint32_t seed = 0xA5C3u ^ (uint32_t)(y*131 + frame*17 + (scroll*3));
        // Row caps for loud accents
        int capFire=2, capBolt=2, capBat=2; int usedFire=0, usedBolt=0, usedBat=0;
        for (int x=0; x<W; ++x){
            const char* out = nullptr;

            // Tile-local coords for motif placement
            int tileY = y % tileH;
            int tileX = (x + rowShift) % tileW;

            // 1) HEAD MOTIF overlay (strict centering within tile)
            // head rows: 0 = crown, 1 = blank, 2 = eyes
            // Center eyes positions within tileW
            int headW = std::min(16, tileW - 2);
            int cx = tileW/2;
            int eyeL = std::max(0, cx - headW/2 + 2);
            int eyeR = std::min(tileW-1, cx + headW/2 - 3);
            int barL = cx - 2, barR = cx + 2;
            // Sparse placement: use hashed tile block to enable/disable head for this tile
            uint32_t hseed = (uint32_t)((x/ tileW)*7349u) ^ (uint32_t)((y/ tileH)*9157u) ^ 0xC001D00Du;
            float hprob = ((lcg(hseed)>>8)&0xFFFF)/65535.f;
            bool headOn = hprob < 0.65f; // most tiles show head
            if (headOn){
                if (tileY == 0){
                    // Crown with minor wiggle depending on breathe and crownRigidity
                    float breathe = 0.5f + 0.5f*std::sin(frame*0.08f);
                    bool wiggle = ((lcg(hseed)>>24)&255) < (int)((1.f-crownRigidity)*255*breathe);
                    int phase = wiggle ? (frame/6) : 0;
                    out = ((tileX + phase) % 2 == 0) ? u8"╱" : u8"╲";
                } else if (tileY == 1) {
                    out = " ";
                } else if (tileY == 2){
                    if (tileX == eyeL) out = u8"👁️";
                    else if (tileX >= barL && tileX <= barR) out = u8"═";
                    else if (tileX == eyeR) out = u8"👁️";
                    else out = " ";
                }
            }

            // 2) ARMS/LEGS diagonals if not occupied by head (smooth sine stripes)
            if (!out) {
                float phase = time * 0.6f;
                float kx = 0.22f, ky = 0.22f; // spatial frequency
                float s1f = std::fabs(std::sin(( (x+rowShift)*kx + y*ky) + phase));
                float s2f = std::fabs(std::sin(( (x+rowShift)*kx - y*ky) - phase*0.8f));
                float hold = 1.f - std::min(1.f, glitch*0.7f);
                float thr = 0.06f + 0.06f*(1.0f-hold); // more glitch => wider bands fade
                bool band1 = s1f < thr;
                bool band2 = s2f < thr;
                if (band1 && band2){ out = (((lcg(seed)>>20)&1) ? u8"🕸️" : u8"🦴"); }
                else if (band1) out = u8"╱";
                else if (band2) out = u8"╲";
            }

            // Field-driven base selection using fbm for mixture of whitespace, punctuation, geom, emoji.
            float t = frame * 0.03f;
            float u = (x + rowShift) / float(std::max(1,tileW)) - 0.5f;
            float v = y / float(std::max(1,tileH)) - 0.5f;
            float fval = fbm(u*3.f + t*0.3f, v*3.f - t*0.27f, 4, 1.7f);
            // Normalize to 0..1
            float val = std::max(0.f, std::min(1.f, fval));
            const char* glyph = " ";
            // Thresholds: whitespace -> punctuation -> geometric -> emoji
            float ws = whitespaceBias;                    // spaces / very light
            float punct = ws + 0.20f;                    // '.', ',', '`', '·'
            float geom  = punct + 0.28f;                 // '∿', '◊', '│', '─', '═', '╱','╲'
            // Clamp
            geom = std::min(0.95f, geom);

            if (val < ws) {
                // Mostly spaces, sometimes '.'
                glyph = (((lcg(seed)>>24)&255) < 40) ? "." : " ";
            } else if (val < punct) {
                static const char* kP[] = {".", ",", "`", "·"};
                glyph = kP[(lcg(seed)>>20) % 4];
            } else if (val < geom) {
                static const char* kG[] = {u8"∿", u8"◊", u8"│", u8"─", u8"═", u8"╱", u8"╲"};
                glyph = kG[(lcg(seed)>>18) % 7];
            } else {
                // Emoji cluster, but limited by global density
                int base = wrapi((x + scroll/8) + (y*7), kMojiCount);
                glyph = kMoji[base];
            }

            // Decomposition driven by smooth noise instead of per-cell RNG
            float dec = fbm(u*5.2f + time*0.35f, v*5.2f - time*0.33f, 3, 1.7f);
            if (dec < glitch * 0.45f) {
                // Smooth-field swap between noise/emoji
                if (dec < glitch * 0.25f) {
                    glyph = kNoise[ ((int)std::floor((dec*10000 + x + y) ) ) % kNoiseCount ];
                } else {
                    glyph = kMoji[ ((int)std::floor((dec*10000 + x*7 + y*13)) ) % kMojiCount ];
                }
            }
            // Rare dropouts (holes) as glitch increases (also noise-based)
            float hole = fbm(u*7.1f - time*0.2f, v*7.1f + time*0.21f, 2, 1.7f);
            if (hole < glitch * 0.03f) glyph = " ";

            // Episode-based accents with row caps (smoothed with noise fields)
            if (!out){
                float epi = fbm(u*4.3f + time*0.12f, v*4.3f - time*0.10f, 2, 1.7f);
                switch (episode){
                    case EP_HAUNT:
                        if (epi < 0.04f && usedBat < capBat) { out = u8"👻"; ++usedBat; }
                        break;
                    case EP_FLAME:
                        if (epi < 0.06f && usedFire < capFire) { out = u8"🔥"; ++usedFire; }
                        break;
                    default: break;
                }
            }

            // Compose priority: head > arms/legs > base emoji
            // Global density cap: occasionally drop base glyph to keep negative space
            if (!out){
                float dmask = ((lcg(seed)>>8)&0xFFFF)/65535.f;
                if (dmask > density) glyph = " ";
            }
            if (x < next) continue;                 // under the second half of a wide character
            const char* g = out ? out : glyph;
            next = x + std::max(1, strwidth(g));
            line += next > W ? " " : g;             // half of one does not fit in the last column
        }
        // Clip/pad to width; write with black BG
        TDrawBuffer b; b.moveCStr(0, line.c_str(), TAttrPair{attr,attr}, W);
        writeLine(0, y, W, 1, b);
    }
}

bool TGenerativeMonsterPortalView::key(char ch) {
    switch (ch) {
        case 'g': glitchSpeed = std::min(0.02f, glitchSpeed * 1.25f); break;
        case 'G': glitchSpeed = std::max(0.0002f, glitchSpeed * 0.8f); break;
        case 'r': glitch = 0.f; break;
        case 'w': whitespaceBias = std::min(0.8f, whitespaceBias + 0.05f); break;
        case 'W': whitespaceBias = std::max(0.05f, whitespaceBias - 0.05f); break;
        case 'd': density = std::min(1.f, density + 0.05f); break;
        case 'D': density = std::max(0.f, density - 0.05f); break;
        case 'c': crownRigidity = std::min(1.f, crownRigidity + 0.05f); break;
        case 'C': crownRigidity = std::max(0.f, crownRigidity - 0.05f); break;
        case 'e': epDuration = std::max(120, epDuration - 60); break;
        case 'E': epDuration = std::min(2400, epDuration + 60); break;
        default: return false;
    }
    return true;
}

std::string TGenerativeMonsterPortalView::describeState() const {
    static const char* eps[] = {"breathe", "haunt", "flame", "collapse"};
    return std::string("monster portal in its ") + eps[episode] + " episode (" + std::to_string(epFrame) + " of " +
           std::to_string(epDuration) + " frames), glitch " + std::to_string((int)(glitch * 100)) + "%, frame " +
           std::to_string(frame) + running();
}

TWindow* createGenerativeMonsterPortalWindow(const TRect& bounds) { return artWindow<TGenerativeMonsterPortalView>(bounds); }
