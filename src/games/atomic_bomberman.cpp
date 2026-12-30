#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "../app_platform.h"
#include "atomic_bomberman.h"
#include "bomberman_logic.h"

namespace AtomicBombermanGame {
namespace {

using AtomicBomberman::Bonus;
using AtomicBomberman::Point;
using AtomicBomberman::Tile;
using AtomicBomberman::Upgrades;
using AppPlatform::PIN_FIRE1;
using AppPlatform::PIN_FIRE2;
using AppPlatform::PIN_START;
using AppPlatform::SCREEN_HEIGHT;
using AppPlatform::SCREEN_WIDTH;

constexpr uint8_t CELL_SIZE = 20;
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
constexpr uint16_t SOFT_COLOR = 0xB965;
constexpr uint16_t SOFT_LIGHT_COLOR = 0xE2A6;
constexpr uint16_t HARD_COLOR = 0x7BEF;
constexpr uint16_t HARD_DARK_COLOR = 0x4208;
constexpr uint16_t PANEL_COLOR = 0x10A2;
constexpr uint16_t ACCENT_COLOR = 0xFFE0;
constexpr uint16_t PLAYER_COLORS[AtomicBomberman::PLAYER_COUNT] = {
    ILI9341_GREEN, ILI9341_CYAN, ILI9341_RED,
    ILI9341_MAGENTA, ILI9341_ORANGE, ILI9341_YELLOW};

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
    Bonus type = Bonus::ExtraBomb;
    bool active = false;
};

Adafruit_GFX& tft = AppPlatform::display();
Tile map[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
uint32_t flameUntil[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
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
    bool ownBlast[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    bool existingDanger[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    AtomicBomberman::calculateBlast(map, bombX, bombY,
                                    players[player].upgrades.blastRange, ownBlast);
    buildDangerMap(now, BOMB_FUSE_MS, existingDanger);
    bool visited[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH] = {};
    Point queue[AtomicBomberman::GRID_WIDTH * AtomicBomberman::GRID_HEIGHT];
    uint8_t distance[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH] = {};
    uint16_t readIndex = 0;
    uint16_t writeIndex = 0;
    const int8_t dx[4] = {-1, 1, 0, 0};
    const int8_t dy[4] = {0, 0, -1, 1};

    for (uint8_t direction = 0; direction < 4; ++direction) {
        const int x = bombX + dx[direction];
        const int y = bombY + dy[direction];
        if (!AtomicBomberman::inBounds(x, y) || map[y][x] != Tile::Empty ||
            bombAt(x, y) || playerAt(x, y, player) || flameUntil[y][x] > now) {
            continue;
        }
        visited[y][x] = true;
        distance[y][x] = 1;
        queue[writeIndex++] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
    }

    const uint8_t maxEscapeSteps = static_cast<uint8_t>(
        BOMB_FUSE_MS / (players[player].upgrades.speedIntervalMs +
                        (players[player].human ? 0 : CPU_SPEED_PENALTY_MS)));
    while (readIndex < writeIndex) {
        const Point current = queue[readIndex++];
        if (!ownBlast[current.y][current.x] &&
            !existingDanger[current.y][current.x]) {
            return true;
        }
        if (distance[current.y][current.x] >= maxEscapeSteps) {
            continue;
        }
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int x = current.x + dx[direction];
            const int y = current.y + dy[direction];
            if (!AtomicBomberman::inBounds(x, y) || visited[y][x] ||
                map[y][x] != Tile::Empty || bombAt(x, y) ||
                playerAt(x, y, player) || flameUntil[y][x] > now) {
                continue;
            }
            visited[y][x] = true;
            distance[y][x] = distance[current.y][current.x] + 1;
            queue[writeIndex++] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
        }
    }
    return false;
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
    bombs[freeBomb].explodeAt = now + BOMB_FUSE_MS;
    bombs[freeBomb].active = true;
    players[player].lastBombAt = now;
    return true;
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
            bonuses[index].type = static_cast<Bonus>(random(0, 4));
            bonuses[index].active = true;
            return;
        }
    }
}

void detonateBomb(uint8_t bombIndex, uint32_t now) {
    const Bomb explodingBomb = bombs[bombIndex];
    bool blast[AtomicBomberman::GRID_HEIGHT][AtomicBomberman::GRID_WIDTH];
    AtomicBomberman::calculateBlast(map, explodingBomb.x, explodingBomb.y,
                                    players[explodingBomb.owner].upgrades.blastRange,
                                    blast);
    bombs[bombIndex].active = false;

    for (uint8_t y = 0; y < AtomicBomberman::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < AtomicBomberman::GRID_WIDTH; ++x) {
            if (!blast[y][x]) {
                continue;
            }
            flameUntil[y][x] = now + FLAME_DURATION_MS;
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
            if (bombs[index].active && bombs[index].explodeAt <= now) {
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
    if (!canWalkTo(targetX, targetY, player, now)) {
        return false;
    }
    players[player].x = static_cast<int8_t>(targetX);
    players[player].y = static_cast<int8_t>(targetY);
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
        plantBomb(player, players[player].x, players[player].y, now, true);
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
            plantBomb(player, players[player].x, players[player].y, now, false);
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
    constexpr int chartCell = 7;
    tft.fillRoundRect(x - 5, y - 5, chartCell * AtomicBomberman::GRID_WIDTH + 10,
                      chartCell * AtomicBomberman::GRID_HEIGHT + 10, 4, PANEL_COLOR);
    tft.drawRoundRect(x - 5, y - 5, chartCell * AtomicBomberman::GRID_WIDTH + 10,
                      chartCell * AtomicBomberman::GRID_HEIGHT + 10, 4, 0x4208);
    for (uint8_t spawn = 0; spawn < AtomicBomberman::PLAYER_COUNT; ++spawn) {
        const Point point = AtomicBomberman::SPAWN_POINTS[spawn];
        uint16_t color = 0x7BEF;
        if (spawn == playerOneSpawn) {
            color = ILI9341_GREEN;
        } else if (humanCount == 2 && spawn == playerTwoSpawn) {
            color = ILI9341_CYAN;
        }
        const int markerX = x + point.x * chartCell + chartCell / 2;
        const int markerY = y + point.y * chartCell + chartCell / 2;
        tft.fillCircle(markerX, markerY, 3, color);
        tft.setTextSize(1);
        tft.setTextColor(ILI9341_WHITE);
        tft.setCursor(markerX - 2, markerY - 3);
        tft.print(spawn + 1);
    }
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

    const int chartX = landscape() ? SCREEN_WIDTH - 93 : (SCREEN_WIDTH - 77) / 2;
    const int chartY = landscape() ? 63 : 44;
    drawLobbyMap(chartX, chartY);

    const int optionsX = 12;
    const int firstOptionY = landscape() ? 68 : 132;
    const int rowGap = 25;
    const uint8_t rowCount = humanCount == 2 ? 4 : 3;
    for (uint8_t row = 0; row < rowCount; ++row) {
        const int y = firstOptionY + row * rowGap;
        const bool selected = row == selectedLobbyRow;
        if (selected) {
            tft.fillRoundRect(optionsX - 4, y - 3,
                              landscape() ? SCREEN_WIDTH - 119 : SCREEN_WIDTH - 20,
                              20, 3, 0x2125);
        }
        tft.setTextColor(selected ? ACCENT_COLOR : 0xBDF7);
        tft.setTextSize(1);
        tft.setCursor(optionsX, y);
        if (row == 0) {
            tft.print("HUMAN PLAYERS: ");
            tft.print(humanCount);
        } else if (row == 1) {
            tft.print("P1 START: SPAWN ");
            tft.print(playerOneSpawn + 1);
        } else if (row == 2 && humanCount == 2) {
            tft.print("P2 START: SPAWN ");
            tft.print(playerTwoSpawn + 1);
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
        tft.print("P1/P2 FIRE = BOMB  CPU FILLS REST");
    }
    AppPlatform::present();
}

void startMatch(uint32_t now) {
    memset(players, 0, sizeof(players));
    memset(bombs, 0, sizeof(bombs));
    memset(bonuses, 0, sizeof(bonuses));
    memset(flameUntil, 0, sizeof(flameUntil));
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
    for (uint8_t spawn = 0; spawn < AtomicBomberman::PLAYER_COUNT; ++spawn) {
        if (usedSpawn[spawn]) {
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
    }
    winner = -1;
    matchStartedAt = now;
    lastRenderAt = 0;
    currentScreen = Screen::Playing;
}

void drawCell(uint8_t x, uint8_t y, uint32_t now) {
    const int px = cellPixelX(x);
    const int py = cellPixelY(y);
    if (flameUntil[y][x] > now) {
        const uint16_t flameColor = ((now / 70) & 1u) ? ILI9341_YELLOW : ILI9341_ORANGE;
        tft.fillRect(px, py, CELL_SIZE, CELL_SIZE, flameColor);
        tft.fillRect(px + 5, py + 4, CELL_SIZE - 10, CELL_SIZE - 8, ILI9341_RED);
        return;
    }
    if (map[y][x] == Tile::Hard) {
        tft.fillRect(px, py, CELL_SIZE, CELL_SIZE, HARD_COLOR);
        tft.drawRect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, HARD_DARK_COLOR);
        tft.drawFastHLine(px + 2, py + 6, CELL_SIZE - 4, 0xBDF7);
        tft.drawFastHLine(px + 2, py + 13, CELL_SIZE - 4, HARD_DARK_COLOR);
    } else if (map[y][x] == Tile::Soft) {
        tft.fillRect(px, py, CELL_SIZE, CELL_SIZE, SOFT_COLOR);
        tft.drawRect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, SOFT_LIGHT_COLOR);
        tft.drawFastHLine(px + 2, py + 9, CELL_SIZE - 4, SOFT_LIGHT_COLOR);
        tft.drawFastVLine(px + 9, py + 2, 7, SOFT_LIGHT_COLOR);
        tft.drawFastVLine(px + 14, py + 10, 7, SOFT_LIGHT_COLOR);
    } else {
        tft.fillRect(px, py, CELL_SIZE, CELL_SIZE,
                     ((x + y) & 1u) ? FLOOR_COLOR : FLOOR_ALT_COLOR);
        tft.drawRect(px, py, CELL_SIZE, CELL_SIZE, 0x2945);
    }
}

void drawBonus(const BonusItem& bonus) {
    const int x = cellPixelX(bonus.x);
    const int y = cellPixelY(bonus.y);
    tft.fillRoundRect(x + 3, y + 3, CELL_SIZE - 6, CELL_SIZE - 6, 4,
                      ILI9341_YELLOW);
    tft.setTextColor(ILI9341_BLACK);
    tft.setTextSize(1);
    tft.setCursor(x + 8, y + 7);
    switch (bonus.type) {
        case Bonus::ExtraBomb: tft.print("B"); break;
        case Bonus::ExtraRange: tft.print("R"); break;
        case Bonus::Speed: tft.print("S"); break;
        case Bonus::BombTrail: tft.print("T"); break;
    }
}

void drawBomb(const Bomb& bomb, uint32_t now) {
    const int x = cellPixelX(bomb.x) + CELL_SIZE / 2;
    const int y = cellPixelY(bomb.y) + CELL_SIZE / 2;
    const uint16_t color = ((now / 130) & 1u) ? ILI9341_RED : ILI9341_BLACK;
    tft.fillCircle(x, y + 2, 7, color);
    tft.drawLine(x + 2, y - 4, x + 5, y - 8, ILI9341_WHITE);
    tft.fillCircle(x + 6, y - 8, 2, ILI9341_YELLOW);
}

void drawPlayer(uint8_t index) {
    const Player& player = players[index];
    if (!player.alive) {
        return;
    }
    const int x = cellPixelX(player.x) + CELL_SIZE / 2;
    const int y = cellPixelY(player.y) + CELL_SIZE / 2;
    const uint16_t color = PLAYER_COLORS[index];
    tft.fillCircle(x, y + 2, 7, color);
    tft.fillCircle(x, y - 3, 5, 0xFFFF);
    tft.fillCircle(x - 2, y - 4, 1, ILI9341_BLACK);
    tft.fillCircle(x + 2, y - 4, 1, ILI9341_BLACK);
    tft.fillRoundRect(x - 6, y - 9, 12, 4, 2, color);
    tft.setTextColor(ILI9341_BLACK);
    tft.setTextSize(1);
    tft.setCursor(x - 2, y - 7);
    tft.print(index + 1);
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
            drawBomb(bombs[index], now);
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
    tft.setCursor((SCREEN_WIDTH - 78) / 2, 4);
    tft.print("TIME ");
    tft.print(remainingSeconds / 60);
    tft.print(":");
    if (remainingSeconds % 60 < 10) {
        tft.print("0");
    }
    tft.print(remainingSeconds % 60);
    tft.setTextColor(0xBDF7);
    tft.setCursor(4, 4);
    tft.print("ALIVE ");
    tft.print(livingPlayers());
    AppPlatform::present();
}

void drawParticipantScore(uint8_t player, int x, int y, bool champion) {
    tft.fillRoundRect(x, y, 101, 30, 4, 0x10A2);
    tft.drawRoundRect(x, y, 101, 30, 4,
                      champion ? ACCENT_COLOR : PLAYER_COLORS[player]);
    tft.setTextColor(PLAYER_COLORS[player]);
    tft.setTextSize(1);
    tft.setCursor(x + 6, y + 4);
    if (players[player].human) {
        tft.print(player == 0 ? "PLAYER 1" : "PLAYER 2");
    } else {
        tft.print("CPU ");
        tft.print(player - humanCount + 1);
    }
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(x + 6, y + 17);
    tft.print("SCORE ");
    tft.print(players[player].score);
    if (!players[player].alive) {
        tft.setTextColor(0x7BEF);
        tft.setCursor(x + 67, y + 4);
        tft.print("OUT");
    }
}

void drawResults() {
    tft.fillScreen(SCREEN_BACKGROUND);
    tft.setTextColor(ACCENT_COLOR);
    tft.setTextSize(2);
    tft.setCursor((SCREEN_WIDTH - 180) / 2, 12);
    tft.print("MATCH RESULTS");
    tft.setTextSize(1);
    tft.setTextColor(winner >= 0 ? ILI9341_GREEN : ILI9341_CYAN);
    tft.setCursor(12, 38);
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

    const int top = landscape() ? 66 : 78;
    const int rowHeight = landscape() ? 39 : 41;
    for (uint8_t player = 0; player < AtomicBomberman::PLAYER_COUNT; ++player) {
        const int column = player < 3 ? 0 : 1;
        const int row = player % 3;
        const int x = column == 0 ? 8 : SCREEN_WIDTH / 2 + 3;
        drawParticipantScore(player, x, top + row * rowHeight,
                             winner == static_cast<int8_t>(player));
    }
    tft.setTextColor(0xBDF7);
    tft.setCursor((SCREEN_WIDTH - 174) / 2, SCREEN_HEIGHT - 17);
    tft.print("START/FIRE: RETURN TO GAMES");
    AppPlatform::present();
}

void finishMatch(uint32_t now) {
    bool alive[AtomicBomberman::PLAYER_COUNT];
    for (uint8_t player = 0; player < AtomicBomberman::PLAYER_COUNT; ++player) {
        alive[player] = players[player].alive;
    }
    winner = AtomicBomberman::lastPlayerStanding(alive);
    currentScreen = Screen::Results;
    lastRenderAt = now;
    drawResults();
}

void updateLobby(uint32_t now, AtomicBomberman::TankDirection direction,
                 bool confirm) {
    if (direction != AtomicBomberman::TankDirection::None &&
        now - lastLobbyMoveAt >= 180) {
        lastLobbyMoveAt = now;
        if (direction == AtomicBomberman::TankDirection::Up) {
            selectedLobbyRow = selectedLobbyRow == 0
                ? (humanCount == 2 ? 3 : 2) : selectedLobbyRow - 1;
        } else if (direction == AtomicBomberman::TankDirection::Down) {
            const uint8_t lastRow = humanCount == 2 ? 3 : 2;
            selectedLobbyRow = selectedLobbyRow >= lastRow ? 0 : selectedLobbyRow + 1;
        } else if (direction == AtomicBomberman::TankDirection::Left ||
                   direction == AtomicBomberman::TankDirection::Right) {
            const int8_t delta = direction == AtomicBomberman::TankDirection::Right ? 1 : -1;
            if (selectedLobbyRow == 0) {
                humanCount = humanCount == 1 ? 2 : 1;
                if (humanCount == 1 && selectedLobbyRow > 2) {
                    selectedLobbyRow = 2;
                }
            } else if (selectedLobbyRow == 1) {
                playerOneSpawn = AtomicBomberman::adjustSpawnSlot(
                    playerOneSpawn, delta, humanCount == 2 ? playerTwoSpawn : 0xFF);
            } else if (selectedLobbyRow == 2 && humanCount == 2) {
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
    playerOneSpawn = 0;
    playerTwoSpawn = 1;
    selectedLobbyRow = 0;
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

    if (currentScreen == Screen::Lobby) {
        updateLobby(now, AppPlatform::readDirection(0),
                    startPressed || fire1Pressed || fire2Pressed);
        return false;
    }
    if (currentScreen == Screen::Results) {
        if (startPressed || fire1Pressed || fire2Pressed) {
            return true;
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