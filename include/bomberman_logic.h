#pragma once

#include "game_logic.h"

#include <stdint.h>

namespace AtomicBomberman {

using TankDirection = ::TankDirection;

constexpr uint8_t GRID_WIDTH = 11;
constexpr uint8_t GRID_HEIGHT = 11;
constexpr uint8_t PLAYER_COUNT = 6;
constexpr uint8_t MAX_BOMBS = 18;
constexpr uint8_t MAX_BONUSES = 12;
constexpr uint8_t MAX_PLAYER_BOMBS = 6;
constexpr uint8_t MAX_BLAST_RANGE = 8;
constexpr uint8_t MIN_SPEED_INTERVAL_MS = 70;
constexpr uint16_t DEFAULT_SPEED_INTERVAL_MS = 190;

enum class Tile : uint8_t {
    Empty,
    Soft,
    Hard
};

enum class Bonus : uint8_t {
    ExtraBomb,
    ExtraRange,
    Speed,
    BombTrail
};

struct Point {
    int8_t x;
    int8_t y;
};

struct Upgrades {
    uint8_t bombCapacity;
    uint8_t blastRange;
    uint16_t speedIntervalMs;
    bool bombTrail;
};

static const Point SPAWN_POINTS[PLAYER_COUNT] = {
    {2, 2}, {GRID_WIDTH - 3, 2}, {2, GRID_HEIGHT - 3},
    {GRID_WIDTH - 3, GRID_HEIGHT - 3}, {GRID_WIDTH / 2, 2},
    {GRID_WIDTH / 2, GRID_HEIGHT - 3}};

inline bool inBounds(int x, int y) {
    return x >= 0 && x < GRID_WIDTH && y >= 0 && y < GRID_HEIGHT;
}

inline bool isProtectedSpawnCell(int x, int y) {
    for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
        const int distance = (x > SPAWN_POINTS[spawn].x ? x - SPAWN_POINTS[spawn].x
                                                       : SPAWN_POINTS[spawn].x - x) +
                             (y > SPAWN_POINTS[spawn].y ? y - SPAWN_POINTS[spawn].y
                                                       : SPAWN_POINTS[spawn].y - y);
        if (distance <= 1) {
            return true;
        }
    }
    return false;
}

inline uint32_t nextRandom(uint32_t& state) {
    if (state == 0) {
        state = 0x6D2B79F5u;
    }
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

inline void generateMap(Tile map[GRID_HEIGHT][GRID_WIDTH], uint32_t seed) {
    uint32_t randomState = seed;
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            const bool edge = x == 0 || y == 0 || x == GRID_WIDTH - 1 ||
                              y == GRID_HEIGHT - 1;
            if (edge) {
                map[y][x] = Tile::Hard;
            } else if (isProtectedSpawnCell(x, y)) {
                map[y][x] = Tile::Empty;
            } else if ((x & 1u) == 0 && (y & 1u) == 0) {
                map[y][x] = Tile::Hard;
            } else if (nextRandom(randomState) % 100 < 31) {
                map[y][x] = Tile::Soft;
            } else {
                map[y][x] = Tile::Empty;
            }
        }
    }
}

inline bool spawnExitsAreClear(const Tile map[GRID_HEIGHT][GRID_WIDTH], uint8_t spawn) {
    if (spawn >= PLAYER_COUNT) {
        return false;
    }
    const Point point = SPAWN_POINTS[spawn];
    const int8_t dx[4] = {-1, 1, 0, 0};
    const int8_t dy[4] = {0, 0, -1, 1};
    if (map[point.y][point.x] != Tile::Empty) {
        return false;
    }
    for (uint8_t direction = 0; direction < 4; ++direction) {
        const int x = point.x + dx[direction];
        const int y = point.y + dy[direction];
        if (!inBounds(x, y) || map[y][x] != Tile::Empty) {
            return false;
        }
    }
    return true;
}

inline uint8_t adjustSpawnSlot(uint8_t current, int8_t delta, uint8_t otherSlot) {
    int candidate = current;
    for (uint8_t attempt = 0; attempt < PLAYER_COUNT; ++attempt) {
        candidate = (candidate + delta + PLAYER_COUNT) % PLAYER_COUNT;
        if (candidate != otherSlot) {
            return static_cast<uint8_t>(candidate);
        }
    }
    return current;
}

inline bool cpuMayPlaceBomb(int x, int y) {
    return inBounds(x, y) && !((x & 1) == 0 && (y & 1) == 0);
}

inline void calculateBlast(const Tile map[GRID_HEIGHT][GRID_WIDTH], int x, int y,
                           uint8_t range, bool blast[GRID_HEIGHT][GRID_WIDTH]) {
    for (uint8_t row = 0; row < GRID_HEIGHT; ++row) {
        for (uint8_t column = 0; column < GRID_WIDTH; ++column) {
            blast[row][column] = false;
        }
    }
    if (!inBounds(x, y)) {
        return;
    }
    blast[y][x] = true;
    const int8_t dx[4] = {0, 1, 0, -1};
    const int8_t dy[4] = {-1, 0, 1, 0};
    for (uint8_t direction = 0; direction < 4; ++direction) {
        for (uint8_t step = 1; step <= range; ++step) {
            const int blastX = x + dx[direction] * step;
            const int blastY = y + dy[direction] * step;
            if (!inBounds(blastX, blastY) || map[blastY][blastX] == Tile::Hard) {
                break;
            }
            blast[blastY][blastX] = true;
            if (map[blastY][blastX] == Tile::Soft) {
                break;
            }
        }
    }
}

inline Upgrades defaultUpgrades() {
    const Upgrades upgrades = {1, 2, DEFAULT_SPEED_INTERVAL_MS, false};
    return upgrades;
}

inline void applyBonus(Upgrades& upgrades, Bonus bonus) {
    switch (bonus) {
        case Bonus::ExtraBomb:
            if (upgrades.bombCapacity < MAX_PLAYER_BOMBS) {
                ++upgrades.bombCapacity;
            }
            break;
        case Bonus::ExtraRange:
            if (upgrades.blastRange < MAX_BLAST_RANGE) {
                ++upgrades.blastRange;
            }
            break;
        case Bonus::Speed:
            if (upgrades.speedIntervalMs > MIN_SPEED_INTERVAL_MS) {
                const uint16_t reduced = upgrades.speedIntervalMs > 15
                    ? upgrades.speedIntervalMs - 15 : MIN_SPEED_INTERVAL_MS;
                upgrades.speedIntervalMs = reduced < MIN_SPEED_INTERVAL_MS
                    ? MIN_SPEED_INTERVAL_MS : reduced;
            }
            break;
        case Bonus::BombTrail:
            upgrades.bombTrail = true;
            break;
    }
}

inline uint16_t pointsForElimination() {
    return 100;
}

inline uint16_t pointsForBonus() {
    return 10;
}

inline int8_t lastPlayerStanding(const bool alive[PLAYER_COUNT]) {
    int8_t lastPlayer = -1;
    uint8_t count = 0;
    for (uint8_t player = 0; player < PLAYER_COUNT; ++player) {
        if (alive[player]) {
            lastPlayer = static_cast<int8_t>(player);
            ++count;
        }
    }
    return count == 1 ? lastPlayer : -1;
}

}  // namespace AtomicBomberman