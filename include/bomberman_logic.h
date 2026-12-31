#pragma once

#include "game_logic.h"

#include <stdint.h>

namespace AtomicBomberman {

using TankDirection = ::TankDirection;

constexpr uint8_t GRID_WIDTH = 15;
constexpr uint8_t GRID_HEIGHT = 11;
constexpr uint8_t PLAYER_COUNT = 6;
constexpr uint8_t MAX_CPU_PLAYERS = 4;
constexpr uint8_t MAX_PLAYER_BOMBS = 6;
constexpr uint8_t MAX_BOMBS = PLAYER_COUNT * MAX_PLAYER_BOMBS;
constexpr uint8_t MAX_BONUSES = 12;
constexpr uint8_t POWERUP_TYPE_COUNT = 8;
constexpr uint32_t RESULTS_REWARD_WINDOW_MS = 10000;
constexpr uint32_t EXIT_COMBO_HOLD_MS = 5000;
constexpr uint32_t DEATHMATCH_DURATION_MS = 150000;
constexpr uint32_t DEATHMATCH_RESPAWN_DELAY_MS = 2000;
constexpr uint32_t DEATHMATCH_INVULNERABILITY_MS = 3000;
constexpr uint32_t CRATE_RESPAWN_INTERVAL_MS = 15000;
constexpr uint8_t CRATE_RESPAWN_THRESHOLD = 15;
constexpr uint8_t CRATE_RESPAWN_COUNT = 4;
constexpr uint8_t MAX_BLAST_RANGE = 8;
constexpr uint8_t MIN_SPEED_INTERVAL_MS = 70;
constexpr uint16_t MAX_SPEED_INTERVAL_MS = 600;
constexpr uint16_t DEFAULT_SPEED_INTERVAL_MS = 200;

inline bool resultsGraceElapsed(uint32_t now, uint32_t startedAt) {
    return now - startedAt >= RESULTS_REWARD_WINDOW_MS;
}

inline bool exitComboHeld(bool startDown, bool fire1Down, bool fire2Down) {
    return startDown && (fire1Down || fire2Down);
}

inline bool exitComboHoldElapsed(uint32_t now, uint32_t startedAt) {
    return now - startedAt >= EXIT_COMBO_HOLD_MS;
}

inline bool resultsReady(bool deathmatch, bool explosionsFinished,
                         bool rewardWindowStarted, uint32_t now,
                         uint32_t rewardWindowStartedAt) {
    return explosionsFinished &&
        (deathmatch || (rewardWindowStarted &&
                        resultsGraceElapsed(now, rewardWindowStartedAt)));
}

inline bool flameCanDamagePlayer(uint32_t now, uint32_t flameUntil,
                                 bool invulnerable, uint32_t invulnerableUntil) {
    const bool flameActive = flameUntil != 0 &&
        static_cast<int32_t>(flameUntil - now) > 0;
    const bool protectedNow = invulnerable &&
        static_cast<int32_t>(invulnerableUntil - now) > 0;
    return flameActive && !protectedNow;
}

inline bool canMoveThroughCell(bool passable, bool bombPresent, bool flameActive) {
    return passable && !bombPresent && !flameActive;
}

enum class Tile : uint8_t {
    Empty,
    Soft,
    Hard
};

enum class PowerupType : uint8_t {
    ExtraBomb,
    ExtraRange,
    Speed,
    Kick,
    LineBomb,
    Trigger,
    Skull,
    BombTrail
};

using Bonus = PowerupType;

struct Point {
    int8_t x;
    int8_t y;
};

struct Upgrades {
    uint8_t bombCapacity;
    uint8_t blastRange;
    uint16_t speedIntervalMs;
    bool bombTrail;
    bool kickBombs;
    bool lineBomb;
    bool triggerFuse;
};

static const Point SPAWN_POINTS[PLAYER_COUNT] = {
    {1, 1}, {GRID_WIDTH - 2, 1}, {1, GRID_HEIGHT - 2},
    {GRID_WIDTH - 2, GRID_HEIGHT - 2}, {GRID_WIDTH / 2, 1},
    {GRID_WIDTH / 2, GRID_HEIGHT - 2}};

inline int8_t spawnStepX(const Point& spawn) {
    if (spawn.x == 1) {
        return 1;
    }
    if (spawn.x == GRID_WIDTH - 2) {
        return -1;
    }
    return 1;
}

inline int8_t spawnStepY(const Point& spawn) {
    return spawn.y == 1 ? 1 : -1;
}

inline bool inBounds(int x, int y) {
    return x >= 0 && x < GRID_WIDTH && y >= 0 && y < GRID_HEIGHT;
}

inline bool isProtectedSpawnCell(int x, int y) {
    for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
        const Point point = SPAWN_POINTS[spawn];
        if ((x == point.x && y == point.y) ||
            (x == point.x + spawnStepX(point) && y == point.y) ||
            (x == point.x + 2 * spawnStepX(point) && y == point.y) ||
            (x == point.x + 2 * spawnStepX(point) &&
             y == point.y + spawnStepY(point))) {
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
    Point crateCandidates[GRID_WIDTH * GRID_HEIGHT];
    uint16_t crateCandidateCount = 0;
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            const bool edge = x == 0 || y == 0 || x == GRID_WIDTH - 1 ||
                              y == GRID_HEIGHT - 1;
            if (edge || ((x & 1u) == 0 && (y & 1u) == 0)) {
                map[y][x] = Tile::Hard;
            } else if (isProtectedSpawnCell(x, y)) {
                map[y][x] = Tile::Empty;
            } else {
                map[y][x] = Tile::Empty;
                crateCandidates[crateCandidateCount++] = {
                    static_cast<int8_t>(x), static_cast<int8_t>(y)};
            }
        }
    }

    const uint16_t crateCount = crateCandidateCount * 75 / 100;
    for (uint16_t index = 0; index < crateCount; ++index) {
        const uint16_t selected = index +
            nextRandom(randomState) % (crateCandidateCount - index);
        const Point swap = crateCandidates[index];
        crateCandidates[index] = crateCandidates[selected];
        crateCandidates[selected] = swap;
        map[crateCandidates[index].y][crateCandidates[index].x] = Tile::Soft;
    }
}

inline bool spawnLIsClear(const Tile map[GRID_HEIGHT][GRID_WIDTH], uint8_t spawn) {
    if (spawn >= PLAYER_COUNT) {
        return false;
    }
    const Point point = SPAWN_POINTS[spawn];
    const int8_t endX = point.x + 2 * spawnStepX(point);
    return map[point.y][point.x] == Tile::Empty &&
           map[point.y][point.x + spawnStepX(point)] == Tile::Empty &&
           map[point.y][endX] == Tile::Empty &&
           map[point.y + spawnStepY(point)][endX] == Tile::Empty;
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

inline uint8_t normalizeBotCount(uint8_t humanCount, uint8_t botCount) {
    const uint8_t humans = humanCount < 1 ? 1 : (humanCount > 2 ? 2 : humanCount);
    const uint8_t minimum = humans == 1 ? 1 : 0;
    const uint8_t maximum = PLAYER_COUNT - humans < MAX_CPU_PLAYERS
        ? PLAYER_COUNT - humans : MAX_CPU_PLAYERS;
    if (botCount < minimum) {
        return minimum;
    }
    return botCount > maximum ? maximum : botCount;
}

inline uint8_t adjustBotCount(uint8_t humanCount, uint8_t botCount, int8_t delta) {
    const int candidate = static_cast<int>(normalizeBotCount(humanCount, botCount)) + delta;
    if (candidate < 0) {
        return normalizeBotCount(humanCount, 0);
    }
    return normalizeBotCount(humanCount, static_cast<uint8_t>(candidate));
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

inline bool hasEscapeRoute(const Tile map[GRID_HEIGHT][GRID_WIDTH], int bombX,
                           int bombY, uint8_t range, uint8_t maxSteps,
                           const bool blocked[GRID_HEIGHT][GRID_WIDTH]) {
    bool blast[GRID_HEIGHT][GRID_WIDTH];
    calculateBlast(map, bombX, bombY, range, blast);
    bool visited[GRID_HEIGHT][GRID_WIDTH] = {};
    uint8_t distance[GRID_HEIGHT][GRID_WIDTH] = {};
    Point queue[GRID_WIDTH * GRID_HEIGHT];
    uint16_t readIndex = 0;
    uint16_t writeIndex = 0;
    const int8_t dx[4] = {-1, 1, 0, 0};
    const int8_t dy[4] = {0, 0, -1, 1};

    for (uint8_t direction = 0; direction < 4; ++direction) {
        const int x = bombX + dx[direction];
        const int y = bombY + dy[direction];
        if (!inBounds(x, y) || map[y][x] != Tile::Empty || blocked[y][x]) {
            continue;
        }
        visited[y][x] = true;
        distance[y][x] = 1;
        queue[writeIndex++] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
    }

    while (readIndex < writeIndex) {
        const Point current = queue[readIndex++];
        if (!blast[current.y][current.x]) {
            return true;
        }
        if (distance[current.y][current.x] >= maxSteps) {
            continue;
        }
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int x = current.x + dx[direction];
            const int y = current.y + dy[direction];
            if (!inBounds(x, y) || visited[y][x] || map[y][x] != Tile::Empty ||
                blocked[y][x]) {
                continue;
            }
            visited[y][x] = true;
            distance[y][x] = distance[current.y][current.x] + 1;
            queue[writeIndex++] = {static_cast<int8_t>(x), static_cast<int8_t>(y)};
        }
    }
    return false;
}

inline Upgrades defaultUpgrades() {
    const Upgrades upgrades = {1, 2, DEFAULT_SPEED_INTERVAL_MS, false,
                               false, false, false};
    return upgrades;
}

inline Upgrades deathmatchBaseUpgrades() {
    const Upgrades upgrades = {1, 1, DEFAULT_SPEED_INTERVAL_MS, false,
                               false, false, false};
    return upgrades;
}

inline void applyBonus(Upgrades& upgrades, PowerupType bonus) {
    switch (bonus) {
        case PowerupType::ExtraBomb:
            if (upgrades.bombCapacity < MAX_PLAYER_BOMBS) {
                ++upgrades.bombCapacity;
            }
            break;
        case PowerupType::ExtraRange:
            if (upgrades.blastRange < MAX_BLAST_RANGE) {
                ++upgrades.blastRange;
            }
            break;
        case PowerupType::Speed:
            if (upgrades.speedIntervalMs > MIN_SPEED_INTERVAL_MS) {
                const uint16_t reduced = upgrades.speedIntervalMs > 15
                    ? upgrades.speedIntervalMs - 15 : MIN_SPEED_INTERVAL_MS;
                upgrades.speedIntervalMs = reduced < MIN_SPEED_INTERVAL_MS
                    ? MIN_SPEED_INTERVAL_MS : reduced;
            }
            break;
        case PowerupType::Kick:
            upgrades.kickBombs = true;
            break;
        case PowerupType::LineBomb:
            upgrades.lineBomb = true;
            if (upgrades.bombCapacity < MAX_PLAYER_BOMBS) {
                upgrades.bombCapacity = upgrades.bombCapacity + 2 > MAX_PLAYER_BOMBS
                    ? MAX_PLAYER_BOMBS : upgrades.bombCapacity + 2;
            }
            break;
        case PowerupType::Trigger:
            upgrades.triggerFuse = true;
            break;
        case PowerupType::Skull:
            if (upgrades.blastRange > 1) {
                --upgrades.blastRange;
            }
            if (upgrades.speedIntervalMs < MAX_SPEED_INTERVAL_MS) {
                const uint16_t slower = upgrades.speedIntervalMs + 40;
                upgrades.speedIntervalMs = slower > MAX_SPEED_INTERVAL_MS
                    ? MAX_SPEED_INTERVAL_MS : slower;
            }
            break;
        case PowerupType::BombTrail:
            upgrades.bombTrail = true;
            break;
    }
}

inline uint16_t pointsForElimination() {
    return 100;
}

inline uint16_t pointsForBonus(PowerupType bonus) {
    const uint8_t bonusIndex = static_cast<uint8_t>(bonus);
    return bonusIndex < POWERUP_TYPE_COUNT
        ? static_cast<uint16_t>((bonusIndex + 1) * 10) : 0;
}

inline uint16_t pointsForCrateDestroyed() {
    return 5;
}

inline uint16_t pointsForRoundWin() {
    return 500;
}

inline void awardRoundWin(uint32_t& score, uint32_t& wins) {
    score += pointsForRoundWin();
    ++wins;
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

inline int8_t highestKillsWinner(const uint16_t kills[PLAYER_COUNT],
                                 uint8_t participantCount) {
    if (participantCount == 0) {
        return -1;
    }
    if (participantCount > PLAYER_COUNT) {
        participantCount = PLAYER_COUNT;
    }
    uint16_t highest = 0;
    int8_t winner = -1;
    bool tied = false;
    for (uint8_t player = 0; player < participantCount; ++player) {
        if (winner < 0 || kills[player] > highest) {
            highest = kills[player];
            winner = static_cast<int8_t>(player);
            tied = false;
        } else if (kills[player] == highest) {
            tied = true;
        }
    }
    return tied ? -1 : winner;
}

inline void recordDeathmatchDeath(uint16_t& victimKills, uint16_t& victimDeaths,
                                  uint16_t& killerKills, bool selfKill) {
    if (victimDeaths < 0xFFFF) {
        ++victimDeaths;
    }
    if (selfKill) {
        if (victimKills > 0) {
            --victimKills;
        }
    } 
    if (killerKills < 0xFFFF) {
        ++killerKills;
    }
}

}  // namespace AtomicBomberman