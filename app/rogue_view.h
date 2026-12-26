// WibWob Rogue: five floors of rooms, creatures, and terminals that open a real terminal window.
#ifndef ROGUE_VIEW_H
#define ROGUE_VIEW_H

#include "desk_clock.h"
#include "art_view.h"

#include <deque>
#include <random>

// Asks the app to open a terminal window: infoInt 1 with a data chip, 0 without.
extern const ushort cmRogueHackTerminal;

class TRogueView : public TArtView {
public:
    explicit TRogueView(const TRect& bounds);
    void draw() override;
    void changeBounds(const TRect& bounds) override;
    std::string describeState() const override;
    bool describeText(std::vector<std::string>& out) const override;

private:
    static constexpr int MAP_W = 60, MAP_H = 30, LOG_LINES = 5;
    enum Tile : uchar { Wall, Floor, Door, Stairs, Water, Terminal };
    enum ItemKind { Potion, Scroll, Gold, DataChip };
    enum Tone { Plain, Good, Bad, Info, Machine };
    struct Item { ItemKind kind; int x, y, value; };
    struct Creature { int kind, x, y, hp, maxHp, damage; };      // kind: a row of kCreatures
    struct Room {
        int x, y, w, h;
        int midX() const { return x + w / 2; }
        int midY() const { return y + h / 2; }
    };
    struct Player {
        int x {0}, y {0}, hp {20}, maxHp {20}, attack {3}, defense {1}, gold {0};
        int level {1}, xp {0}, xpNext {10}, floor {1}, chips {0};
    };
    struct Message { std::string text; Tone tone; };

    bool press(const KeyDownEvent& key) override;
    void newGame();
    // The floor
    void generateLevel();
    void split(int x, int y, int w, int h, int depth);
    void corridor(int x, int y, int toX, int toY);
    void placeTile(int x, int y, Tile t);
    void placeTerminal(const Room& r) { placeTile(std::min(r.midX() + 1, MAP_W - 1), r.midY(), Terminal); }
    void spawnCreatures();
    void spawnItems();
    Tile tileAt(int x, int y) const { return x < 0 || x >= MAP_W || y < 0 || y >= MAP_H ? Wall : map[y * MAP_W + x]; }
    bool isVisible(int x, int y) const;
    int pick(int low, int high) { return std::uniform_int_distribution<int>(low, high)(rng); }
    int inside(int from, int length) { return from + 1 + (int)(rng() % std::max(1, length - 2)); }
    // A turn
    Creature* creatureAt(int x, int y);
    void tryMove(int dx, int dy);
    void attack(Creature& c);
    void chase(Creature& c);
    void pickupItems();
    void useStairs();
    void useTerminal();
    void gainXp(int amount);
    void heal(int amount) { player.hp = std::min(player.maxHp, player.hp + amount); }
    void say(const std::string& text, Tone tone = Plain);
    void updateCamera();

    std::vector<Tile> map = std::vector<Tile>(MAP_W * MAP_H, Wall);
    std::vector<bool> seen = std::vector<bool>(MAP_W * MAP_H, false);
    std::vector<Room> rooms;
    std::vector<Creature> creatures;             // the living
    std::vector<Item> items;
    std::deque<Message> log;                     // the newest first
    Player player;
    bool gameOver {false}, victory {false};
    int camX {0}, camY {0};
    std::mt19937 rng {ww::dice()};
};

TWindow* createRogueWindow(const TRect& bounds);

#endif // ROGUE_VIEW_H
