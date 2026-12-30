#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "../app_platform.h"
#include "atomic_bomberman.h"
#include "bomberman_logic.h"
#include "sprites.h"

namespace AtomicBombermanGame {
namespace {

using AtomicBomberman::PowerupType;
using AtomicBomberman::Point;
using AtomicBomberman::TankDirection;
using AtomicBomberman::Tile;
using AtomicBomberman::Upgrades;
using AppPlatform::PIN_FIRE1;
using AppPlatform::PIN_FIRE2;
using AppPlatform::PIN_START;
using AppPlatform::SCREEN_HEIGHT;
using AppPlatform::SCREEN_WIDTH;

constexpr uint8_t CELL_SIZE = BombermanSprites::TILE_SIZE;
constexpr uint16_t FIELD_WIDTH = AtomicBomberman::GRID_WIDTH * CELL_SIZE;
constexpr uint16_t FIELD_HEIGHT = AtomicBomberman::GRID_HEIGHT * CELL_SIZE;
constexpr uint32_t MATCH_DURATION_MS = 140000;
constexpr uint32_t BOMB_FUSE_MS = 1800;
constexpr uint32_t FLAME_DURATION_MS = 420;
constexpr uint32_t RENDER_INTERVAL_MS = 90;
constexpr uint32_t CPU_THINK_INTERVAL_MS = 180;
constexpr uint32_t CPU_BOMB_COOLDOWN_MS = 900;
constexpr uint16_t CPU_SPEED_PENALTY_MS = 70;
constexpr uint16_t SCREEN_BACKGROUND = 0x0841;
constexpr uint16_t FLOOR_COLOR = 0x18E3;
constexpr uint16_t FLOOR_ALT_COLOR = 0x2104;
constexpr uint16_t PANEL_COLOR = 0x10A2;
constexpr uint16_t ACCENT_COLOR = 0xFFE0;
constexpr uint16_t P1_SLOT_COLOR = 0x07FF;
constexpr uint16_t P2_SLOT_COLOR = 0x07E0;
constexpr uint16_t CPU_SLOT_COLOR = 0xFD20;

enum class Screen : uint8_t {
    Lobby,
    Playing,
    Results
};

struct Player {
    int8_t x = 0;
    int8_t y = 0;
    uint8_t spawnSlot = 0;
    uint32_t score = 0;
    uint32_t nextMoveAt = 0;
    uint32_t nextCpuActionAt = 0;
    uint32_t lastBombAt = 0;
    TankDirection facing = TankDirection::Up;
    Upgrades upgrades = AtomicBomberman::defaultUpgrades();
    bool alive = false;
    bool human = false;
};

struct Bomb {
    int8_t x = 0;
    int8_t y = 0;
    uint8_t owner = 0;
    uint32_t explodeAt = 0;
    bool active = false;
};

struct BonusItem {
    int8_t x = 0;
    int8_t y = 0;
    PowerupType type = PowerupType::ExtraBomb;
    bool active = false;
};

Adafruit_GFX& tft = AppPlatform::display();
Tile map[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
uint32_t flameUntil[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
uint8_t flameDirection[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
bool cpuDanger[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
Player players[AtomicBomberman::PLAYER_COUNT];
Bomb bombs[AtomicBomberman::MAX_BOMBS];
BonusItem bonuses[AtomicBomberman::MAX_BONUSES];
Screen currentScreen = Screen::Lobby;
uint8_t humanCount = 1;
uint8_t playerOneSpawn = 0;
uint8_t playerTwoSpawn = 1;
uint8_t selectedLobbyRow = 0;
int8_t winner = -1;
uint32_t matchStartedAt = 0;
uint32_t lastRenderAt = 0;
uint32_t lastLobbyMoveAt = 0;
uint32_t roundWins[AtomicBomberman::PLAYER_COUNT] = {};
uint8_t botCount = 4;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;

bool pressedEdge(int pin, bool& previousState) {
    const bool down = digitalRead(pin) == LOW;
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

bool landscape() {
    return SCREEN_WIDTH > SCREEN_HEIGHT;
}

uint16_t playerColor(uint8_t player) {
    if (humanCount == 2 || player == 0) {
        return BombermanSprites::PLAYER_COLORS[player];
    }
    const uint8_t cpuNumber = player - 1;
    const uint8_t paletteIndex = cpuNumber < 4 ? cpuNumber + 2 : 1;
    return BombermanSprites::PLAYER_COLORS[paletteIndex];
}

void printNumber(uint32_t value, uint16_t color) {
    static const uint8_t digitRows[10][7] = {
        {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
        {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
        {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
        {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E},
        {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
        {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E},
        {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E},
        {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
        {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
        {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}};
    uint8_t digits[10];
    uint8_t digitCount = 0;
    do {
        digits[digitCount++] = static_cast<uint8_t>(value % 10);
        value /= 10;
    } while (value > 0 && digitCount < sizeof(digits));

    int16_t cursorX = tft.getCursorX();
    const int16_t cursorY = tft.getCursorY();
    while (digitCount > 0) {
        const uint8_t digit = digits[--digitCount];
        for (uint8_t row = 0; row < 7; ++row) {
            for (uint8_t column = 0; column < 5; ++column) {
                if (digitRows[digit][row] & (1u << (4 - column))) {
                    tft.drawPixel(cursorX + column, cursorY + row, color);
                }
            }
        }
        cursorX += 6;
    }
}

int fieldX() {
    return (SCREEN_WIDTH - FIELD_WIDTH) / 2;
}

int fieldY() {
    return landscape() ? SCREEN_HEIGHT - FIELD_HEIGHT : (SCREEN_HEIGHT - FIELD_HEIGHT) / 2;
}

int cellPixelX(int x) {
    return fieldX() + x * CELL_SIZE;
}

int cellPixelY(int y) {
    return fieldY() + y * CELL_SIZE;
}

bool bombAt(int x, int y, int ignoredBomb = -1) {
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
        if (bombs[index].active && index != ignoredBomb && bombs[index].x == x &&
            bombs[index].y == y) {
            return true;
        }
    }
    return false;
}

int bombIndexAt(int x, int y) {
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
        if (bombs[index].active && bombs[index].x == x && bombs[index].y == y) {
            return index;
        }
    }
    return -1;
}

bool playerAt(int x, int y, uint8_t ignoredPlayer = AtomicBomberman::PLAYER_COUNT) {
    for (uint8_t index = 0; index < AtomicBomberman::PLAYER_COUNT; ++index) {
        if (players[index].alive && index != ignoredPlayer && players[index].x == x &&
            players[index].y == y) {
            return true;
        }
    }
    return false;
}

void buildDangerMap(uint32_t now, uint32_t warningWindowMs,
                    bool danger[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH]) {
    for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
            danger[y][x] = flameUntil[y][x] > now;
        }
    }
    bool blast[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
        if (!bombs[index].active || bombs[index].explodeAt > now + warningWindowMs) {
            continue;
        }
        AtomicBomberman::calculateBlast(map, bombs[index].x, bombs[index].y,
                                        players[bombs[index].owner].upgrades.blastRange,
                                        blast);
        for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
            for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
                danger[y][x] = danger[y][x] || blast[y][x];
            }
        }
    }
}

bool canWalkTo(int x, int y, uint8_t player, uint32_t now) {
    return AtomicBomberman::inBounds(x, y) && map[y][x] == Tile::Empty &&
           !bombAt(x, y) && !playerAt(x, y, player) && flameUntil[y][x] <= now;
}

bool canEscapeAfterBomb(uint8_t player, int bombX, int bombY, uint32_t now) {
    bool existingDanger[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    bool blocked[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    buildDangerMap(now, BOMB_FUSE_MS, existingDanger);
    for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
            blocked[y][x] = map[y][x] != Tile::Empty || bombAt(x, y) ||
                            playerAt(x, y, player) || existingDanger[y][x];
        }
    }
    blocked[bombY][bombX] = true;
    const uint8_t maxEscapeSteps = static_cast<uint8_t>(
        BOMB_FUSE_MS / (players[player].upgrades.speedIntervalMs +
                        (players[player].human ? 0 : CPU_SPEED_PENALTY_MS)));
    return AtomicBomberman::hasEscapeRoute(
        map, bombX, bombY, players[player].upgrades.blastRange, maxEscapeSteps,
        blocked);
}

bool plantBomb(uint8_t player, int x, int y, uint32_t now, bool cpuPlacement) {
    if (player >= AtomicBomberman::PLAYER_COUNT || !players[player].alive ||
        !AtomicBomberman::inBounds(x, y) || map[y][x] != Tile::Empty || bombAt(x, y)) {
        return false;
    }
    if (cpuPlacement && (!AtomicBomberman::cpuMayPlaceBomb(x, y) ||
                         !canEscapeAfterBomb(player, x, y, now))) {
        return false;
    }
    uint8_t ownedBombs = 0;
    int freeBomb = -1;
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
        if (bombs[index].active && bombs[index].owner == player) {
            ++ownedBombs;
        } else if (!bombs[index].active && freeBomb < 0) {
            freeBomb = index;
        }
    }
    if (ownedBombs >= players[player].upgrades.bombCapacity || freeBomb < 0) {
        return false;
    }
    bombs[freeBomb].x = static_cast<int8_t>(x);
    bombs[freeBomb].y = static_cast<int8_t>(y);
    bombs[freeBomb].owner = player;
    bombs[freeBomb].explodeAt = now +
        (players[player].upgrades.triggerFuse ? 700 : BOMB_FUSE_MS);
    bombs[freeBomb].active = true;
    players[player].lastBombAt = now;
    return true;
}

void plantBombAction(uint8_t player, uint32_t now, bool cpuPlacement) {
    const uint8_t bombCount = players[player].upgrades.lineBomb ? 3 : 1;
    int dx = 0;
    int dy = 0;
    switch (players[player].facing) {
        case TankDirection::Up: dy = -1; break;
        case TankDirection::Right: dx = 1; break;
        case TankDirection::Down: dy = 1; break;
        case TankDirection::Left: dx = -1; break;
        case TankDirection::None: break;
    }
    for (uint8_t offset = 0; offset < bombCount; ++offset) {
        const int x = players[player].x + dx * offset;
        const int y = players[player].y + dy * offset;
        if (!AtomicBomberman::inBounds(x, y) || map[y][x] != Tile::Empty ||
            bombAt(x, y) || (offset > 0 && playerAt(x, y, player)) ||
            !plantBomb(player, x, y, now, cpuPlacement)) {
            break;
        }
    }
}

void killPlayer(uint8_t victim, uint8_t owner) {
    if (victim >= AtomicBomberman::PLAYER_COUNT || !players[victim].alive) {
        return;
    }
    players[victim].alive = false;
    if (owner < AtomicBomberman::PLAYER_COUNT && owner != victim) {
        players[owner].score += AtomicBomberman::pointsForElimination();
    }
}

void maybeDropBonus(int x, int y) {
    if (random(0, 100) >= 25) {
        return;
    }
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BONUSES; ++index) {
        if (bonuses[index].active && bonuses[index].x == x && bonuses[index].y == y) {
            return;
        }
    }
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BONUSES; ++index) {
        if (!bonuses[index].active) {
            bonuses[index].x = static_cast<int8_t>(x);
            bonuses[index].y = static_cast<int8_t>(y);
            bonuses[index].type = static_cast<PowerupType>(
                random(0, AtomicBomberman::POWERUP_TYPE_COUNT));
            bonuses[index].active = true;
            return;
        }
    }
}

void detonateBomb(uint8_t bombIndex, uint32_t now) {
    const Bomb explodingBomb = bombs[bombIndex];
    Tile blastMap[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
            blastMap[y][x] = map[y][x];
        }
    }
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
        if (index != bombIndex && bombs[index].active &&
            blastMap[bombs[index].y][bombs[index].x] == Tile::Empty) {
            blastMap[bombs[index].y][bombs[index].x] = Tile::Soft;
        }
    }
    bool blast[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    AtomicBomberman::calculateBlast(blastMap, explodingBomb.x, explodingBomb.y,
                                    players[explodingBomb.owner].upgrades.blastRange,
                                    blast);
    bombs[bombIndex].active = false;

    for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
            if (!blast[y][x]) {
                continue;
            }
            flameUntil[y][x] = now + FLAME_DURATION_MS;
            flameDirection[y][x] = x == explodingBomb.x && y == explodingBomb.y
                ? 0 : (y == explodingBomb.y ? 1 : 2);
            if (map[y][x] == Tile::Soft) {
                map[y][x] = Tile::Empty;
                maybeDropBonus(x, y);
            }
            for (uint8_t linked = 0; linked < AtomicBomberman::MAX_BOMBS; ++linked) {
                if (bombs[linked].active && bombs[linked].x == x && bombs[linked].y == y) {
                    bombs[linked].explodeAt = now;
                }
            }
            for (uint8_t player = 0; player < AtomicBomberman::PLAYER_COUNT; ++player) {
                if (players[player].alive && players[player].x == x && players[player].y == y) {
                    killPlayer(player, explodingBomb.owner);
                }
            }
            for (uint8_t bonus = 0; bonus < AtomicBomberman::MAX_BONUSES; ++bonus) {
                if (bonuses[bonus].active && bonuses[bonus].x == x && bonuses[bonus].y == y) {
                    bonuses[bonus].active = false;
                }
            }
        }
    }
}

void processBombs(uint32_t now) {
    bool foundDueBomb = true;
    while (foundDueBomb) {
        foundDueBomb = false;
        for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
            if (bombs[index].active &&
                static_cast<int32_t>(now - bombs[index].explodeAt) >= 0) {
                detonateBomb(index, now);
                foundDueBomb = true;
            }
        }
    }
}

void collectBonus(uint8_t player) {
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BONUSES; ++index) {
        if (!bonuses[index].active || bonuses[index].x != players[player].x ||
            bonuses[index].y != players[player].y) {
            continue;
        }
        AtomicBomberman::applyBonus(players[player].upgrades, bonuses[index].type);
        players[player].score += AtomicBomberman::pointsForBonus();
        bonuses[index].active = false;
    }
}

bool movePlayer(uint8_t player, AtomicBomberman::TankDirection direction, uint32_t now) {
    if (!players[player].alive || direction == AtomicBomberman::TankDirection::None ||
        now < players[player].nextMoveAt) {
        return false;
    }
    int dx = 0;
    int dy = 0;
    switch (direction) {
        case AtomicBomberman::TankDirection::Up: dy = -1; break;
        case AtomicBomberman::TankDirection::Right: dx = 1; break;
        case AtomicBomberman::TankDirection::Down: dy = 1; break;
        case AtomicBomberman::TankDirection::Left: dx = -1; break;
        case AtomicBomberman::TankDirection::None: return false;
    }
    players[player].nextMoveAt = now + players[player].upgrades.speedIntervalMs +
                                 (players[player].human ? 0 : CPU_SPEED_PENALTY_MS);
    const int oldX = players[player].x;
    const int oldY = players[player].y;
    const int targetX = oldX + dx;
    const int targetY = oldY + dy;
    const int kickedBomb = bombIndexAt(targetX, targetY);
    if (kickedBomb >= 0) {
        const int bombTargetX = targetX + dx;
        const int bombTargetY = targetY + dy;
        if (!players[player].upgrades.kickBombs ||
            !AtomicBomberman::inBounds(bombTargetX, bombTargetY) ||
            map[bombTargetY][bombTargetX] != Tile::Empty ||
            bombAt(bombTargetX, bombTargetY) || playerAt(bombTargetX, bombTargetY) ||
            flameUntil[bombTargetY][bombTargetX] > now) {
            return false;
        }
        bombs[kickedBomb].x = static_cast<int8_t>(bombTargetX);
        bombs[kickedBomb].y = static_cast<int8_t>(bombTargetY);
    }
    if (!canWalkTo(targetX, targetY, player, now)) {
        return false;
    }
    players[player].x = static_cast<int8_t>(targetX);
    players[player].y = static_cast<int8_t>(targetY);
    players[player].facing = direction;
    collectBonus(player);
    if (players[player].upgrades.bombTrail) {
        plantBomb(player, oldX, oldY, now, !players[player].human);
    }
    return true;
}

bool canTraverseForCpu(int x, int y, uint8_t player, uint32_t now) {
    return AtomicBomberman::inBounds(x, y) && map[y][x] == Tile::Empty &&
           !bombAt(x, y) && !playerAt(x, y, player) &&
           flameUntil[y][x] <= now && !cpuDanger[y][x];
}

AtomicBomberman::TankDirection nextCpuDirection(uint8_t player, uint32_t now) {
    static const AtomicBomberman::TankDirection directions[4] = {
        AtomicBomberman::TankDirection::Up, AtomicBomberman::TankDirection::Right,
        AtomicBomberman::TankDirection::Down, AtomicBomberman::TankDirection::Left};
    static const int8_t dx[4] = {0, 1, 0, -1};
    static const int8_t dy[4] = {-1, 0, 1, 0};
    int targetX = -1;
    int targetY = -1;
    int targetDistance = 1000;
    for (uint8_t other = 0; other < AtomicBomberman::PLAYER_COUNT; ++other) {
        if (other == player || !players[other].alive) {
            continue;
        }
        const int distance = abs(players[player].x - players[other].x) +
                             abs(players[player].y - players[other].y);
        if (distance < targetDistance) {
            targetDistance = distance;
            targetX = players[other].x;
            targetY = players[other].y;
        }
    }

    bool visited[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH] = {};
    AtomicBomberman::TankDirection firstDirection[AtomicBomberman::GRID_HEIGHT]
                                                   [AtomicBomberman::GRID_WIDTH];
    Point queue[AtomicBomberman::GRID_WIDTH * AtomicBomberman::GRID_HEIGHT];
    uint16_t readIndex = 0;
    uint16_t writeIndex = 0;
    const int startX = players[player].x;
    const int startY = players[player].y;
    visited[startY][startX] = true;
    queue[writeIndex++] = {static_cast<int8_t>(startX), static_cast<int8_t>(startY)};

    while (readIndex < writeIndex && targetX >= 0) {
        const Point current = queue[readIndex++];
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int x = current.x + dx[direction];
            const int y = current.y + dy[direction];
            if (!AtomicBomberman::inBounds(x, y) || visited[y][x]) {
                continue;
            }
            if (x == targetX && y == targetY) {
                if (current.x == startX && current.y == startY) {
                    return directions[direction];
                }
                return firstDirection[current.y][current.x];
            }
            if (!canTraverseForCpu(x, y, player, now)) {
                continue;
            }
            visited[y][x] = true;
            firstDirection[y][x] = current.x == startX && current.y == startY
                ? directions[direction] : firstDirection[current.y][current.x];
            queue[writeIndex++] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
        }
    }

    uint8_t safeDirections[4];
    uint8_t safeCount = 0;
    for (uint8_t direction = 0; direction < 4; ++direction) {
        if (canTraverseForCpu(startX + dx[direction], startY + dy[direction], player, now)) {
            safeDirections[safeCount++] = direction;
        }
    }
    if (safeCount == 0) {
        return AtomicBomberman::TankDirection::None;
    }
    return directions[safeDirections[random(0, safeCount)]];
}

bool targetIsInsideBlast(uint8_t player, int x, int y) {
    bool blast[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    AtomicBomberman::calculateBlast(map, x, y, players[player].upgrades.blastRange, blast);
    for (uint8_t other = 0; other < AtomicBomberman::PLAYER_COUNT; ++other) {
        if (other != player && players[other].alive &&
            blast[players[other].y][players[other].x]) {
            return true;
        }
    }
    return false;
}

bool blastCanBreakSoftBlock(uint8_t player, int x, int y) {
    bool blast[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    AtomicBomberman::calculateBlast(map, x, y, players[player].upgrades.blastRange, blast);
    for (uint8_t row = 0; row < AtomicBomberman::GRID_HEIGHT; ++row) {
        for (uint8_t column = 0; column < AtomicBomberman::GRID_WIDTH; ++column) {
            if (blast[row][column] && map[row][column] == Tile::Soft) {
                return true;
            }
        }
    }
    return false;
}

void updateCpu(uint8_t player, uint32_t now) {
    if (!players[player].alive || now < players[player].nextCpuActionAt) {
        return;
    }
    players[player].nextCpuActionAt = now + CPU_THINK_INTERVAL_MS;
    if (now >= players[player].nextMoveAt) {
        movePlayer(player, nextCpuDirection(player, now), now);
    }
    if (now - players[player].lastBombAt < CPU_BOMB_COOLDOWN_MS ||
        bombAt(players[player].x, players[player].y)) {
        return;
    }
    if (targetIsInsideBlast(player, players[player].x, players[player].y) ||
        blastCanBreakSoftBlock(player, players[player].x, players[player].y)) {
        plantBombAction(player, now, true);
    }
}

void updatePlayers(uint32_t now, bool fire1, bool fire2) {
    buildDangerMap(now, 900, cpuDanger);
    for (uint8_t player = 0; player < AtomicBomberman::PLAYER_COUNT; ++player) {
        if (!players[player].alive) {
            continue;
        }
        if (!players[player].human) {
            updateCpu(player, now);
            continue;
        }
        const uint8_t joystick = player;
        const AtomicBomberman::TankDirection direction = AppPlatform::readDirection(joystick);
        movePlayer(player, direction, now);
        const bool firePressed = player == 0 ? fire1 : fire2;
        if (firePressed) {
            plantBombAction(player, now, false);
        }
    }
}

uint8_t livingPlayers() {
    uint8_t alive = 0;
    for (uint8_t player = 0; player < AtomicBomberman::PLAYER_COUNT; ++player) {
        if (players[player].alive) {
            ++alive;
        }
    }
    return alive;
}

void drawLobbyMap(int x, int y) {
    constexpr int chartWidth = 115;
    constexpr int chartHeight = 95;
    tft.fillRoundRect(x, y, chartWidth, chartHeight, 5, PANEL_COLOR);
    tft.drawRoundRect(x, y, chartWidth, chartHeight, 5, 0x5AEB);

    uint8_t cpuSlotsRemaining = botCount;
    for (uint8_t spawn = 0; spawn < AtomicBomberman::PLAYER_COUNT; ++spawn) {
        const Point point = AtomicBomberman::SPAWN_POINTS[spawn];
        bool active = true;
        uint16_t color = CPU_SLOT_COLOR;
        if (spawn == playerOneSpawn) {
            color = P1_SLOT_COLOR;
        } else if (humanCount == 2 && spawn == playerTwoSpawn) {
            color = P2_SLOT_COLOR;
        } else if (cpuSlotsRemaining > 0) {
            --cpuSlotsRemaining;
        } else {
            active = false;
        }

        const int markerX = x + 9 +
            point.x * (chartWidth - 18) / (AtomicBomberman::GRID_WIDTH - 1) - 9;
        const int markerY = y + 9 +
            point.y * (chartHeight - 18) / (AtomicBomberman::GRID_HEIGHT - 1) - 9;
        if (active) {
            tft.fillRoundRect(markerX, markerY, 18, 18, 2, color);
            tft.drawRoundRect(markerX, markerY, 18, 18, 2, 0xFFFF);
        } else {
            tft.drawRoundRect(markerX, markerY, 18, 18, 2, 0x5AEB);
        }
        tft.setTextSize(1);
        tft.setTextColor(active ? SCREEN_BACKGROUND : 0xBDF7);
        tft.setCursor(markerX + 6, markerY + 5);
        printNumber(spawn + 1, active ? SCREEN_BACKGROUND : 0xBDF7);
    }
}

void drawLobbyLegendItem(int x, int y, uint16_t color, const char* label) {
    tft.fillRect(x, y + 1, 7, 7, color);
    tft.drawRect(x, y + 1, 7, 7, 0xFFFF);
    tft.setTextColor(0xFFFF);
    tft.setCursor(x + 10, y);
    tft.print(label);
}

void drawLobby() {
    tft.fillScreen(SCREEN_BACKGROUND);
    tft.fillRect(0, 0, SCREEN_WIDTH, 3, ACCENT_COLOR);
    tft.setTextColor(ACCENT_COLOR);
    tft.setTextSize(2);
    tft.setCursor(12, 8);
    tft.print("ATOMIC BOMBERMAN");
    tft.setTextColor(0xBDF7);
    tft.setTextSize(1);
    tft.setCursor(13, 30);
    tft.print("LAST BOMBER STANDING WINS");

    const int chartX = landscape() ? SCREEN_WIDTH - 120 : (SCREEN_WIDTH - 115) / 2;
    const int chartY = landscape() ? 49 : 44;
    drawLobbyMap(chartX, chartY);
    const int legendY = chartY + 98;
    tft.setTextSize(1);
    drawLobbyLegendItem(chartX + 3, legendY, P1_SLOT_COLOR, "P1");
    drawLobbyLegendItem(chartX + 39, legendY, P2_SLOT_COLOR, "P2");
    drawLobbyLegendItem(chartX + 75, legendY, CPU_SLOT_COLOR, "CPU");

    const int optionsX = 12;
    const int firstOptionY = landscape() ? 57 : 161;
    const int rowGap = landscape() ? 21 : 23;
    const uint8_t rowCount = humanCount == 2 ? 5 : 4;
    for (uint8_t row = 0; row < rowCount; ++row) {
        const int y = firstOptionY + row * rowGap;
        const bool selected = row == selectedLobbyRow;
        if (selected) {
            tft.fillRoundRect(optionsX - 4, y - 3,
                              landscape() ? chartX - optionsX - 12 : SCREEN_WIDTH - 20,
                              20, 3, P1_SLOT_COLOR);
            tft.drawRoundRect(optionsX - 4, y - 3,
                              landscape() ? chartX - optionsX - 12 : SCREEN_WIDTH - 20,
                              20, 3, ACCENT_COLOR);
        }
        const uint16_t textColor = selected ? SCREEN_BACKGROUND : 0xBDF7;
        tft.setTextColor(textColor);
        tft.setTextSize(1);
        tft.setCursor(optionsX, y);
        if (row == 0) {
            tft.print("HUMAN PLAYERS: ");
            printNumber(humanCount, textColor);
        } else if (row == 1) {
            tft.print("BOTS: ");
            printNumber(botCount, textColor);
        } else if (row == 2) {
            tft.print("P1 START: SPAWN ");
            printNumber(playerOneSpawn + 1, textColor);
        } else if (row == 3 && humanCount == 2) {
            tft.print("P2 START: SPAWN ");
            printNumber(playerTwoSpawn + 1, textColor);
        } else {
            tft.print("START MATCH");
        }
    }

    tft.setTextColor(0x7BEF);
    tft.setTextSize(1);
    if (landscape()) {
        tft.setCursor(12, SCREEN_HEIGHT - 21);
        tft.print("UP/DOWN SELECT  LEFT/RIGHT CHANGE  FIRE START");
    } else {
        tft.setCursor(12, SCREEN_HEIGHT - 38);
        tft.print("UP/DOWN SELECT  LEFT/RIGHT CHANGE");
        tft.setCursor(12, SCREEN_HEIGHT - 24);
        tft.print("START/FIRE: BEGIN MATCH");
    }
    AppPlatform::present();
}

void startMatch(uint32_t now) {
    botCount = AtomicBomberman::normalizeBotCount(humanCount, botCount);
    memset(players, 0, sizeof(players));
    memset(bombs, 0, sizeof(bombs));
    memset(bonuses, 0, sizeof(bonuses));
    memset(flameUntil, 0, sizeof(flameUntil));
    memset(flameDirection, 0, sizeof(flameDirection));
    AtomicBomberman::generateMap(map, static_cast<uint32_t>(random(1, 0x7FFFFFFF)));
    bool usedSpawn[AtomicBomberman::PLAYER_COUNT] = {};
    for (uint8_t player = 0; player < humanCount; ++player) {
        const uint8_t spawn = player == 0 ? playerOneSpawn : playerTwoSpawn;
        players[player].spawnSlot = spawn;
        players[player].x = AtomicBomberman::SPAWN_POINTS[spawn].x;
        players[player].y = AtomicBomberman::SPAWN_POINTS[spawn].y;
        players[player].alive = true;
        players[player].human = true;
        players[player].upgrades = AtomicBomberman::defaultUpgrades();
        players[player].nextMoveAt = now;
        usedSpawn[spawn] = true;
    }
    uint8_t nextCpu = humanCount;
    uint8_t cpusPlaced = 0;
    for (uint8_t spawn = 0; spawn < AtomicBomberman::PLAYER_COUNT; ++spawn) {
        if (usedSpawn[spawn] || cpusPlaced >= botCount) {
            continue;
        }
        players[nextCpu].spawnSlot = spawn;
        players[nextCpu].x = AtomicBomberman::SPAWN_POINTS[spawn].x;
        players[nextCpu].y = AtomicBomberman::SPAWN_POINTS[spawn].y;
        players[nextCpu].alive = true;
        players[nextCpu].human = false;
        players[nextCpu].upgrades = AtomicBomberman::defaultUpgrades();
        players[nextCpu].nextMoveAt = now;
        players[nextCpu].nextCpuActionAt = now + random(100, 500);
        ++nextCpu;
        ++cpusPlaced;
    }
    winner = -1;
    matchStartedAt = now;
    lastRenderAt = 0;
    currentScreen = Screen::Playing;
}

void drawSprite(int x, int y, const uint8_t sprite[200],
                uint16_t dynamicColor = BombermanSprites::PALETTE[15]) {
    for (uint8_t row = 0; row < BombermanSprites::TILE_SIZE; ++row) {
        for (uint8_t column = 0; column < BombermanSprites::TILE_SIZE; ++column) {
            const uint8_t packed = sprite[row * (BombermanSprites::TILE_SIZE / 2) +
                                          column / 2];
            const uint8_t colorIndex = (column & 1u) == 0
                ? packed >> 4 : packed & 0x0F;
            if (colorIndex == BombermanSprites::TRANSPARENT_IDX) {
                continue;
            }
            const uint16_t color = colorIndex == 15
                ? dynamicColor : BombermanSprites::PALETTE[colorIndex];
            tft.drawPixel(x + column, y + row, color);
        }
    }
}

void drawBlastCell(uint8_t x, uint8_t y) {
    const int px = cellPixelX(x);
    const int py = cellPixelY(y);
    if (flameDirection[y][x] == 0) {
        drawSprite(px, py, BombermanSprites::SPR_EXPLOSION_CENTER);
    } else if (flameDirection[y][x] == 1) {
        tft.fillRect(px, py + 4, CELL_SIZE, 12, BombermanSprites::PALETTE[9]);
        tft.fillRect(px + 1, py + 6, CELL_SIZE - 2, 8,
                     BombermanSprites::PALETTE[10]);
        tft.fillRect(px + 4, py + 9, CELL_SIZE - 8, 2,
                     BombermanSprites::PALETTE[11]);
    } else {
        tft.fillRect(px + 4, py, 12, CELL_SIZE, BombermanSprites::PALETTE[9]);
        tft.fillRect(px + 6, py + 1, 8, CELL_SIZE - 2,
                     BombermanSprites::PALETTE[10]);
        tft.fillRect(px + 9, py + 4, 2, CELL_SIZE - 8,
                     BombermanSprites::PALETTE[11]);
    }
}

void drawCell(uint8_t x, uint8_t y, uint32_t now) {
    const int px = cellPixelX(x);
    const int py = cellPixelY(y);
    if (flameUntil[y][x] > now) {
        drawBlastCell(x, y);
    } else if (map[y][x] == Tile::Hard) {
        drawSprite(px, py, BombermanSprites::SPR_WALL);
    } else if (map[y][x] == Tile::Soft) {
        drawSprite(px, py, BombermanSprites::SPR_CRATE);
    } else {
        tft.fillRect(px, py, CELL_SIZE, CELL_SIZE,
                     ((x + y) & 1u) ? FLOOR_COLOR : FLOOR_ALT_COLOR);
        tft.drawRect(px, py, CELL_SIZE, CELL_SIZE, 0x2945);
    }
}

void drawPowerup(int x, int y, PowerupType type) {
    const bool skull = type == PowerupType::Skull;
    const uint16_t background = skull ? 0x780F : 0x03EF;
    tft.fillRect(x + 1, y + 1, 18, 18, background);
    tft.drawRect(x + 1, y + 1, 18, 18, 0xF800);
    switch (type) {
        case PowerupType::ExtraBomb:
            tft.fillCircle(x + 10, y + 11, 4, 0x0000);
            tft.drawPixel(x + 8, y + 9, 0xFFFF);
            tft.drawLine(x + 10, y + 7, x + 13, y + 4, 0xFFE0);
            break;
        case PowerupType::ExtraRange:
            tft.fillTriangle(x + 10, y + 3, x + 4, y + 15, x + 16, y + 15,
                             0xF800);
            tft.fillTriangle(x + 10, y + 7, x + 7, y + 14, x + 13, y + 14,
                             0xFD20);
            tft.fillRect(x + 9, y + 12, 3, 4, 0xFFE0);
            break;
        case PowerupType::Speed:
            tft.fillRoundRect(x + 3, y + 8, 13, 6, 2, 0x001F);
            tft.fillRect(x + 11, y + 6, 5, 5, 0x001F);
            tft.fillCircle(x + 6, y + 15, 2, 0xFFE0);
            tft.fillCircle(x + 13, y + 15, 2, 0xFFE0);
            break;
        case PowerupType::Kick:
            tft.fillCircle(x + 7, y + 9, 4, 0x0000);
            tft.drawLine(x + 8, y + 5, x + 11, y + 3, 0xFFE0);
            tft.fillRoundRect(x + 9, y + 11, 7, 4, 1, 0xA280);
            tft.fillRect(x + 13, y + 10, 4, 3, 0xD462);
            break;
        case PowerupType::LineBomb:
            tft.fillCircle(x + 5, y + 13, 2, 0x0000);
            tft.fillCircle(x + 9, y + 9, 2, 0x0000);
            tft.fillCircle(x + 13, y + 5, 2, 0x0000);
            tft.drawLine(x + 5, y + 10, x + 7, y + 8, 0xFFE0);
            tft.drawLine(x + 9, y + 6, x + 11, y + 4, 0xFFE0);
            break;
        case PowerupType::Trigger:
            tft.fillCircle(x + 9, y + 10, 5, 0xF800);
            tft.fillCircle(x + 8, y + 8, 1, 0xFFFF);
            tft.drawLine(x + 10, y + 5, x + 14, y + 3, 0xFFE0);
            tft.fillCircle(x + 15, y + 3, 2, 0xFFE0);
            break;
        case PowerupType::Skull:
            tft.fillCircle(x + 10, y + 9, 6, 0x8410);
            tft.fillRect(x + 6, y + 12, 8, 4, 0x8410);
            tft.fillCircle(x + 8, y + 9, 2, 0x0000);
            tft.fillCircle(x + 12, y + 9, 2, 0x0000);
            tft.fillRect(x + 9, y + 14, 2, 2, 0xFFFF);
            break;
        case PowerupType::BombTrail:
            tft.fillCircle(x + 12, y + 10, 4, 0x0000);
            tft.drawPixel(x + 10, y + 8, 0xFFFF);
            tft.fillRect(x + 4, y + 12, 3, 3, 0xBDF7);
            tft.fillRect(x + 2, y + 14, 2, 2, 0x7BEF);
            break;
    }
}

void drawBonus(const BonusItem& bonus) {
    drawPowerup(cellPixelX(bonus.x), cellPixelY(bonus.y), bonus.type);
}

void drawBomb(const Bomb& bomb) {
    drawSprite(cellPixelX(bomb.x), cellPixelY(bomb.y), BombermanSprites::SPR_BOMB);
}

void drawPlayer(uint8_t index) {
    const Player& player = players[index];
    if (!player.alive) {
        return;
    }
    drawSprite(cellPixelX(player.x), cellPixelY(player.y),
               BombermanSprites::SPR_PLAYER, playerColor(index));
}

void drawGame(uint32_t now) {
    tft.fillScreen(SCREEN_BACKGROUND);
    for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
            drawCell(x, y, now);
        }
    }
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BONUSES; ++index) {
        if (bonuses[index].active) {
            drawBonus(bonuses[index]);
        }
    }
    for (uint8_t index = 0; index < AtomicBomberman::MAX_BOMBS; ++index) {
        if (bombs[index].active) {
            drawBomb(bombs[index]);
        }
    }
    for (uint8_t index = 0; index < AtomicBomberman::PLAYER_COUNT; ++index) {
        drawPlayer(index);
    }

    const uint32_t elapsed = now - matchStartedAt;
    const uint32_t remainingSeconds = elapsed >= MATCH_DURATION_MS
        ? 0 : (MATCH_DURATION_MS - elapsed + 999) / 1000;
    tft.setTextColor(ACCENT_COLOR);
    tft.setTextSize(1);
    tft.setCursor((SCREEN_WIDTH - 54) / 2, 4);
    tft.print("TIME ");
    tft.print(remainingSeconds / 60);
    tft.print(":");
    if (remainingSeconds % 60 < 10) {
        tft.print("0");
    }
    tft.print(remainingSeconds % 60);
    tft.setTextColor(0xBDF7);
    tft.setCursor(12, 4);
    tft.print("ALIVE ");
    tft.print(livingPlayers());
    AppPlatform::present();
}

void drawParticipantScore(uint8_t player, int x, int y, int cardWidth,
                         bool champion) {
    constexpr int cardHeight = 42;
    tft.fillRoundRect(x, y, cardWidth, cardHeight, 4, PANEL_COLOR);
    tft.drawRoundRect(x, y, cardWidth, cardHeight, 4,
                      champion ? ACCENT_COLOR : 0x5AEB);
    tft.setTextColor(playerColor(player));
    tft.setTextSize(1);
    tft.setCursor(x + 5, y + 4);
    if (players[player].human) {
        tft.print(player == 0 ? "PLAYER 1" : "PLAYER 2");
    } else {
        tft.print("CPU ");
        printNumber(player - humanCount + 1, playerColor(player));
    }
    tft.setCursor(x + cardWidth - 32, y + 4);
    if (winner == static_cast<int8_t>(player)) {
        tft.setTextColor(ILI9341_GREEN);
        tft.print("WIN");
    } else if (!players[player].alive) {
        tft.setTextColor(ILI9341_RED);
        tft.print("OUT");
    } else {
        tft.setTextColor(ILI9341_CYAN);
        tft.print("LIVE");
    }

    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(x + 5, y + 16);
    tft.print("SCORE ");
    printNumber(players[player].score, ILI9341_WHITE);
    tft.setCursor(x + 5, y + 28);
    tft.print("WINS: ");
    printNumber(roundWins[player], ILI9341_WHITE);
}

void drawResults() {
    tft.fillScreen(SCREEN_BACKGROUND);
    tft.setTextColor(ACCENT_COLOR);
    tft.setTextSize(2);
    tft.setCursor((SCREEN_WIDTH - 156) / 2, 7);
    tft.print("MATCH RESULTS");
    tft.setTextSize(1);
    tft.setTextColor(winner >= 0 ? ILI9341_GREEN : ILI9341_CYAN);
    tft.setCursor(12, 30);
    if (winner >= 0) {
        if (players[winner].human) {
            tft.print(winner == 0 ? "WINNER: PLAYER 1" : "WINNER: PLAYER 2");
        } else {
            tft.print("WINNER: CPU ");
            tft.print(winner - humanCount + 1);
        }
    } else {
        tft.print("TIME UP / DRAW - SCORES BELOW");
    }

    const int top = landscape() ? 49 : 54;
    const int rowHeight = landscape() ? 47 : 43;
    const int cardWidth = (SCREEN_WIDTH - 24) / 2;
    const uint8_t columns = 2;
    for (uint8_t player = 0; player < humanCount + botCount; ++player) {
        const int column = player % columns;
        const int row = player / columns;
        const int x = 8 + column * (cardWidth + 8);
        drawParticipantScore(player, x, top + row * rowHeight, cardWidth,
                             winner == static_cast<int8_t>(player));
    }
    tft.setTextColor(0xBDF7);
    tft.setCursor((SCREEN_WIDTH - 138) / 2, SCREEN_HEIGHT - 16);
    tft.print("START/FIRE: NEXT ROUND");
    AppPlatform::present();
}

void finishMatch(uint32_t now) {
    bool alive[AtomicBomberman::PLAYER_COUNT];
    for (uint8_t player = 0; player < AtomicBomberman::PLAYER_COUNT; ++player) {
        alive[player] = players[player].alive;
    }
    winner = AtomicBomberman::lastPlayerStanding(alive);
    if (winner >= 0) {
        AtomicBomberman::awardRoundWin(players[winner].score, roundWins[winner]);
    }
    currentScreen = Screen::Results;
    lastRenderAt = now;
    drawResults();
}

void updateLobby(uint32_t now, AtomicBomberman::TankDirection direction,
                 bool confirm) {
    if (direction != AtomicBomberman::TankDirection::None &&
        now - lastLobbyMoveAt >= 180) {
        lastLobbyMoveAt = now;
        const uint8_t lastRow = humanCount == 2 ? 4 : 3;
        if (direction == AtomicBomberman::TankDirection::Up) {
            selectedLobbyRow = selectedLobbyRow == 0
                ? lastRow : selectedLobbyRow - 1;
        } else if (direction == AtomicBomberman::TankDirection::Down) {
            selectedLobbyRow = selectedLobbyRow >= lastRow ? 0 : selectedLobbyRow + 1;
        } else if (direction == AtomicBomberman::TankDirection::Left ||
                   direction == AtomicBomberman::TankDirection::Right) {
            const int8_t delta = direction == AtomicBomberman::TankDirection::Right ? 1 : -1;
            if (selectedLobbyRow == 0) {
                humanCount = humanCount == 1 ? 2 : 1;
                botCount = AtomicBomberman::normalizeBotCount(humanCount, botCount);
                if (selectedLobbyRow > (humanCount == 2 ? 4 : 3)) {
                    selectedLobbyRow = humanCount == 2 ? 4 : 3;
                }
            } else if (selectedLobbyRow == 1) {
                botCount = AtomicBomberman::adjustBotCount(humanCount, botCount, delta);
            } else if (selectedLobbyRow == 2) {
                playerOneSpawn = AtomicBomberman::adjustSpawnSlot(
                    playerOneSpawn, delta, humanCount == 2 ? playerTwoSpawn : 0xFF);
            } else if (selectedLobbyRow == 3 && humanCount == 2) {
                playerTwoSpawn = AtomicBomberman::adjustSpawnSlot(
                    playerTwoSpawn, delta, playerOneSpawn);
            }
        }
        drawLobby();
    }
    if (confirm) {
        startMatch(now);
    }
}

}  // namespace

void begin() {
    humanCount = 1;
    botCount = 4;
    playerOneSpawn = 0;
    playerTwoSpawn = 1;
    selectedLobbyRow = 0;
    memset(roundWins, 0, sizeof(roundWins));
    currentScreen = Screen::Lobby;
    previousStart = digitalRead(PIN_START) == LOW;
    previousFire1 = digitalRead(PIN_FIRE1) == LOW;
    previousFire2 = digitalRead(PIN_FIRE2) == LOW;
    lastLobbyMoveAt = millis();
    drawLobby();
}

bool update() {
    const uint32_t now = millis();
    const bool startPressed = pressedEdge(PIN_START, previousStart);
    const bool fire1Pressed = pressedEdge(PIN_FIRE1, previousFire1);
    const bool fire2Pressed = pressedEdge(PIN_FIRE2, previousFire2);
    if (!AppPlatform::controlsReady()) {
        return false;
    }

    if (currentScreen == Screen::Lobby) {
        updateLobby(now, AppPlatform::readDirection(0),
                    startPressed || fire1Pressed || fire2Pressed);
        return false;
    }
    if (currentScreen == Screen::Results) {
        if (startPressed || fire1Pressed || fire2Pressed) {
            startMatch(now);
        }
        return false;
    }

    processBombs(now);
    if (livingPlayers() > 1 && now - matchStartedAt < MATCH_DURATION_MS) {
        updatePlayers(now, fire1Pressed, fire2Pressed);
        processBombs(now);
    }
    if (livingPlayers() <= 1 || now - matchStartedAt >= MATCH_DURATION_MS) {
        finishMatch(now);
        return false;
    }
    if (now - lastRenderAt >= RENDER_INTERVAL_MS) {
        lastRenderAt = now;
        drawGame(now);
    }
    return false;
}

}  // namespace AtomicBombermanGame