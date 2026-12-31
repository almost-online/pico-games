#pragma once

#include <stdint.h>
#include <string.h>

namespace Combat {

constexpr uint16_t ARENA_WIDTH = 300;
constexpr uint16_t ARENA_HEIGHT = 220;
constexpr uint8_t MAX_PLAYERS = 2;
constexpr uint8_t MAX_BULLETS_PER_PLAYER = 3;
constexpr uint8_t MAX_BULLETS = MAX_PLAYERS * MAX_BULLETS_PER_PLAYER;
constexpr uint8_t MAX_WALLS = 20;
constexpr uint8_t SCORE_TO_WIN = 10;
constexpr uint32_t MATCH_DURATION_MS = 120000;
constexpr uint32_t BULLET_RELOAD_MS = 400;
constexpr uint32_t SPIN_DURATION_MS = 1000;
constexpr uint32_t INVULNERABILITY_MS = 1500;
constexpr uint32_t INVISIBLE_REVEAL_MS = 400;
constexpr uint32_t GUIDED_HOLD_MS = 350;
constexpr int32_t FIXED_ONE = 256;
constexpr int16_t TANK_RADIUS = 7;
constexpr int16_t BULLET_RADIUS = 1;

enum class Arena : uint8_t { Open, ClassicMaze, Ricochet, Bunker };
enum class Mode : uint8_t { TankPong, DirectHit, InvisibleTanks, Biplanes };
enum class Control : uint8_t { DirectVector, TankSteering };
enum class Opponent : uint8_t { Cpu, LocalPlayer };

enum Event : uint8_t {
    EventNone = 0,
    EventShot = 1 << 0,
    EventRicochet = 1 << 1,
    EventWall = 1 << 2,
    EventHit = 1 << 3,
    EventBulletClash = 1 << 4,
    EventRespawn = 1 << 5
};

struct Settings {
    Arena arena = Arena::Open;
    Mode mode = Mode::TankPong;
    Control control = Control::DirectVector;
    Opponent opponent = Opponent::Cpu;
    bool guided = true;
};

struct Wall {
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
};

struct Input {
    int16_t stickX = 0;
    int16_t stickY = 0;
    bool firePressed = false;
    bool fireDown = false;
};

struct Tank {
    int32_t x = 0;
    int32_t y = 0;
    uint32_t respawnAt = 0;
    uint32_t invulnerableUntil = 0;
    uint32_t revealUntil = 0;
    uint32_t fireHeldSince = 0;
    uint32_t burstNextAt = 0;
    uint32_t cpuNextAt = 0;
    uint16_t score = 0;
    uint16_t kills = 0;
    uint16_t deaths = 0;
    uint8_t angle = 0;
    uint8_t burstRemaining = 0;
    bool alive = true;
    bool fireHeld = false;
};

struct Bullet {
    int32_t x = 0;
    int32_t y = 0;
    int32_t trailX[3] = {};
    int32_t trailY[3] = {};
    uint32_t firedAt = 0;
    uint32_t sparkAt = 0;
    uint16_t speed = 0;
    uint8_t owner = 0;
    uint8_t slot = 0;
    uint8_t angle = 0;
    uint8_t bounces = 0;
    uint8_t trailCount = 0;
    bool active = false;
};

struct GameState {
    Settings settings;
    Tank players[MAX_PLAYERS];
    Bullet bullets[MAX_BULLETS];
    Wall walls[MAX_WALLS];
    uint32_t reloadAt[MAX_PLAYERS][MAX_BULLETS_PER_PLAYER] = {};
    uint32_t randomState = 1;
    uint32_t startedAt = 0;
    uint32_t lastUpdatedAt = 0;
    uint16_t wallCount = 0;
    int8_t roundWinner = -1;
    uint8_t events = EventNone;
    uint8_t eventBounceCount = 0;
    bool matchEnded = false;
};

namespace Detail {

constexpr int16_t DIRECTIONS[32][2] = {
    {256, 0},    {251, 50},   {237, 98},   {213, 142},  {181, 181},
    {142, 213},  {98, 237},   {50, 251},   {0, 256},    {-50, 251},
    {-98, 237},  {-142, 213}, {-181, 181}, {-213, 142}, {-237, 98},
    {-251, 50},  {-256, 0},  {-251, -50}, {-237, -98}, {-213, -142},
    {-181, -181},{-142, -213},{-98, -237}, {-50, -251}, {0, -256},
    {50, -251},  {98, -237},  {142, -213}, {181, -181}, {213, -142},
    {237, -98},  {251, -50}};

inline int32_t magnitude(int32_t value) {
    return value < 0 ? -value : value;
}

inline int8_t angleDifference(uint8_t from, uint8_t to) {
    const uint8_t clockwise = static_cast<uint8_t>((to - from) & 31);
    if (clockwise == 0) return 0;
    return clockwise <= 16 ? static_cast<int8_t>(clockwise)
                           : static_cast<int8_t>(clockwise) - 32;
}

inline uint8_t vectorAngle(int32_t x, int32_t y) {
    if (magnitude(x) < 1 && magnitude(y) < 1) return 0;
    int32_t bestDot = INT32_MIN;
    uint8_t bestAngle = 0;
    for (uint8_t angle = 0; angle < 32; ++angle) {
        const int32_t dot = static_cast<int32_t>(x) * DIRECTIONS[angle][0] +
                            static_cast<int32_t>(y) * DIRECTIONS[angle][1];
        if (dot > bestDot) {
            bestDot = dot;
            bestAngle = angle;
        }
    }
    return bestAngle;
}

inline uint8_t cardinalAngle(int32_t x, int32_t y) {
    if (magnitude(x) >= magnitude(y)) return x >= 0 ? 0 : 16;
    return y >= 0 ? 8 : 24;
}

inline uint8_t turnToward(uint8_t from, uint8_t to, uint8_t steps = 1) {
    const int8_t difference = angleDifference(from, to);
    if (difference > 0) return static_cast<uint8_t>((from + steps) & 31);
    if (difference < 0) return static_cast<uint8_t>((from + 31) & 31);
    return from;
}

inline uint8_t reflectX(uint8_t angle) {
    return static_cast<uint8_t>((16 + 32 - angle) & 31);
}

inline uint8_t reflectY(uint8_t angle) {
    return static_cast<uint8_t>((32 - angle) & 31);
}

inline uint32_t nextRandom(GameState& game) {
    game.randomState = game.randomState * 1664525u + 1013904223u;
    return game.randomState;
}

inline int32_t square(int32_t value) { return value * value; }

inline void addWall(GameState& game, int16_t x, int16_t y, int16_t width,
                    int16_t height) {
    if (game.wallCount >= MAX_WALLS || width <= 0 || height <= 0) return;
    Wall& wall = game.walls[game.wallCount++];
    wall = {x, y, width, height};
}

inline void makeWalls(GameState& game) {
    game.wallCount = 0;
    switch (game.settings.arena) {
        case Arena::Open:
            addWall(game, 137, 48, 26, 42);
            addWall(game, 137, 130, 26, 42);
            break;
        case Arena::ClassicMaze:
            addWall(game, 66, 42, 10, 52);
            addWall(game, 66, 42, 48, 10);
            addWall(game, 66, 84, 48, 10);
            addWall(game, 224, 42, 10, 52);
            addWall(game, 186, 42, 48, 10);
            addWall(game, 186, 84, 48, 10);
            addWall(game, 66, 126, 10, 52);
            addWall(game, 66, 168, 48, 10);
            addWall(game, 224, 126, 10, 52);
            addWall(game, 186, 168, 48, 10);
            break;
        case Arena::Ricochet:
            addWall(game, 46, 48, 42, 8);
            addWall(game, 212, 48, 42, 8);
            addWall(game, 46, 164, 42, 8);
            addWall(game, 212, 164, 42, 8);
            addWall(game, 133, 46, 34, 9);
            addWall(game, 133, 165, 34, 9);
            addWall(game, 86, 101, 42, 8);
            addWall(game, 172, 111, 42, 8);
            addWall(game, 133, 76, 8, 25);
            addWall(game, 159, 119, 8, 25);
            break;
        case Arena::Bunker:
            addWall(game, 112, 67, 76, 10);
            addWall(game, 112, 143, 76, 10);
            addWall(game, 112, 77, 10, 24);
            addWall(game, 178, 119, 10, 24);
            addWall(game, 52, 94, 38, 9);
            addWall(game, 210, 117, 38, 9);
            addWall(game, 52, 117, 9, 28);
            addWall(game, 239, 75, 9, 28);
            break;
    }
}

inline bool wallAt(const GameState& game, int32_t x, int32_t y,
                   int16_t radius) {
    const int32_t minX = static_cast<int32_t>(4 + radius) * FIXED_ONE;
    const int32_t maxX = static_cast<int32_t>(ARENA_WIDTH - 4 - radius) * FIXED_ONE;
    const int32_t minY = static_cast<int32_t>(4 + radius) * FIXED_ONE;
    const int32_t maxY = static_cast<int32_t>(ARENA_HEIGHT - 4 - radius) * FIXED_ONE;
    if (x < minX || x > maxX || y < minY || y > maxY) return true;
    if (game.settings.mode == Mode::Biplanes) return false;
    for (uint8_t index = 0; index < game.wallCount; ++index) {
        const Wall& wall = game.walls[index];
        const int32_t left = static_cast<int32_t>(wall.x - radius) * FIXED_ONE;
        const int32_t right = static_cast<int32_t>(wall.x + wall.width + radius) * FIXED_ONE;
        const int32_t top = static_cast<int32_t>(wall.y - radius) * FIXED_ONE;
        const int32_t bottom = static_cast<int32_t>(wall.y + wall.height + radius) * FIXED_ONE;
        if (x >= left && x <= right && y >= top && y <= bottom) return true;
    }
    return false;
}

inline uint16_t distancePixelsSquared(int32_t ax, int32_t ay,
                                      int32_t bx, int32_t by) {
    const int32_t dx = (ax - bx) / FIXED_ONE;
    const int32_t dy = (ay - by) / FIXED_ONE;
    const uint32_t distance = static_cast<uint32_t>(square(dx) + square(dy));
    return distance > 65535u ? 65535u : static_cast<uint16_t>(distance);
}

inline int16_t speedFromMagnitude(int16_t x, int16_t y, int16_t maxSpeed) {
    const int16_t maximum = magnitude(x) > magnitude(y) ? magnitude(x) : magnitude(y);
    if (maximum < 400) return 0;
    int32_t scaled = (static_cast<int32_t>(maximum - 400) * maxSpeed) / 1648;
    if (scaled < 0) scaled = 0;
    if (scaled > maxSpeed) scaled = maxSpeed;
    return static_cast<int16_t>(scaled);
}

inline bool lineClear(const GameState& game, int32_t x, int32_t y,
                      uint8_t angle, int16_t distance, int16_t radius = 1) {
    const int16_t dx = DIRECTIONS[angle][0];
    const int16_t dy = DIRECTIONS[angle][1];
    for (int16_t travelled = 4; travelled <= distance; travelled += 4) {
        const int32_t px = x + static_cast<int32_t>(dx) * travelled;
        const int32_t py = y + static_cast<int32_t>(dy) * travelled;
        if (wallAt(game, px, py, radius)) return false;
    }
    return true;
}

inline bool pathCanHit(const GameState& game, int32_t x, int32_t y,
                       uint8_t angle, const Tank& target,
                       bool allowOneBounce) {
    uint8_t bounces = 0;
    for (uint16_t step = 0; step < 72; ++step) {
        const int32_t nextX = x + static_cast<int32_t>(DIRECTIONS[angle][0]) * 4;
        const int32_t nextY = y + static_cast<int32_t>(DIRECTIONS[angle][1]) * 4;
        if (distancePixelsSquared(nextX, nextY, target.x, target.y) <=
            (TANK_RADIUS + 4) * (TANK_RADIUS + 4)) return true;
        if (wallAt(game, nextX, nextY, BULLET_RADIUS)) {
            if (!allowOneBounce || bounces != 0) return false;
            const bool hitX = wallAt(game, nextX, y, BULLET_RADIUS);
            const bool hitY = wallAt(game, x, nextY, BULLET_RADIUS);
            if (hitX) angle = reflectX(angle);
            if (hitY) angle = reflectY(angle);
            if (!hitX && !hitY) angle = reflectX(angle);
            bounces = 1;
            x += static_cast<int32_t>(DIRECTIONS[angle][0]) * 4;
            y += static_cast<int32_t>(DIRECTIONS[angle][1]) * 4;
            continue;
        }
        x = nextX;
        y = nextY;
    }
    return false;
}

}  // namespace Detail

inline void normalizeSettings(Settings& settings) {
    if (static_cast<uint8_t>(settings.arena) > static_cast<uint8_t>(Arena::Bunker)) {
        settings.arena = Arena::Open;
    }
    if (static_cast<uint8_t>(settings.mode) > static_cast<uint8_t>(Mode::Biplanes)) {
        settings.mode = Mode::TankPong;
    }
    if (static_cast<uint8_t>(settings.control) > static_cast<uint8_t>(Control::TankSteering)) {
        settings.control = Control::DirectVector;
    }
    if (static_cast<uint8_t>(settings.opponent) > static_cast<uint8_t>(Opponent::LocalPlayer)) {
        settings.opponent = Opponent::Cpu;
    }
}

inline uint8_t availableAmmo(const GameState& game, uint8_t player, uint32_t now) {
    if (player >= MAX_PLAYERS) return 0;
    uint8_t available = 0;
    for (uint8_t slot = 0; slot < MAX_BULLETS_PER_PLAYER; ++slot) {
        const uint8_t bulletIndex = static_cast<uint8_t>(player * MAX_BULLETS_PER_PLAYER + slot);
        if (!game.bullets[bulletIndex].active &&
            static_cast<int32_t>(now - game.reloadAt[player][slot]) >= 0) {
            ++available;
        }
    }
    return available;
}

inline uint8_t activeBulletCount(const GameState& game, uint8_t player) {
    if (player >= MAX_PLAYERS) return 0;
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < MAX_BULLETS_PER_PLAYER; ++slot) {
        count += game.bullets[player * MAX_BULLETS_PER_PLAYER + slot].active;
    }
    return count;
}

inline void beginMatch(GameState& game, Settings settings, uint32_t seed,
                       uint32_t now) {
    normalizeSettings(settings);
    game = GameState{};
    game.settings = settings;
    game.randomState = seed == 0 ? 1 : seed;
    game.startedAt = now;
    game.lastUpdatedAt = now;
    Detail::makeWalls(game);
    game.players[0].x = 30 * FIXED_ONE;
    game.players[0].y = static_cast<int32_t>(ARENA_HEIGHT / 2) * FIXED_ONE;
    game.players[0].angle = 0;
    game.players[1].x = 270 * FIXED_ONE;
    game.players[1].y = static_cast<int32_t>(ARENA_HEIGHT / 2) * FIXED_ONE;
    game.players[1].angle = 16;
}

inline bool isVisible(const GameState& game, uint8_t player, uint32_t now) {
    if (player >= MAX_PLAYERS || !game.players[player].alive) return false;
    if (game.settings.mode != Mode::InvisibleTanks) return true;
    return static_cast<int32_t>(game.players[player].revealUntil - now) > 0;
}

inline uint8_t chooseAimAngle(const GameState& game, uint8_t shooter) {
    if (shooter >= MAX_PLAYERS) return 0;
    const Tank& tank = game.players[shooter];
    const Tank& target = game.players[1 - shooter];
    const uint8_t directAngle = Detail::vectorAngle(
        target.x - tank.x, target.y - tank.y);
    const int32_t startX = tank.x +
        static_cast<int32_t>(Detail::DIRECTIONS[tank.angle][0]) * (TANK_RADIUS + 4);
    const int32_t startY = tank.y +
        static_cast<int32_t>(Detail::DIRECTIONS[tank.angle][1]) * (TANK_RADIUS + 4);
    int8_t bestDifference = 32;
    uint8_t bestAngle = directAngle;
    const bool ricochet = game.settings.mode == Mode::TankPong;
    for (uint8_t angle = 0; angle < 32; ++angle) {
        if (!Detail::pathCanHit(game, startX, startY, angle, target, ricochet)) continue;
        const int8_t difference = Detail::angleDifference(directAngle, angle);
        const int8_t absoluteDifference = difference < 0 ? -difference : difference;
        if (absoluteDifference < bestDifference) {
            bestDifference = absoluteDifference;
            bestAngle = angle;
        }
    }
    return bestAngle;
}

namespace Detail {

inline int16_t rayClearance(const GameState& game, int32_t x, int32_t y,
                            uint8_t angle) {
    for (int16_t travelled = 4; travelled <= 56; travelled += 4) {
        const int32_t px = x + static_cast<int32_t>(DIRECTIONS[angle][0]) * travelled;
        const int32_t py = y + static_cast<int32_t>(DIRECTIONS[angle][1]) * travelled;
        if (wallAt(game, px, py, TANK_RADIUS)) return travelled - 4;
    }
    return 56;
}

inline bool dodgesIncomingShot(const GameState& game, uint8_t player,
                               uint8_t angle) {
    const Tank& tank = game.players[player];
    const int32_t nextX = tank.x + static_cast<int32_t>(DIRECTIONS[angle][0]) * 20;
    const int32_t nextY = tank.y + static_cast<int32_t>(DIRECTIONS[angle][1]) * 20;
    for (uint8_t index = 0; index < MAX_BULLETS; ++index) {
        const Bullet& bullet = game.bullets[index];
        if (!bullet.active || bullet.owner == player) continue;
        if (distancePixelsSquared(nextX, nextY, bullet.x, bullet.y) < 20 * 20) {
            return true;
        }
    }
    return false;
}

inline Input cpuInput(GameState& game, uint32_t now) {
    Input input;
    if (game.settings.opponent != Opponent::Cpu || game.matchEnded) return input;
    Tank& cpu = game.players[1];
    if (static_cast<int32_t>(now - cpu.cpuNextAt) < 0) return input;
    cpu.cpuNextAt = now + 130;
    const uint8_t target = 0;
    int16_t bestValue = INT16_MIN;
    uint8_t bestAngle = cpu.angle;
    for (int8_t turn = -8; turn <= 8; ++turn) {
        const uint8_t candidate = static_cast<uint8_t>((cpu.angle + turn + 32) & 31);
        const int16_t straight = rayClearance(game, cpu.x, cpu.y, candidate);
        const int16_t left = rayClearance(game, cpu.x, cpu.y,
            static_cast<uint8_t>((candidate + 29) & 31));
        const int16_t right = rayClearance(game, cpu.x, cpu.y,
            static_cast<uint8_t>((candidate + 3) & 31));
        int16_t value = static_cast<int16_t>(straight + (left + right) / 4);
        if (dodgesIncomingShot(game, 1, candidate)) value -= 50;
        const uint8_t desired = vectorAngle(
            game.players[target].x - cpu.x,
            game.players[target].y - cpu.y);
        const int8_t toTarget = angleDifference(candidate, desired);
        value -= static_cast<int16_t>((toTarget < 0 ? -toTarget : toTarget) / 2);
        if (value > bestValue) {
            bestValue = value;
            bestAngle = candidate;
        }
    }
    input.stickX = DIRECTIONS[bestAngle][0];
    input.stickY = DIRECTIONS[bestAngle][1];
    const uint8_t aim = chooseAimAngle(game, 1);
    if (angleDifference(cpu.angle, aim) >= -1 && angleDifference(cpu.angle, aim) <= 1 &&
        availableAmmo(game, 1, now) > 0) {
        input.firePressed = true;
    }
    return input;
}

inline bool spawnIsSafe(const GameState& game, uint8_t player,
                        int32_t x, int32_t y) {
    if (wallAt(game, x, y, TANK_RADIUS)) return false;
    const Tank& opponent = game.players[1 - player];
    if (opponent.alive && distancePixelsSquared(x, y, opponent.x, opponent.y) < 60 * 60) {
        return false;
    }
    return true;
}

inline void respawn(GameState& game, uint8_t player, uint32_t now) {
    Tank& tank = game.players[player];
    for (uint8_t attempt = 0; attempt < 48; ++attempt) {
        const int32_t x = (20 + nextRandom(game) % 261) * FIXED_ONE;
        const int32_t y = (20 + nextRandom(game) % 181) * FIXED_ONE;
        if (spawnIsSafe(game, player, x, y)) {
            tank.x = x;
            tank.y = y;
            break;
        }
    }
    if (!spawnIsSafe(game, player, tank.x, tank.y)) {
        tank.x = (player == 0 ? 30 : 270) * FIXED_ONE;
        tank.y = (ARENA_HEIGHT / 2) * FIXED_ONE;
    }
    tank.angle = player == 0 ? 0 : 16;
    tank.alive = true;
    tank.respawnAt = 0;
    tank.invulnerableUntil = now + INVULNERABILITY_MS;
    tank.revealUntil = now + INVISIBLE_REVEAL_MS;
    game.events |= EventRespawn;
}

inline void removeBullet(GameState& game, Bullet& bullet, uint32_t now) {
    if (bullet.active && bullet.owner < MAX_PLAYERS && bullet.slot < MAX_BULLETS_PER_PLAYER) {
        game.reloadAt[bullet.owner][bullet.slot] = now + BULLET_RELOAD_MS;
    }
    bullet.active = false;
}

inline bool fire(GameState& game, uint8_t player, uint32_t now) {
    if (player >= MAX_PLAYERS || !game.players[player].alive || game.matchEnded) return false;
    for (uint8_t slot = 0; slot < MAX_BULLETS_PER_PLAYER; ++slot) {
        const uint8_t index = static_cast<uint8_t>(player * MAX_BULLETS_PER_PLAYER + slot);
        Bullet& bullet = game.bullets[index];
        if (bullet.active || static_cast<int32_t>(now - game.reloadAt[player][slot]) < 0) continue;
        Tank& tank = game.players[player];
        const uint8_t angle = tank.angle;
        bullet = Bullet{};
        bullet.active = true;
        bullet.owner = player;
        bullet.slot = slot;
        bullet.angle = angle;
        bullet.firedAt = now;
        bullet.speed = game.settings.mode == Mode::DirectHit ? 6 * FIXED_ONE : 4 * FIXED_ONE;
        bullet.x = tank.x + static_cast<int32_t>(DIRECTIONS[angle][0]) * (TANK_RADIUS + 4);
        bullet.y = tank.y + static_cast<int32_t>(DIRECTIONS[angle][1]) * (TANK_RADIUS + 4);
        tank.revealUntil = now + INVISIBLE_REVEAL_MS;
        game.events |= EventShot;
        return true;
    }
    return false;
}

inline void destroyTank(GameState& game, uint8_t victim, uint8_t owner,
                        uint8_t bounces, uint32_t now) {
    Tank& tank = game.players[victim];
    if (!tank.alive) return;
    tank.alive = false;
    tank.respawnAt = now + SPIN_DURATION_MS;
    ++tank.deaths;
    tank.revealUntil = now + INVISIBLE_REVEAL_MS;
    if (owner < MAX_PLAYERS && owner != victim) {
        Tank& killer = game.players[owner];
        killer.score = static_cast<uint16_t>(killer.score + (bounces > 0 ? 2 : 1));
        ++killer.kills;
        game.events |= EventHit;
        if (killer.score >= SCORE_TO_WIN) {
            game.matchEnded = true;
            game.roundWinner = static_cast<int8_t>(owner);
        }
    }
}

inline void updateTank(GameState& game, uint8_t player, const Input& input,
                       uint32_t dt, uint32_t now) {
    Tank& tank = game.players[player];
    if (!tank.alive) {
        if (!game.matchEnded && static_cast<int32_t>(now - tank.respawnAt) >= 0) {
            respawn(game, player, now);
        }
        return;
    }
    if (input.firePressed) {
        tank.fireHeld = input.fireDown;
        tank.fireHeldSince = now;
        if (game.settings.mode == Mode::Biplanes) {
            tank.burstRemaining = 3;
            tank.burstNextAt = now;
        } else {
            fire(game, player, now);
        }
    } else if (input.fireDown && !tank.fireHeld) {
        tank.fireHeld = true;
        tank.fireHeldSince = now;
    } else if (!input.fireDown) {
        tank.fireHeld = false;
    }

    const int16_t absX = magnitude(input.stickX);
    const int16_t absY = magnitude(input.stickY);
    const bool hasAim = absX > 400 || absY > 400;
    if (game.settings.mode == Mode::Biplanes) {
        if (game.settings.control == Control::DirectVector && hasAim) {
            const uint8_t target = vectorAngle(input.stickX, input.stickY);
            tank.angle = turnToward(tank.angle, target, 1);
        } else if (game.settings.control == Control::TankSteering) {
            if (input.stickX < -400) tank.angle = static_cast<uint8_t>((tank.angle + 31) & 31);
            if (input.stickX > 400) tank.angle = static_cast<uint8_t>((tank.angle + 1) & 31);
            if (input.stickY < -400) tank.angle = static_cast<uint8_t>((tank.angle + 31) & 31);
            if (input.stickY > 400) tank.angle = static_cast<uint8_t>((tank.angle + 1) & 31);
        }
        const int32_t travel = static_cast<int32_t>(2 * FIXED_ONE) * dt / 16;
        tank.x += static_cast<int32_t>(DIRECTIONS[tank.angle][0]) * travel / 256;
        tank.y += static_cast<int32_t>(DIRECTIONS[tank.angle][1]) * travel / 256;
        const int32_t minX = 8 * FIXED_ONE;
        const int32_t maxX = (ARENA_WIDTH - 8) * FIXED_ONE;
        const int32_t minY = 8 * FIXED_ONE;
        const int32_t maxY = (ARENA_HEIGHT - 8) * FIXED_ONE;
        if (tank.x < minX) tank.x = maxX;
        if (tank.x > maxX) tank.x = minX;
        if (tank.y < minY) tank.y = maxY;
        if (tank.y > maxY) tank.y = minY;
    } else {
        int16_t speed = 0;
        int8_t direction = 1;
        if (game.settings.control == Control::DirectVector) {
            if (hasAim) tank.angle = cardinalAngle(input.stickX, input.stickY);
            speed = speedFromMagnitude(input.stickX, input.stickY, 2 * FIXED_ONE);
        } else {
            if (input.stickX < -400) tank.angle = static_cast<uint8_t>((tank.angle + 31) & 31);
            if (input.stickX > 400) tank.angle = static_cast<uint8_t>((tank.angle + 1) & 31);
            speed = speedFromMagnitude(0, input.stickY, 2 * FIXED_ONE);
            if (input.stickY > 0) direction = -1;
        }
        const int32_t travel = static_cast<int32_t>(speed) * dt / 16 * direction;
        const int32_t nextX = tank.x + static_cast<int32_t>(DIRECTIONS[tank.angle][0]) * travel / 256;
        const int32_t nextY = tank.y + static_cast<int32_t>(DIRECTIONS[tank.angle][1]) * travel / 256;
        if (!wallAt(game, nextX, nextY, TANK_RADIUS)) {
            tank.x = nextX;
            tank.y = nextY;
        } else {
            tank.revealUntil = now + INVISIBLE_REVEAL_MS;
            game.events |= EventWall;
        }
    }

    if (tank.burstRemaining > 0 && static_cast<int32_t>(now - tank.burstNextAt) >= 0) {
        if (fire(game, player, now)) --tank.burstRemaining;
        tank.burstNextAt = now + 90;
    }
    if (game.settings.guided && tank.fireHeld && input.fireDown &&
        now - tank.fireHeldSince >= GUIDED_HOLD_MS && hasAim) {
        int8_t latest = -1;
        uint32_t latestAt = 0;
        for (uint8_t slot = 0; slot < MAX_BULLETS_PER_PLAYER; ++slot) {
            Bullet& bullet = game.bullets[player * MAX_BULLETS_PER_PLAYER + slot];
            if (bullet.active && (latest < 0 || static_cast<int32_t>(bullet.firedAt - latestAt) > 0)) {
                latest = static_cast<int8_t>(slot);
                latestAt = bullet.firedAt;
            }
        }
        if (latest >= 0) {
            Bullet& bullet = game.bullets[player * MAX_BULLETS_PER_PLAYER + latest];
            bullet.angle = turnToward(bullet.angle, vectorAngle(input.stickX, input.stickY), 1);
        }
    }
}

inline void moveBullet(GameState& game, Bullet& bullet, uint32_t dt, uint32_t now) {
    if (!bullet.active) return;
    const uint32_t distance = static_cast<uint32_t>(bullet.speed) * dt / 16;
    const uint8_t substeps = static_cast<uint8_t>((distance + 2 * FIXED_ONE - 1) /
                                                   (2 * FIXED_ONE));
    const uint8_t count = substeps == 0 ? 1 : substeps;
    const int32_t stepDistance = static_cast<int32_t>(distance / count);
    for (uint8_t step = 0; step < count && bullet.active; ++step) {
        const int32_t oldX = bullet.x;
        const int32_t oldY = bullet.y;
        const int32_t dx = static_cast<int32_t>(DIRECTIONS[bullet.angle][0]) *
                           stepDistance / 256;
        const int32_t dy = static_cast<int32_t>(DIRECTIONS[bullet.angle][1]) *
                           stepDistance / 256;
        const int32_t nextX = oldX + dx;
        const int32_t nextY = oldY + dy;
        if (game.settings.mode == Mode::Biplanes) {
            bullet.x = nextX;
            bullet.y = nextY;
            if (bullet.x < 4 * FIXED_ONE || bullet.x > (ARENA_WIDTH - 4) * FIXED_ONE ||
                bullet.y < 4 * FIXED_ONE || bullet.y > (ARENA_HEIGHT - 4) * FIXED_ONE) {
                removeBullet(game, bullet, now);
            }
        } else if (wallAt(game, nextX, nextY, BULLET_RADIUS)) {
            const bool hitX = wallAt(game, nextX, oldY, BULLET_RADIUS);
            const bool hitY = wallAt(game, oldX, nextY, BULLET_RADIUS);
            if (game.settings.mode == Mode::TankPong && bullet.bounces < 4) {
                if (hitX) bullet.angle = reflectX(bullet.angle);
                if (hitY) bullet.angle = reflectY(bullet.angle);
                if (!hitX && !hitY) bullet.angle = reflectX(bullet.angle);
                ++bullet.bounces;
                bullet.sparkAt = now;
                game.eventBounceCount = bullet.bounces;
                bullet.x = oldX + static_cast<int32_t>(DIRECTIONS[bullet.angle][0]) * FIXED_ONE / 2;
                bullet.y = oldY + static_cast<int32_t>(DIRECTIONS[bullet.angle][1]) * FIXED_ONE / 2;
                game.events |= EventRicochet;
            } else {
                game.events |= EventWall;
                removeBullet(game, bullet, now);
            }
        } else {
            bullet.x = nextX;
            bullet.y = nextY;
        }
        if (!bullet.active) break;

        for (uint8_t other = 0; other < MAX_BULLETS; ++other) {
            if (other == static_cast<uint8_t>(&bullet - game.bullets)) continue;
            Bullet& enemyShot = game.bullets[other];
            if (!enemyShot.active || enemyShot.owner == bullet.owner) continue;
            if (distancePixelsSquared(bullet.x, bullet.y, enemyShot.x, enemyShot.y) <= 4) {
                removeBullet(game, bullet, now);
                removeBullet(game, enemyShot, now);
                game.events |= EventBulletClash;
                break;
            }
        }
        if (!bullet.active) break;
        const uint8_t victim = static_cast<uint8_t>(1 - bullet.owner);
        Tank& target = game.players[victim];
        if (target.alive && distancePixelsSquared(bullet.x, bullet.y, target.x, target.y) <=
            (TANK_RADIUS + BULLET_RADIUS) * (TANK_RADIUS + BULLET_RADIUS) &&
            static_cast<int32_t>(now - target.invulnerableUntil) >= 0) {
            const uint8_t owner = bullet.owner;
            const uint8_t bounces = bullet.bounces;
            removeBullet(game, bullet, now);
            destroyTank(game, victim, owner, bounces, now);
            break;
        }
        for (uint8_t trail = 2; trail > 0; --trail) {
            bullet.trailX[trail] = bullet.trailX[trail - 1];
            bullet.trailY[trail] = bullet.trailY[trail - 1];
        }
        bullet.trailX[0] = oldX;
        bullet.trailY[0] = oldY;
        if (bullet.trailCount < 3) ++bullet.trailCount;
    }
}

}  // namespace Detail

inline void updateGame(GameState& game, Input inputs[MAX_PLAYERS], uint32_t now) {
    if (game.matchEnded) return;
    game.events = EventNone;
    game.eventBounceCount = 0;
    uint32_t elapsed = now - game.lastUpdatedAt;
    if (elapsed > 80) elapsed = 80;
    game.lastUpdatedAt = now;
    if (game.settings.opponent == Opponent::Cpu) {
        inputs[1] = Detail::cpuInput(game, now);
    }
    bool firstStep = true;
    while ((elapsed > 0 || firstStep) && !game.matchEnded) {
        const uint32_t dt = elapsed > 16 ? 16 : elapsed;
        if (elapsed > 0) elapsed -= dt;
        firstStep = false;
        for (uint8_t player = 0; player < MAX_PLAYERS; ++player) {
            Detail::updateTank(game, player, inputs[player], dt, now - elapsed);
        }
        inputs[0].firePressed = false;
        inputs[1].firePressed = false;
        for (uint8_t index = 0; index < MAX_BULLETS && !game.matchEnded; ++index) {
            Detail::moveBullet(game, game.bullets[index], dt, now - elapsed);
        }
    }
    if (!game.matchEnded && now - game.startedAt >= MATCH_DURATION_MS) {
        game.matchEnded = true;
        if (game.players[0].score > game.players[1].score) game.roundWinner = 0;
        else if (game.players[1].score > game.players[0].score) game.roundWinner = 1;
        else game.roundWinner = -1;
    }
}

inline uint16_t remainingSeconds(const GameState& game, uint32_t now) {
    const uint32_t elapsed = now - game.startedAt;
    if (elapsed >= MATCH_DURATION_MS) return 0;
    return static_cast<uint16_t>((MATCH_DURATION_MS - elapsed + 999) / 1000);
}

}  // namespace Combat