// A page of text that drifts in layers: faces bob, waves flow, blocks slide.
#include "art_view.h"
#include "art_windows.h"

using namespace art;

namespace {

const std::vector<std::string> asciiArtLines = {
    "              ▝▝▗▗▝▝▗▗                   ≋≋≋≋≋            ",
    "                                                      ░░░░░░░         ",
    "    ▓▓▓▓▓                        ▒▒▒▒▒▒▒▒                            ",
    "              つ◑‿◐༽つ                        ⊖        ⊖       ",
    "                         ∿                                  ∿∿∿",
    "                              ≋≋≋≋≋≋≋≋≋≋≋                       ",
    "▗▗▝▝▗▗▝▝              ⊕                    ⊕                ⊕       ",
    "                                                                  ",
    "         ░░░                      ▓▓▓▓▓▓▓▓                    ",
    "                  (╯°□°)╯                        ↝↝↝            ",
    "                              ∿∿∿                     ░░░░     ",
    "    ∿∿∿∿                           ▒▒▒▒▒▒                      ",
    "            ⊖         ⊖                   ⊖            ▗▗▗▗    ",
    "                                                              ",
    "       ▓▓▓              つ._.)づ                 ▝▝▝▝          ",
    "                  ≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋                         ",
    "                                          ⊕         ⊕          ",
    "    ⊖                                                     ⊖    ",
    "              ▗▗▗▗▗▗            ▝▝▝▝▝▝                        ",
    "                      ░░░░░░░░░░░░░░░            ▓▓▓          ",
    "                                                              ",
    "         (づ｡◕‿‿◕｡)づ                    ∿∿∿∿∿∿∿              ",
    "                         ⊕                            ⊕        ",
    "    ≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋≋         ",
    "              ▒▒▒▒                    ░░░░░░                  ",
    "                    ⊖                         ⊖                ",
    "                              (⊙﹏⊙)                    ∿∿∿    ",
    "         ▓▓▓▓▓▓▓▓▓▓                    ▝▝▝▝▝▝▝▝▝▝           ",
    "                         ≋≋≋                      ≋≋≋≋        ",
    "    ⊕                         ⊕                         ⊕      ",
    "              ░░░░                    ▒▒▒▒▒▒▒▒              ",
    "                    つ▀▄▀༽つ                      ⊖            ",
    "                              ∿∿∿∿∿∿∿∿∿∿∿∿∿∿                ",
    "         ▗▗▗▗▗▗▗▗                              ▝▝▝▝▝▝"
};

class TAnimatedAsciiView : public TArtView {
public:
    explicit TAnimatedAsciiView(const TRect& r) : TArtView(r, "ascii", 120) { options &= ~ofSelectable; initializeArt(); }
    void draw() override;
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override { out = asciiArtLines; return true; }
private:
    struct AnimatedLine {
        std::string text;
        int originalY;     // Base Y position
        int currentY;      // Animated Y position
        int offsetX;       // Horizontal scroll offset
        int layer;         // Animation type
    };

    enum AnimationLayer {
        LAYER_KAOMOJI = 0,    // Lines with faces bob up/down
        LAYER_WAVES = 1,      // Lines with ≋ flow horizontally
        LAYER_CIRCLES = 2,    // Lines with ⊖⊕ drift slowly
        LAYER_SQUIGGLES = 3,  // Lines with ∿ wiggle
        LAYER_BLOCKS = 4,     // Lines with ▓▒░ slide horizontally
        LAYER_TRIANGLES = 5,  // Lines with ▝▗ bounce
        LAYER_ARROWS = 6,     // Lines with ↝ flow rapidly
        LAYER_STATIC = 7      // Static lines
    };

    void step() override;
    void restart() override {}   // the page keeps drifting from where it was
    void initializeArt();
    int getLineAnimationLayer(const std::string& line) const;
    void updateLinePosition(AnimatedLine& animLine);

    std::vector<AnimatedLine> animatedLines;
};

} // namespace

int TAnimatedAsciiView::getLineAnimationLayer(const std::string& line) const {
    // Classify entire lines based on their content
    // This preserves Unicode sequences properly

    // Check for kaomoji patterns (faces)
    if (line.find("つ") != std::string::npos ||
        line.find("(") != std::string::npos ||
        line.find(")") != std::string::npos ||
        line.find("◑") != std::string::npos ||
        line.find("◐") != std::string::npos ||
        line.find("°") != std::string::npos ||
        line.find("□") != std::string::npos) {
        return LAYER_KAOMOJI;
    }

    // Check for wave patterns
    if (line.find("≋") != std::string::npos) {
        return LAYER_WAVES;
    }

    // Check for circle patterns
    if (line.find("⊖") != std::string::npos || line.find("⊕") != std::string::npos) {
        return LAYER_CIRCLES;
    }

    // Check for squiggle patterns
    if (line.find("∿") != std::string::npos) {
        return LAYER_SQUIGGLES;
    }

    // Check for block patterns
    if (line.find("▓") != std::string::npos ||
        line.find("▒") != std::string::npos ||
        line.find("░") != std::string::npos) {
        return LAYER_BLOCKS;
    }

    // Check for triangle patterns
    if (line.find("▝") != std::string::npos || line.find("▗") != std::string::npos) {
        return LAYER_TRIANGLES;
    }

    // Check for arrow patterns
    if (line.find("↝") != std::string::npos) {
        return LAYER_ARROWS;
    }

    // Everything else is static
    return LAYER_STATIC;
}

void TAnimatedAsciiView::initializeArt() {
    animatedLines.clear();

    // Create animated lines from the ASCII art
    for (int y = 0; y < (int)asciiArtLines.size(); ++y) {
        const std::string& line = asciiArtLines[y];

        AnimatedLine animLine;
        animLine.text = line;
        animLine.originalY = y;
        animLine.currentY = y;
        animLine.offsetX = 0;
        animLine.layer = getLineAnimationLayer(line);

        animatedLines.push_back(animLine);
    }
}

void TAnimatedAsciiView::updateLinePosition(AnimatedLine& animLine) {
    // Update line position based on its animation layer
    switch (animLine.layer) {
        case LAYER_KAOMOJI:
            // Kaomoji lines bob up and down gently
            animLine.currentY = animLine.originalY + (int)(1.0f * std::sin((frame + animLine.originalY * 2) * 0.12f));
            break;

        case LAYER_WAVES:
            // Wave lines flow horizontally left to right
            animLine.offsetX = (frame / 3) % (size.x + 20) - 10;
            break;

        case LAYER_CIRCLES:
            // Circle lines drift slowly in gentle patterns
            animLine.offsetX = (int)(2.0f * std::sin((frame + animLine.originalY * 3) * 0.08f));
            animLine.currentY = animLine.originalY + (int)(0.5f * std::cos((frame + animLine.originalY * 2) * 0.1f));
            break;

        case LAYER_SQUIGGLES:
            // Squiggle lines wiggle in place
            animLine.offsetX = (int)(1.5f * std::sin((frame + animLine.originalY * 4) * 0.15f));
            animLine.currentY = animLine.originalY + (int)(0.3f * std::cos((frame + animLine.originalY * 3) * 0.18f));
            break;

        case LAYER_BLOCKS:
            // Block lines slide horizontally at different speeds
            animLine.offsetX = (frame / (3 + animLine.originalY % 2)) % (size.x + 15) - 8;
            break;

        case LAYER_TRIANGLES:
            // Triangle lines bounce up and down
            animLine.currentY = animLine.originalY + (int)(1.5f * std::abs(std::sin((frame + animLine.originalY * 5) * 0.1f)));
            break;

        case LAYER_ARROWS:
            // Arrow lines flow rapidly in their direction
            animLine.offsetX = (frame / 2) % (size.x + 25) - 12;
            break;

        case LAYER_STATIC:
        default:
            // Static lines don't move
            animLine.currentY = animLine.originalY;
            animLine.offsetX = 0;
            break;
    }
}

void TAnimatedAsciiView::step() {
    // Update all line positions
    for (auto& animLine : animatedLines) {
        updateLinePosition(animLine);
    }
    ++frame;
}

void TAnimatedAsciiView::draw() {
    const int W = size.x;
    const int H = size.y;
    if (W <= 0 || H <= 0) return;

    const TColorAttr attr = TColorAttr(0x07);
    std::vector<TDrawBuffer> rows((size_t)H);
    for (auto& row : rows) row.moveChar(0, ' ', attr, (ushort)W);
    // Cut and placed by cells, so a character of three bytes is whole or not there.
    for (const auto& line : animatedLines) {
        const int y = line.currentY, x = std::max(0, line.offsetX), cut = std::max(0, -line.offsetX);
        if (y >= 0 && y < H && x < W) rows[(size_t)y].moveStr((ushort)x, line.text, attr, (ushort)(W - x), (ushort)cut);
    }
    for (int y = 0; y < H; ++y) writeLine(0, y, W, 1, rows[(size_t)y]);
}

std::string TAnimatedAsciiView::describeState() const {
    return "layered ASCII animation of " + std::to_string(animatedLines.size()) + " lines at phase " + std::to_string(frame) + running();
}

TWindow* createAnimatedAsciiWindow(const TRect& bounds) { return artWindow<TAnimatedAsciiView>(bounds, "Animated ASCII Art"); }
