#pragma once

#include <stdint.h>
#include <stdlib.h>

constexpr uint8_t STAGE_MAP_COLUMNS = 17;
constexpr uint8_t STAGE_MAP_ROWS = 18;
constexpr uint8_t BATTLE_STAGE_COUNT = 60;
constexpr uint8_t ENEMIES_PER_STAGE = 20;
constexpr uint8_t INITIAL_PLAYER_LIVES = 3;
constexpr uint8_t MAX_PLAYER_LIVES = 5;
constexpr uint32_t PLAYER_SPAWN_INVULNERABILITY_MS = 5000;
constexpr uint32_t INVULNERABILITY_POWER_UP_MS = 30000;
constexpr uint16_t PACKED_STAGE_MAP_BYTES =
    (STAGE_MAP_COLUMNS * STAGE_MAP_ROWS + 1) / 2;
constexpr uint8_t HEADQUARTERS_COLUMN = (STAGE_MAP_COLUMNS) / 2;
constexpr uint8_t HEADQUARTERS_ROW = STAGE_MAP_ROWS - 2;
constexpr uint8_t PLAYER_SPAWN_ROW = STAGE_MAP_ROWS - 4;
constexpr uint8_t PLAYER_SPAWN_LEFT_COLUMN = HEADQUARTERS_COLUMN - 3;
constexpr uint8_t PLAYER_SPAWN_RIGHT_COLUMN = HEADQUARTERS_COLUMN + 3;
constexpr uint8_t ENEMY_SPAWN_LEFT_COLUMN = 3;
constexpr uint8_t ENEMY_SPAWN_RIGHT_COLUMN = STAGE_MAP_COLUMNS - 3;

inline void initializePlayerLives(int playerLives[2], uint8_t playerCount) {
    playerLives[0] = INITIAL_PLAYER_LIVES;
    playerLives[1] = playerCount == 2 ? INITIAL_PLAYER_LIVES : 0;
}

inline void preparePlayerLivesForNextStage(int playerLives[2], uint8_t playerCount) {
    for (uint8_t player = 0; player < 2; ++player) {
        if (player >= playerCount) {
            playerLives[player] = 0;
        } else if (playerLives[player] <= 0) {
            playerLives[player] = INITIAL_PLAYER_LIVES;
        } else if (playerLives[player] > MAX_PLAYER_LIVES) {
            playerLives[player] = MAX_PLAYER_LIVES;
        }
    }
}

inline int8_t grantHeartLife(int playerLives[2], uint8_t collector, uint8_t playerCount) {
    if (collector >= playerCount || collector >= 2 || playerCount == 0) {
        return -1;
    }
    if (playerLives[collector] < MAX_PLAYER_LIVES) {
        ++playerLives[collector];
        return static_cast<int8_t>(collector);
    }
    playerLives[collector] = MAX_PLAYER_LIVES;
    for (uint8_t player = 0; player < playerCount && player < 2; ++player) {
        if (player != collector && playerLives[player] < MAX_PLAYER_LIVES) {
            ++playerLives[player];
            return static_cast<int8_t>(player);
        }
    }
    return -1;
}

inline uint8_t nextCampaignStage(uint8_t stage) {
    return stage >= BATTLE_STAGE_COUNT ? 1 : stage + 1;
}

inline uint8_t enemiesToDefeatForStage(uint8_t stage) {
    return stage == BATTLE_STAGE_COUNT ? 1 : ENEMIES_PER_STAGE;
}

inline bool canSpawnStageEnemy(uint8_t stage, uint8_t enemiesSpawned) {
    return enemiesSpawned < enemiesToDefeatForStage(stage);
}

inline uint8_t clampStageSelection(uint8_t stage) {
    if (stage < 1) {
        return 1;
    }
    return stage > BATTLE_STAGE_COUNT ? BATTLE_STAGE_COUNT : stage;
}

inline uint8_t adjustStageSelection(uint8_t stage, int8_t delta) {
    const int adjusted = static_cast<int>(clampStageSelection(stage)) + delta;
    if (adjusted < 1) {
        return 1;
    }
    return adjusted > BATTLE_STAGE_COUNT ? BATTLE_STAGE_COUNT : static_cast<uint8_t>(adjusted);
}

enum class TankDirection : uint8_t {
    Up,
    Right,
    Down,
    Left,
    None
};

inline TankDirection oppositeDirection(TankDirection direction) {
    switch (direction) {
        case TankDirection::Up: return TankDirection::Down;
        case TankDirection::Right: return TankDirection::Left;
        case TankDirection::Down: return TankDirection::Up;
        case TankDirection::Left: return TankDirection::Right;
        case TankDirection::None: return TankDirection::None;
    }
    return TankDirection::None;
}

inline bool soundEnabledAfterMenuInput(bool soundEnabled, TankDirection direction) {
    return direction == TankDirection::Left || direction == TankDirection::Right ?
        !soundEnabled : soundEnabled;
}

enum class MapTile : uint8_t {
    Empty = 0,
    Brick = 1,
    Steel = 2,
    Sand = 3,
    Water = 4,
    Bush = 5,
    Base = 6,
    Boundary = 7
};

struct PackedStageMap {
    uint8_t cells[PACKED_STAGE_MAP_BYTES] = {};

    MapTile get(uint8_t row, uint8_t column) const {
        const uint16_t cell = row * STAGE_MAP_COLUMNS + column;
        const uint8_t packed = cells[cell / 2];
        const uint8_t tile = cell % 2 == 0 ? packed & 0x0F : packed >> 4;
        return static_cast<MapTile>(tile);
    }

    void set(uint8_t row, uint8_t column, MapTile tile) {
        const uint16_t cell = row * STAGE_MAP_COLUMNS + column;
        uint8_t& packed = cells[cell / 2];
        const uint8_t value = static_cast<uint8_t>(tile) & 0x0F;
        if (cell % 2 == 0) {
            packed = static_cast<uint8_t>((packed & 0xF0) | value);
        } else {
            packed = static_cast<uint8_t>((packed & 0x0F) | (value << 4));
        }
    }
};

inline void setHeadquartersArmor(PackedStageMap& map, bool armored) {
    const MapTile tile = armored ? MapTile::Steel : MapTile::Brick;
    map.set(HEADQUARTERS_ROW - 1, HEADQUARTERS_COLUMN - 1, tile);
    map.set(HEADQUARTERS_ROW - 1, HEADQUARTERS_COLUMN, tile);
    map.set(HEADQUARTERS_ROW - 1, HEADQUARTERS_COLUMN + 1, tile);
    map.set(HEADQUARTERS_ROW, HEADQUARTERS_COLUMN - 1, tile);
    map.set(HEADQUARTERS_ROW, HEADQUARTERS_COLUMN + 1, tile);
}

enum class EnemyType : uint8_t {
    Standard,
    Scout,
    Heavy,
    Sniper,
    SuperBoss
};

enum class EnemyAimTarget : uint8_t {
    None,
    Player0,
    Player1,
    Headquarters
};

inline EnemyAimTarget closestEnemyAimTarget(float enemyX, float enemyY,
                                            float player0X, float player0Y,
                                            bool player0Alive,
                                            float player1X, float player1Y,
                                            bool player1Alive,
                                            float headquartersX, float headquartersY,
                                            bool headquartersArmored) {
    EnemyAimTarget target = EnemyAimTarget::None;
    float closestDistance = 0;
    if (player0Alive) {
        const float deltaX = player0X - enemyX;
        const float deltaY = player0Y - enemyY;
        closestDistance = deltaX * deltaX + deltaY * deltaY;
        target = EnemyAimTarget::Player0;
    }
    if (player1Alive) {
        const float deltaX = player1X - enemyX;
        const float deltaY = player1Y - enemyY;
        const float distance = deltaX * deltaX + deltaY * deltaY;
        if (target == EnemyAimTarget::None || distance < closestDistance) {
            closestDistance = distance;
            target = EnemyAimTarget::Player1;
        }
    }
    if (!headquartersArmored) {
        const float deltaX = headquartersX - enemyX;
        const float deltaY = headquartersY - enemyY;
        const float distance = deltaX * deltaX + deltaY * deltaY;
        if (target == EnemyAimTarget::None || distance < closestDistance) {
            target = EnemyAimTarget::Headquarters;
        }
    }
    return target;
}

constexpr uint8_t REGULAR_ENEMY_TYPE_COUNT = 4;
constexpr uint16_t BOSS_HIT_SCORE = 1000;
constexpr uint32_t STATS_COUNTER_STEP_MS = 90;
constexpr uint32_t STATS_MIN_DISPLAY_MS = 2200;
constexpr uint32_t STATS_MIN_ITEM_MS = 360;
constexpr uint32_t STATS_SCORE_ANIMATION_MS = 900;

inline void resetPlayerScores(uint32_t playerScores[2]) {
    playerScores[0] = 0;
    playerScores[1] = 0;
}

inline uint16_t enemyKillScore(EnemyType type) {
    switch (type) {
        case EnemyType::Standard: return 100;
        case EnemyType::Scout: return 200;
        case EnemyType::Heavy: return 300;
        case EnemyType::Sniper: return 400;
        case EnemyType::SuperBoss: return 0;
    }
    return 0;
}

inline uint16_t animatedStatsCount(uint16_t target, uint32_t elapsedMs) {
    const uint32_t count = elapsedMs / STATS_COUNTER_STEP_MS;
    return count > target ? target : static_cast<uint16_t>(count);
}

inline uint16_t animatedStatsPlayerCount(uint16_t playerOneTarget, uint16_t playerTwoTarget,
                                         uint8_t player, uint32_t elapsedMs) {
    if (player == 0) {
        return animatedStatsCount(playerOneTarget, elapsedMs);
    }
    if (player == 1) {
        return animatedStatsCount(playerTwoTarget, elapsedMs);
    }
    return 0;
}

inline uint32_t statsCountPhaseDuration(uint16_t p1Target, uint16_t p2Target) {
    const uint16_t target = p1Target > p2Target ? p1Target : p2Target;
    const uint32_t duration = static_cast<uint32_t>(target) * STATS_COUNTER_STEP_MS;
    return duration > STATS_MIN_ITEM_MS ? duration : STATS_MIN_ITEM_MS;
}

inline bool statsCounterIsVisible(uint32_t elapsedMs) {
    return elapsedMs >= STATS_COUNTER_STEP_MS;
}

inline uint32_t animatedStatsValue(uint32_t target, uint32_t elapsedMs,
                                   uint32_t durationMs) {
    if (durationMs == 0 || elapsedMs >= durationMs) {
        return target;
    }
    return static_cast<uint32_t>(static_cast<uint64_t>(target) * elapsedMs / durationMs);
}

struct StatsScoreTicker {
    uint32_t previousScores[2] = {};

    void reset() {
        previousScores[0] = 0;
        previousScores[1] = 0;
    }

    bool update(uint32_t playerOneScore, uint32_t playerTwoScore) {
        const bool advanced = playerOneScore > previousScores[0] ||
                              playerTwoScore > previousScores[1];
        previousScores[0] = playerOneScore;
        previousScores[1] = playerTwoScore;
        return advanced;
    }
};

struct StatsCounterTicker {
    uint16_t previousCounts[REGULAR_ENEMY_TYPE_COUNT + 1][2] = {};

    void reset() {
        for (uint8_t row = 0; row <= REGULAR_ENEMY_TYPE_COUNT; ++row) {
            previousCounts[row][0] = 0;
            previousCounts[row][1] = 0;
        }
    }

    bool update(uint8_t row, uint16_t playerOneCount, uint16_t playerTwoCount) {
        if (row > REGULAR_ENEMY_TYPE_COUNT) {
            return false;
        }
        const bool advanced = playerOneCount > previousCounts[row][0] ||
                              playerTwoCount > previousCounts[row][1];
        previousCounts[row][0] = playerOneCount;
        previousCounts[row][1] = playerTwoCount;
        return advanced;
    }
};

inline bool statsMayContinue(uint32_t elapsedMs, uint32_t animationDurationMs) {
    const uint32_t requiredDuration = animationDurationMs > STATS_MIN_DISPLAY_MS ?
        animationDurationMs : STATS_MIN_DISPLAY_MS;
    return elapsedMs >= requiredDuration;
}

enum class StatsCompletionAction : uint8_t {
    NextStage,
    GameOver
};

inline StatsCompletionAction statsCompletionAction(bool stageWon) {
    return stageWon ? StatsCompletionAction::NextStage : StatsCompletionAction::GameOver;
}

constexpr uint8_t MINI_BOSS_STAGE_INTERVAL = 10;

inline bool isMiniBossStage(uint8_t stage) {
    return stage > 0 && stage < BATTLE_STAGE_COUNT &&
           stage % MINI_BOSS_STAGE_INTERVAL == 0;
}

inline bool isMiniBossSpawn(uint8_t stage, uint8_t enemiesSpawned) {
    return isMiniBossStage(stage) &&
           enemiesSpawned + 1 == enemiesToDefeatForStage(stage);
}

inline bool advanceMiniBossPhase(EnemyType& type) {
    switch (type) {
        case EnemyType::Sniper: type = EnemyType::Heavy; return true;
        case EnemyType::Heavy: type = EnemyType::Scout; return true;
        case EnemyType::Scout: type = EnemyType::Standard; return true;
        case EnemyType::Standard:
        case EnemyType::SuperBoss: return false;
    }
    return false;
}

inline bool grenadeAffectsEnemy(EnemyType type, bool miniBoss = false) {
    return type != EnemyType::SuperBoss && !miniBoss;
}

enum class PowerUpType : uint8_t {
    Heart,
    Armor,
    Grenade,
    Invulnerability
};

inline bool powerUpDropsOnRoll(uint8_t roll) {
    return roll % 4 == 0;
}

inline PowerUpType powerUpFromChoice(uint8_t choice) {
    switch (choice % 4) {
        case 0: return PowerUpType::Heart;
        case 1: return PowerUpType::Armor;
        case 2: return PowerUpType::Grenade;
        default: return PowerUpType::Invulnerability;
    }
}

struct EnemyStats {
    float moveSpeed;
    float bulletSpeed;
    uint16_t fireInterval;
    uint8_t hitPoints;
};

inline EnemyStats enemyStats(EnemyType type) {
    switch (type) {
        case EnemyType::Scout: return {2.3f, 4.0f, 1150, 1};
        case EnemyType::Heavy: return {0.9f, 4.0f, 1300, 3};
        case EnemyType::Sniper: return {1.15f, 5.5f, 650, 1};
        case EnemyType::Standard: return {1.5f, 4.0f, 950, 1};
        case EnemyType::SuperBoss: return {0.8f, 5.5f, 550, 20};
    }
    return {1.5f, 4.0f, 950, 1};
}

enum class MiniBossHitResult : uint8_t {
    Damaged,
    PhaseChanged,
    Defeated
};

inline MiniBossHitResult applyMiniBossHit(EnemyType& type, uint8_t& hitPoints) {
    if (hitPoints > 1) {
        --hitPoints;
        return MiniBossHitResult::Damaged;
    }
    if (advanceMiniBossPhase(type)) {
        hitPoints = enemyStats(type).hitPoints;
        return MiniBossHitResult::PhaseChanged;
    }
    return MiniBossHitResult::Defeated;
}

inline EnemyType enemyTypeForStage(uint8_t stage, uint8_t roll) {
    if (stage == BATTLE_STAGE_COUNT) {
        return EnemyType::SuperBoss;
    }
    if (stage >= 10 && roll % 8 == 0) {
        return EnemyType::Sniper;
    }
    if (stage >= 5 && roll % 5 == 0) {
        return EnemyType::Heavy;
    }
    if (roll % 3 == 0) {
        return EnemyType::Scout;
    }
    return EnemyType::Standard;
}

inline uint32_t nextMapRandom(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

inline bool reservedMapCell(int row, int column) {
    if (row == 1 && (column == PLAYER_SPAWN_LEFT_COLUMN ||
                     column == HEADQUARTERS_COLUMN ||
                     column == PLAYER_SPAWN_RIGHT_COLUMN ||
                     column == ENEMY_SPAWN_LEFT_COLUMN ||
                     column == ENEMY_SPAWN_RIGHT_COLUMN)) {
        return true;
    }
    if (row >= PLAYER_SPAWN_ROW &&
        (column == PLAYER_SPAWN_LEFT_COLUMN || column == PLAYER_SPAWN_RIGHT_COLUMN)) {
        return true;
    }
    return row >= HEADQUARTERS_ROW - 1 &&
           column >= HEADQUARTERS_COLUMN - 1 && column <= HEADQUARTERS_COLUMN + 1;
}

inline void addStageBricks(uint8_t stage,
                          MapTile map[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS],
                          uint32_t& randomState) {
    constexpr uint8_t INTERIOR_COLUMNS = STAGE_MAP_COLUMNS - 2;
    uint8_t candidateCells[(STAGE_MAP_ROWS - 2) * INTERIOR_COLUMNS];
    uint16_t candidateCount = 0;

    for (uint8_t row = 1; row < STAGE_MAP_ROWS - 1; ++row) {
        for (uint8_t column = 1; column < STAGE_MAP_COLUMNS - 1; ++column) {
            if (map[row][column] == MapTile::Empty && !reservedMapCell(row, column) &&
                !(row == HEADQUARTERS_ROW && column == HEADQUARTERS_COLUMN)) {
                candidateCells[candidateCount++] = static_cast<uint8_t>(
                    (row - 1) * INTERIOR_COLUMNS + column - 1);
            }
        }
    }

    for (uint16_t remaining = candidateCount; remaining > 1; --remaining) {
        const uint16_t selected = nextMapRandom(randomState) % remaining;
        const uint8_t temporary = candidateCells[remaining - 1];
        candidateCells[remaining - 1] = candidateCells[selected];
        candidateCells[selected] = temporary;
    }

    const uint16_t requestedBricks = static_cast<uint16_t>(stage) + 1;
    const uint16_t brickCount = requestedBricks < candidateCount
        ? requestedBricks
        : candidateCount;
    for (uint16_t index = 0; index < brickCount; ++index) {
        const uint8_t row = candidateCells[index] / INTERIOR_COLUMNS + 1;
        const uint8_t column = candidateCells[index] % INTERIOR_COLUMNS + 1;
        map[row][column] = MapTile::Brick;
    }
}

inline void generateStageMap(uint8_t stage, MapTile map[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS]) {
    if (stage < 1 || stage > BATTLE_STAGE_COUNT) {
        stage = 1;
    }

    for (int row = 0; row < STAGE_MAP_ROWS; ++row) {
        for (int column = 0; column < STAGE_MAP_COLUMNS; ++column) {
            const bool edge = row == 0 || row == STAGE_MAP_ROWS - 1 ||
                              column == 0 || column == STAGE_MAP_COLUMNS - 1;
            map[row][column] = edge ? MapTile::Boundary : MapTile::Empty;
        }
    }

    uint32_t randomState = 0x9E3779B9u ^ (static_cast<uint32_t>(stage) * 0x85EBCA6Bu);
    const uint8_t structureCount = static_cast<uint8_t>(
        (STAGE_MAP_COLUMNS * STAGE_MAP_ROWS) / 30 + stage % 5);
    for (uint8_t structure = 0; structure < structureCount; ++structure) {
        const uint32_t shapeRoll = nextMapRandom(randomState);
        const int centerColumn = 1 + static_cast<int>(shapeRoll % (STAGE_MAP_COLUMNS - 2));
        const int centerRow = 2 + static_cast<int>(
            (shapeRoll >> 8) % (STAGE_MAP_ROWS - 5));
        const uint8_t shape = static_cast<uint8_t>((shapeRoll >> 16) % 4);
        const uint8_t material = static_cast<uint8_t>((shapeRoll >> 20) % 5);
        const MapTile tiles[] = {MapTile::Brick, MapTile::Steel, MapTile::Sand,
                                 MapTile::Water, MapTile::Bush};
        const MapTile tile = tiles[material];

        for (int dy = 0; dy < 4; ++dy) {
            for (int dx = 0; dx < 4; ++dx) {
                bool included = false;
                if (shape == 0) included = dx < 2 && dy < 2;
                if (shape == 1) included = dy == 1;
                if (shape == 2) included = dx == 1;
                if (shape == 3) included = dx == 1 || dy == 1;
                const int row = centerRow + dy - 1;
                const int column = centerColumn + dx - 1;
                if (included && row > 1 && row < STAGE_MAP_ROWS - 2 &&
                    column > 0 && column < STAGE_MAP_COLUMNS - 1 &&
                    !reservedMapCell(row, column)) {
                    map[row][column] = tile;
                }
            }
        }
    }

    map[HEADQUARTERS_ROW - 1][HEADQUARTERS_COLUMN - 1] = MapTile::Brick;
    map[HEADQUARTERS_ROW - 1][HEADQUARTERS_COLUMN] = MapTile::Brick;
    map[HEADQUARTERS_ROW - 1][HEADQUARTERS_COLUMN + 1] = MapTile::Brick;
    map[HEADQUARTERS_ROW][HEADQUARTERS_COLUMN] = MapTile::Base;
    addStageBricks(stage, map, randomState);
}

inline void generatePackedStageMap(uint8_t stage, PackedStageMap& map) {
    MapTile expanded[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
    generateStageMap(stage, expanded);
    for (uint8_t row = 0; row < STAGE_MAP_ROWS; ++row) {
        for (uint8_t column = 0; column < STAGE_MAP_COLUMNS; ++column) {
            map.set(row, column, expanded[row][column]);
        }
    }
}

inline TankDirection directionFromAnalog(int x, int y, int centerX, int centerY, int threshold) {
    const int deltaX = x - centerX;
    const int deltaY = centerY - y;
    const int absX = abs(deltaX);
    const int absY = abs(deltaY);

    if (absX < threshold && absY < threshold) {
        return TankDirection::None;
    }
    if (absX > absY) {
        return deltaX > 0 ? TankDirection::Right : TankDirection::Left;
    }
    return deltaY > 0 ? TankDirection::Up : TankDirection::Down;
}

inline bool isSolidTile(MapTile tile) {
    return tile == MapTile::Brick || tile == MapTile::Steel || tile == MapTile::Water ||
           tile == MapTile::Base || tile == MapTile::Boundary;
}

inline float movementSpeedForTile(float baseSpeed, MapTile tile) {
    return tile == MapTile::Sand ? baseSpeed * 0.5f : baseSpeed;
}

inline bool isBulletBlockingTile(MapTile tile) {
    return tile == MapTile::Brick || tile == MapTile::Steel || tile == MapTile::Base ||
           tile == MapTile::Boundary;
}

inline bool isPowerUpTile(MapTile tile) {
    return tile == MapTile::Empty || tile == MapTile::Bush;
}

inline bool deadlineReached(uint32_t now, uint32_t deadline) {
    return static_cast<int32_t>(now - deadline) >= 0;
}

inline bool isInvulnerable(uint32_t now, uint32_t expiresAt) {
    return !deadlineReached(now, expiresAt);
}

inline bool isPlayerProtected(uint32_t now, uint32_t spawnExpiresAt,
                              uint32_t bonusExpiresAt) {
    return isInvulnerable(now, spawnExpiresAt) || isInvulnerable(now, bonusExpiresAt);
}

inline void grantInvulnerability(uint32_t now, uint32_t duration, uint32_t& expiresAt) {
    if (!isInvulnerable(now, expiresAt) || expiresAt - now < duration) {
        expiresAt = now + duration;
    }
}

inline bool rectanglesOverlap(float ax, float ay, float aw, float ah,
                              float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

inline bool movingRectanglesOverlap(float ax0, float ay0, float ax1, float ay1,
                                    float aw, float ah,
                                    float bx0, float by0, float bx1, float by1,
                                    float bw, float bh) {
    if (rectanglesOverlap(ax0, ay0, aw, ah, bx0, by0, bw, bh)) {
        return true;
    }

    float enter = 0;
    float exit = 1;

    const float relativeX = ax0 - bx0;
    const float relativeDX = (ax1 - ax0) - (bx1 - bx0);
    if (relativeDX == 0) {
        if (relativeX <= -aw || relativeX >= bw) {
            return false;
        }
    } else {
        const float tx1 = (-aw - relativeX) / relativeDX;
        const float tx2 = (bw - relativeX) / relativeDX;
        const float xEnter = tx1 < tx2 ? tx1 : tx2;
        const float xExit = tx1 > tx2 ? tx1 : tx2;
        enter = enter > xEnter ? enter : xEnter;
        exit = exit < xExit ? exit : xExit;
        if (enter >= exit) {
            return false;
        }
    }

    const float relativeY = ay0 - by0;
    const float relativeDY = (ay1 - ay0) - (by1 - by0);
    if (relativeDY == 0) {
        return relativeY > -ah && relativeY < bh && enter < exit;
    }

    const float ty1 = (-ah - relativeY) / relativeDY;
    const float ty2 = (bh - relativeY) / relativeDY;
    const float yEnter = ty1 < ty2 ? ty1 : ty2;
    const float yExit = ty1 > ty2 ? ty1 : ty2;
    enter = enter > yEnter ? enter : yEnter;
    exit = exit < yExit ? exit : yExit;
    return enter < exit;
}

inline bool opposingBulletOwners(uint8_t firstOwner, uint8_t secondOwner) {
    return (firstOwner < 2) != (secondOwner < 2);
}

inline void recordPlayerKill(uint16_t playerKills[2], uint8_t owner) {
    if (owner < 2) {
        ++playerKills[owner];
    }
}

inline void recordPlayerKill(uint8_t playerKills[2], uint8_t owner) {
    if (owner < 2) {
        ++playerKills[owner];
    }
}

inline void recordRegularEnemyKill(uint16_t playerKills[2],
                                   uint16_t playerTankKills[2][REGULAR_ENEMY_TYPE_COUNT],
                                   uint32_t playerScores[2], uint8_t owner,
                                   EnemyType type) {
    const uint8_t typeIndex = static_cast<uint8_t>(type);
    if (owner >= 2 || typeIndex >= REGULAR_ENEMY_TYPE_COUNT) {
        return;
    }
    ++playerKills[owner];
    ++playerTankKills[owner][typeIndex];
    playerScores[owner] += enemyKillScore(type);
}

inline void recordBossHit(uint16_t playerBossHits[2], uint32_t playerScores[2],
                          uint8_t owner) {
    if (owner < 2) {
        ++playerBossHits[owner];
        playerScores[owner] += BOSS_HIT_SCORE;
    }
}