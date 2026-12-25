#define Uses_TKeys
#include "rogue_view.h"

using art::ink;

namespace {

// Weakest first. A creature appears from its floor down, when a roll of 100 is under its number.
struct CreatureKind {
    char glyph; const char* name; TColorAttr colour;
    int floor, roll, hp, hpPerFloor, damage, damagePerFloor;
};
const CreatureKind kCreatures[] = {
    {'r', "rat",       ink(0, 0xAA7744),        1, 100, 2, 1, 1, 0},
    {'b', "bat",       ink(0, 0x8888AA),        1, 85,  3, 1, 1, 1},
    {'s', "skeleton",  ink(0, 0xDDDDDD),        1, 70,  6, 1, 2, 1},
    {'g', "goblin",    ink(0, 0x00AA00),        2, 50,  8, 1, 3, 1},
    {'G', "glitch",    ink(0x00FF00, 0),        3, 25, 12, 0, 5, 0},
    {'D', "DATA_WORM", ink(0xFF0000, 0xFFFF00), 4, 10, 30, 0, 8, 0},
};

struct Look { char glyph; TColorAttr colour; };
const TColorAttr kMachine = ink(0x002000, 0x00FF00);
const Look kTiles[] = {{'#', ink(0x303040, 0x606070)}, {'.', ink(0x101010, 0x404040)}, {'+', ink(0x604000, 0xCC8800)},
                       {'>', ink(0, 0xFFFFFF)}, {'~', ink(0x000040, 0x4080FF)}, {'&', kMachine}};
const Look kItems[] = {{'!', ink(0, 0xFF00FF)}, {'?', ink(0, 0x00FFFF)}, {'$', ink(0, 0xFFD700)}, {'d', kMachine}};
const TColorAttr kTones[] = {ink(0, 0x999999), ink(0, 0x00FF00), ink(0, 0xFF4444), ink(0, 0x8888FF), kMachine};
const TColorAttr kSeen = ink(0x080808, 0x303030);

std::string num(int n) { return std::to_string(n); }

} // namespace

TRogueView::TRogueView(const TRect& bounds) : TArtView(bounds, "rogue", 0) {
    options |= ofFirstClick;
    newGame();
}

void TRogueView::newGame() {
    player = Player{};
    gameOver = victory = false;
    log.clear();
    generateLevel();
    say("Welcome to WibWob Rogue!", Info);
    say("Find the stairs down. Reach floor 5.", Info);
    say("Press 'T' at terminals to hack.", Machine);
}

// ── The floor ───────────────────────────────────────────────────────────────

void TRogueView::placeTile(int x, int y, Tile t) {
    if (x >= 0 && x < MAP_W && y >= 0 && y < MAP_H) map[y * MAP_W + x] = t;
}

void TRogueView::corridor(int x, int y, int toX, int toY) {
    for (; x != toX; x += toX > x ? 1 : -1) placeTile(x, y, Floor);
    for (; y != toY; y += toY > y ? 1 : -1) placeTile(x, y, Floor);
    placeTile(x, y, Floor);
}

// Cuts the space in two along its longer side until the pieces are small, and puts a room in each.
void TRogueView::split(int x, int y, int w, int h, int depth) {
    if (w < 6 || h < 5) return;
    if (depth <= 0 || w < 12 || h < 10) {
        Room r;
        r.w = pick(3, std::min(w - 2, 10));
        r.h = pick(3, std::min(h - 2, 8));
        r.x = pick(x + 1, std::max(x + 1, x + w - r.w - 1));
        r.y = pick(y + 1, std::max(y + 1, y + h - r.h - 1));
        for (int row = r.y; row < r.y + r.h; ++row)
            for (int col = r.x; col < r.x + r.w; ++col) placeTile(col, row, Floor);
        rooms.push_back(r);
        return;
    }
    if (w > h || (w == h && rng() % 2 == 0)) {
        int at = pick(x + 6, x + w - 6);
        split(x, y, at - x, h, depth - 1);
        split(at, y, x + w - at, h, depth - 1);
    } else {
        int at = pick(y + 5, y + h - 5);
        split(x, y, w, at - y, depth - 1);
        split(x, at, w, y + h - at, depth - 1);
    }
}

void TRogueView::generateLevel() {
    std::fill(map.begin(), map.end(), Wall);
    std::fill(seen.begin(), seen.end(), false);
    rooms.clear();
    creatures.clear();
    items.clear();
    split(0, 0, MAP_W, MAP_H, 4);
    for (size_t i = 1; i < rooms.size(); ++i)
        corridor(rooms[i - 1].midX(), rooms[i - 1].midY(), rooms[i].midX(), rooms[i].midY());

    // A third of the gaps between two walls get a door.
    for (int y = 1; y < MAP_H - 1; ++y)
        for (int x = 1; x < MAP_W - 1; ++x) {
            auto across = [&](Tile t) { return tileAt(x - 1, y) == t && tileAt(x + 1, y) == t; };
            auto down = [&](Tile t) { return tileAt(x, y - 1) == t && tileAt(x, y + 1) == t; };
            if (tileAt(x, y) == Floor && ((across(Wall) && down(Floor)) || (down(Wall) && across(Floor))) && rng() % 3 == 0)
                placeTile(x, y, Door);
        }

    placeTile(rooms.back().midX(), rooms.back().midY(), Stairs);
    if (rooms.size() >= 2) placeTerminal(rooms[1]);
    if (rooms.size() >= 4) placeTerminal(rooms[pick(2, (int)rooms.size() - 2)]);
    for (const Room& r : rooms)
        if (rng() % 4 == 0) {
            int x = inside(r.x, r.w), y = inside(r.y, r.h);
            placeTile(x, y, Water);
            if (x + 1 < r.x + r.w) placeTile(x + 1, y, Water);
        }

    player.x = rooms[0].midX();
    player.y = rooms[0].midY();
    spawnCreatures();
    spawnItems();
    updateCamera();
}

void TRogueView::spawnCreatures() {
    if (rooms.size() < 2) return;
    for (int i = 0; i < 3 + player.floor * 2; ++i) {
        const Room& r = rooms[pick(1, (int)rooms.size() - 1)];
        Creature c;
        c.x = inside(r.x, r.w);
        c.y = inside(r.y, r.h);
        const int roll = (int)(rng() % 100);
        c.kind = (int)(sizeof(kCreatures) / sizeof(kCreatures[0])) - 1;
        while (player.floor < kCreatures[c.kind].floor || roll >= kCreatures[c.kind].roll) --c.kind;
        const CreatureKind& k = kCreatures[c.kind];
        c.hp = c.maxHp = k.hp + k.hpPerFloor * player.floor;
        c.damage = k.damage + k.damagePerFloor * player.floor;
        creatures.push_back(c);
    }
}

void TRogueView::spawnItems() {
    auto drop = [&](const Room& r, ItemKind kind, int value = 1, int upTo = 1) {
        int x = inside(r.x, r.w), y = inside(r.y, r.h);
        items.push_back({kind, x, y, upTo > 1 ? value + (int)(rng() % upTo) : value});
    };
    drop(rooms[0], DataChip);                    // there is always one to start with
    for (const Room& r : rooms) {
        if (rng() % 2 == 0) drop(r, Gold, 5, 15);
        if (rng() % 4 == 0) drop(r, Potion, 5, 8);
        if (rng() % 5 == 0) drop(r, DataChip);
        if (rng() % 6 == 0) drop(r, Scroll);
    }
}

// Within eight steps and nothing solid on the straight line between.
bool TRogueView::isVisible(int x, int y) const {
    const int dx = x - player.x, dy = y - player.y, steps = std::max(std::abs(dx), std::abs(dy));
    if (std::sqrt((float)(dx * dx + dy * dy)) > 8.0f) return false;
    float cx = player.x + 0.5f, cy = player.y + 0.5f;
    for (int i = 0; i < steps; ++i) {
        cx += (float)dx / steps;
        cy += (float)dy / steps;
        if ((int)cx == x && (int)cy == y) return true;
        if (tileAt((int)cx, (int)cy) == Wall) return false;
    }
    return true;
}

// ── A turn ──────────────────────────────────────────────────────────────────

void TRogueView::say(const std::string& text, Tone tone) {
    log.push_front({text, tone});
    if (log.size() > LOG_LINES * 2) log.pop_back();
}

TRogueView::Creature* TRogueView::creatureAt(int x, int y) {
    for (auto& c : creatures) if (c.hp > 0 && c.x == x && c.y == y) return &c;
    return nullptr;
}

void TRogueView::tryMove(int dx, int dy) {
    const int x = player.x + dx, y = player.y + dy;
    if (tileAt(x, y) == Wall) return;
    if (Creature* c = creatureAt(x, y)) return attack(*c);
    player.x = x;
    player.y = y;
    pickupItems();
    for (auto& c : creatures) if (c.hp > 0) chase(c);
    updateCamera();
}

void TRogueView::attack(Creature& c) {
    const CreatureKind& k = kCreatures[c.kind];
    const int damage = std::max(1, player.attack);
    c.hp -= damage;
    if (c.hp > 0) return say(std::string("You hit the ") + k.name + " for " + num(damage) + " (" + num(c.hp) + "/" + num(c.maxHp) + " HP)");
    const int xp = 2 + c.kind * 3;
    say(std::string("You slay the ") + k.name + "! (+" + num(xp) + " XP)", Good);
    gainXp(xp);
}

// One step closer along the longer way, or a blow when that step is where the player stands.
void TRogueView::chase(Creature& c) {
    const int dx = player.x - c.x, dy = player.y - c.y;
    if (std::sqrt((float)(dx * dx + dy * dy)) > 8.0f) return;
    int x = c.x, y = c.y;
    if (std::abs(dx) > std::abs(dy)) x += dx > 0 ? 1 : -1;
    else if (dy) y += dy > 0 ? 1 : -1;

    if (x == player.x && y == player.y) {
        const int damage = std::max(1, c.damage - player.defense);
        player.hp -= damage;
        say(std::string("The ") + kCreatures[c.kind].name + " hits you for " + num(damage) + " damage!", Bad);
        if (player.hp <= 0) {
            player.hp = 0;
            gameOver = true;
            say("You have been slain!", Bad);
        }
    } else if (tileAt(x, y) != Wall && !creatureAt(x, y)) {
        c.x = x;
        c.y = y;
    }
}

void TRogueView::pickupItems() {
    for (size_t i = 0; i < items.size();) {
        const Item it = items[i];
        if (it.x != player.x || it.y != player.y) { ++i; continue; }
        switch (it.kind) {
            case Gold:
                player.gold += it.value;
                say("Picked up " + num(it.value) + " gold.", Good);
                break;
            case Potion:
                heal(it.value);
                say("Drank health potion. +" + num(it.value) + " HP (" + num(player.hp) + "/" + num(player.maxHp) + ")", Good);
                break;
            case Scroll:
                std::fill(seen.begin(), seen.end(), true);
                say("The scroll reveals the dungeon map!", Info);
                break;
            case DataChip:
                player.chips++;
                say("Picked up a data chip.", Machine);
                break;
        }
        items.erase(items.begin() + i);
    }
}

void TRogueView::gainXp(int amount) {
    player.xp += amount;
    while (player.xp >= player.xpNext) {
        player.xp -= player.xpNext;
        player.level++;
        player.xpNext = 10 + player.level * 5;
        player.maxHp += 5;
        player.hp = player.maxHp;
        player.attack++;
        player.defense += player.level % 2 == 0;
        say("Level up! You are now level " + num(player.level) + ".", Good);
    }
}

void TRogueView::useStairs() {
    if (tileAt(player.x, player.y) != Stairs) return;
    if (++player.floor > 5) {
        victory = true;
        return say("You escaped WibWob Dungeon! VICTORY!", Good);
    }
    say("Descending to floor " + num(player.floor) + "...", Info);
    generateLevel();
}

// A terminal window opens either way; what it says depends on having a chip.
void TRogueView::useTerminal() {
    const int x = player.x, y = player.y;
    if (tileAt(x, y - 1) != Terminal && tileAt(x, y + 1) != Terminal && tileAt(x - 1, y) != Terminal &&
        tileAt(x + 1, y) != Terminal && tileAt(x, y) != Terminal)
        return say("No terminal nearby.");
    const bool chip = player.chips > 0;
    if (chip) {
        player.chips--;
        std::fill(seen.begin(), seen.end(), true);
        heal(10);
        gainXp(5);
        say("[TERMINAL] Data chip inserted.", Machine);
        say("[TERMINAL] System hacked: map revealed, +10HP, +5XP", Machine);
    } else {
        say("[TERMINAL] Access denied. Need data chip.", Machine);
        say("[TERMINAL] Find 'd' items in the dungeon.", Machine);
    }
    TEvent ev {};
    ev.what = evCommand;
    ev.message.command = cmRogueHackTerminal;
    ev.message.infoInt = chip;
    putEvent(ev);
}

// ── The screen ──────────────────────────────────────────────────────────────

void TRogueView::updateCamera() {
    const int viewW = size.x, viewH = size.y - LOG_LINES - 2;
    camX = std::max(0, std::min(player.x - viewW / 2, MAP_W - viewW));
    camY = std::max(0, std::min(player.y - viewH / 2, MAP_H - viewH));
}

void TRogueView::draw() {
    art::Canvas c(*this, ink(0x080808, 0x080808));
    const int mapRows = c.h - LOG_LINES - 2;     // then a row of numbers, a line, and the log
    std::vector<bool> visible(MAP_W * MAP_H);
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x)
            if (isVisible(x, y)) visible[y * MAP_W + x] = seen[y * MAP_W + x] = true;

    auto put = [&](int x, int y, char glyph, TColorAttr a) { if (y - camY < mapRows) c.put(x - camX, y - camY, glyph, a); };
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x) {
            const Look& look = kTiles[tileAt(x, y)];
            if (seen[y * MAP_W + x]) put(x, y, look.glyph, visible[y * MAP_W + x] ? look.colour : kSeen);
        }
    for (const Item& it : items)
        if (visible[it.y * MAP_W + it.x]) put(it.x, it.y, kItems[it.kind].glyph, kItems[it.kind].colour);
    for (const Creature& m : creatures)
        if (m.hp > 0 && visible[m.y * MAP_W + m.x]) put(m.x, m.y, kCreatures[m.kind].glyph, kCreatures[m.kind].colour);
    put(player.x, player.y, '@', ink(0, 0xFFFF00));

    const std::string hud = " HP:" + num(player.hp) + "/" + num(player.maxHp) + "  Atk:" + num(player.attack) + " Def:" +
                            num(player.defense) + "  Lv:" + num(player.level) + " XP:" + num(player.xp) + "/" + num(player.xpNext) +
                            "  Floor:" + num(player.floor) + "  Gold:" + num(player.gold) + "  Chips:" + num(player.chips);
    c.text(0, mapRows, hud, ink(0, 0xAAAAAA));
    c.text(4, mapRows, hud.substr(4, 10), ink(0, player.hp * 2 > player.maxHp ? 0x00FF00 : 0xFF0000));
    c.row(0, mapRows + 1, c.w, '-', ink(0, 0x404040));
    for (int i = 0; i < (int)log.size(); ++i) c.text(0, mapRows + 2 + i, log[i].text, kTones[log[i].tone]);

    const std::string over = gameOver ? " YOU DIED - Press R to restart " : victory ? " VICTORY! You escaped! Press R for new game " : "";
    c.text(std::max(0, (c.w - (int)over.size()) / 2), mapRows / 2, over, gameOver ? ink(0x400000, 0xFF0000) : ink(0x004000, 0xFFFF00));
    c.show();
}

bool TRogueView::press(const KeyDownEvent& k) {
    const int ch = k.charScan.charCode;
    if (ch == 'r' || ch == 'R') {
        const bool over = gameOver || victory;
        newGame();
        if (!over) {
            log.clear();
            say("New game started.", Info);
        }
        return true;
    }
    if (gameOver || victory) return false;
    // vi keys, the number pad, and the arrows
    static const struct { const char* keys; ushort arrow; int dx, dy; } moves[] = {
        {"k8", kbUp, 0, -1}, {"j2", kbDown, 0, 1}, {"h4", kbLeft, -1, 0}, {"l6", kbRight, 1, 0}, {"s5", 0, 0, 0},
        {"y7", 0, -1, -1}, {"u9", 0, 1, -1}, {"b1", 0, -1, 1}, {"n3", 0, 1, 1}};
    for (const auto& m : moves)
        if ((m.arrow && k.keyCode == m.arrow) || ch == m.keys[0] || ch == m.keys[1]) {
            tryMove(m.dx, m.dy);
            return true;
        }
    if (ch == '>' || ch == '.') useStairs();
    else if (ch == 't' || ch == 'T') useTerminal();
    else return false;
    return true;
}

void TRogueView::changeBounds(const TRect& bounds) {
    TView::changeBounds(bounds);
    updateCamera();
    drawView();
}

std::string TRogueView::describeState() const {
    std::string s = std::string("rogue game, ") + (victory ? "won" : gameOver ? "game over" : "playing") + ": floor " +
                    num(player.floor) + ", HP " + num(player.hp) + "/" + num(player.maxHp) + ", level " + num(player.level) +
                    ", gold " + num(player.gold);
    if (!log.empty()) s += "; last message: " + ww::clipText(log.back().text, 60);
    return s;
}

bool TRogueView::describeText(std::vector<std::string>& out) const {
    for (const auto& m : log) out.push_back(m.text);
    return true;
}

TWindow* createRogueWindow(const TRect& bounds) { return artWindow<TRogueView>(bounds, "WibWob Rogue"); }
