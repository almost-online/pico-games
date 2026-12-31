#pragma once

#include <stdint.h>
#include <string.h>

namespace Tron {

constexpr uint8_t GRID_WIDTH = 75;
constexpr uint8_t GRID_HEIGHT = 55;
constexpr uint16_t GRID_CELL_COUNT = GRID_WIDTH * GRID_HEIGHT;
constexpr uint8_t MAX_PLAYERS = 4;
constexpr uint8_t MAX_POWER_UPS = 3;
constexpr uint8_t CELL_OBSTACLE = 0xFF;
constexpr uint32_t TRAIL_CLEAR_DELAY_MS = 500;
constexpr uint32_t SHRINK_START_DELAY_MS = 20000;
constexpr uint32_t SHRINK_STEP_MS = 1500;
constexpr uint16_t AI_FLOOD_LIMIT = 50;

enum class Mode : uint8_t {
    Classic,
    Obstacles,
    Shrink
};

enum class Direction : uint8_t {
    Up,
    Right,
    Down,
    Left,
    None
};

enum class PowerUpType : uint8_t {
    None,
    Energy,
    Phase,
    Eraser
};

struct Settings {
    Mode mode = Mode::Classic;
    uint8_t humans = 1;
    uint8_t bots = 2;
    uint8_t speedLevel = 1;
    uint8_t winsToMatch = 5;
    bool powerUps = true;
};

struct Input {
    Direction direction = Direction::None;
    bool actionDown = false;
    bool actionPressed = false;
};

struct Player {
    uint8_t x = 0;
    uint8_t y = 0;
    uint8_t spawnX = 0;
    uint8_t spawnY = 0;
    Direction direction = Direction::None;
    Direction pendingDirection = Direction::None;
    uint8_t energy = 100;
    uint8_t phaseCharges = 0;
    uint8_t wins = 0;
    bool hasPendingDirection = false;
    bool jumpQueued = false;
    bool alive = false;
    uint32_t lastMoveAt = 0;
    uint32_t clearAt = 0;
};

struct PowerUp {
    uint8_t x = 0;
    uint8_t y = 0;
    PowerUpType type = PowerUpType::None;
    bool active = false;
};

struct GameState {
    Settings settings;
    uint8_t cells[GRID_CELL_COUNT];
    Player players[MAX_PLAYERS];
    PowerUp powerUps[MAX_POWER_UPS];
    uint8_t playerCount = 0;
    uint8_t aliveCount = 0;
    uint8_t roundNumber = 0;
    uint8_t left = 0;
    uint8_t right = GRID_WIDTH - 1;
    uint8_t top = 0;
    uint8_t bottom = GRID_HEIGHT - 1;
    int8_t roundWinner = -1;
    uint32_t randomState = 1;
    uint32_t roundStartedAt = 0;
    uint32_t nextShrinkAt = 0;
    uint32_t lastPowerUpAt = 0;
    bool running = false;
    bool roundFinished = false;
    bool trailClearPending[MAX_PLAYERS] = {};
};

inline uint8_t normalizeBotCount(uint8_t humans, uint8_t bots) {
    humans = humans < 1 ? 1 : (humans > 2 ? 2 : humans);
    if (bots > 2) {
        bots = 2;
    }
    if (humans + bots < 2) {
        bots = 1;
    }
    return bots;
}

inline void normalizeSettings(Settings& settings) {
    settings.humans = settings.humans < 1 ? 1 :
                      (settings.humans > 2 ? 2 : settings.humans);
    settings.bots = normalizeBotCount(settings.humans, settings.bots);
    settings.speedLevel = settings.speedLevel > 2 ? 2 : settings.speedLevel;
    settings.winsToMatch = settings.winsToMatch >= 10 ? 10 : 5;
    if (settings.mode != Mode::Classic && settings.mode != Mode::Obstacles &&
        settings.mode != Mode::Shrink) {
        settings.mode = Mode::Classic;
    }
}

inline uint8_t adjustBotCount(uint8_t humans, uint8_t bots, int8_t delta) {
    humans = humans < 1 ? 1 : (humans > 2 ? 2 : humans);
    bots = normalizeBotCount(humans, bots);
    int adjusted = static_cast<int>(bots) + delta;
    const uint8_t minimum = humans == 1 ? 1 : 0;
    if (adjusted < minimum) {
        adjusted = minimum;
    }
    if (adjusted > 2) {
        adjusted = 2;
    }
    return static_cast<uint8_t>(adjusted);
}

inline uint8_t participantCount(const Settings& settings) {
    return static_cast<uint8_t>(settings.humans + settings.bots);
}

inline uint16_t movementInterval(const Settings& settings, bool turbo) {
    static const uint16_t intervals[] = {115, 95, 75};
    const uint16_t base = intervals[settings.speedLevel > 2 ? 2 : settings.speedLevel];
    return turbo ? static_cast<uint16_t>((base * 10u + 8u) / 17u) : base;
}

inline Direction opposite(Direction direction) {
    switch (direction) {
        case Direction::Up: return Direction::Down;
        case Direction::Right: return Direction::Left;
        case Direction::Down: return Direction::Up;
        case Direction::Left: return Direction::Right;
        case Direction::None: return Direction::None;
    }
    return Direction::None;
}

inline bool isTrail(uint8_t cell) {
    return cell >= 1 && cell <= MAX_PLAYERS;
}

inline uint16_t cellIndex(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(y) * GRID_WIDTH + x;
}

inline uint32_t nextRandom(GameState& state) {
    state.randomState = state.randomState * 1664525u + 1013904223u;
    return state.randomState;
}

inline uint8_t randomInRange(GameState& state, uint8_t minimum, uint8_t maximum) {
    const uint8_t span = static_cast<uint8_t>(maximum - minimum + 1);
    return static_cast<uint8_t>(minimum + (nextRandom(state) % span));
}

inline bool inBounds(const GameState& state, int x, int y) {
    return x > state.left && x < state.right && y > state.top && y < state.bottom;
}

inline bool isSpawnProtected(uint8_t x, uint8_t y) {
    static const uint8_t spawnX[] = {6, 68, 37, 37};
    static const uint8_t spawnY[] = {27, 27, 6, 48};
    for (uint8_t index = 0; index < MAX_PLAYERS; ++index) {
        const int dx = static_cast<int>(x) - spawnX[index];
        const int dy = static_cast<int>(y) - spawnY[index];
        const int manhattan = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (manhattan < 7) {
            return true;
        }
    }
    return false;
}

inline bool blockedForPlayer(const GameState& state, uint8_t playerId,
                             int x, int y) {
    if (!inBounds(state, x, y)) {
        return true;
    }
    const uint16_t index = cellIndex(static_cast<uint8_t>(x),
                                     static_cast<uint8_t>(y));
    if (state.cells[index] != 0) {
        return true;
    }
    for (uint8_t other = 0; other < state.playerCount; ++other) {
        if (other != playerId && state.players[other].alive &&
            state.players[other].x == x && state.players[other].y == y) {
            return true;
        }
    }
    return false;
}

inline void generateObstacles(GameState& state) {
    const uint16_t target = GRID_CELL_COUNT * 12u / 100u;
    uint16_t placed = 0;
    uint16_t attempts = 0;
    while (placed < target && attempts++ < 25000) {
        const uint8_t x = randomInRange(state, 2, GRID_WIDTH - 3);
        const uint8_t y = randomInRange(state, 2, GRID_HEIGHT - 3);
        const uint8_t mirrorX = static_cast<uint8_t>(GRID_WIDTH - 1 - x);
        const uint8_t mirrorY = static_cast<uint8_t>(GRID_HEIGHT - 1 - y);
        if (isSpawnProtected(x, y) || isSpawnProtected(mirrorX, mirrorY) ||
            state.cells[cellIndex(x, y)] != 0 ||
            state.cells[cellIndex(mirrorX, mirrorY)] != 0) {
            continue;
        }
        state.cells[cellIndex(x, y)] = CELL_OBSTACLE;
        ++placed;
        if (mirrorX != x || mirrorY != y) {
            state.cells[cellIndex(mirrorX, mirrorY)] = CELL_OBSTACLE;
            ++placed;
        }
    }
}

inline void startRound(GameState& state, uint32_t now) {
    memset(state.cells, 0, sizeof(state.cells));
    memset(state.powerUps, 0, sizeof(state.powerUps));
    state.left = 0;
    state.right = GRID_WIDTH - 1;
    state.top = 0;
    state.bottom = GRID_HEIGHT - 1;
    for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
        state.cells[cellIndex(x, 0)] = CELL_OBSTACLE;
        state.cells[cellIndex(x, GRID_HEIGHT - 1)] = CELL_OBSTACLE;
    }
    for (uint8_t y = 1; y < GRID_HEIGHT - 1; ++y) {
        state.cells[cellIndex(0, y)] = CELL_OBSTACLE;
        state.cells[cellIndex(GRID_WIDTH - 1, y)] = CELL_OBSTACLE;
    }
    if (state.settings.mode == Mode::Obstacles) {
        generateObstacles(state);
    }

    static const uint8_t spawnX[] = {6, 68, 37, 37};
    static const uint8_t spawnY[] = {27, 27, 6, 48};
    static const Direction spawnDirection[] = {
        Direction::Right, Direction::Left, Direction::Down, Direction::Up};
    state.aliveCount = state.playerCount;
    for (uint8_t id = 0; id < MAX_PLAYERS; ++id) {
        const uint8_t wins = state.players[id].wins;
        state.trailClearPending[id] = false;
        Player player;
        player.wins = wins;
        if (id < state.playerCount) {
            player.x = player.spawnX = spawnX[id];
            player.y = player.spawnY = spawnY[id];
            player.direction = spawnDirection[id];
            player.energy = 100;
            player.alive = true;
            player.lastMoveAt = now;
            state.cells[cellIndex(player.x, player.y)] = id + 1;
        }
        state.players[id] = player;
    }
    state.roundNumber = state.roundNumber == 255 ? 1 : state.roundNumber + 1;
    state.roundWinner = -1;
    state.roundFinished = false;
    state.running = false;
    state.roundStartedAt = now;
    state.nextShrinkAt = now + SHRINK_START_DELAY_MS;
    state.lastPowerUpAt = now;
}

inline void beginMatch(GameState& state, Settings settings,
                       uint32_t seed, uint32_t now) {
    state = GameState{};
    normalizeSettings(settings);
    state.settings = settings;
    state.playerCount = participantCount(settings);
    state.randomState = seed == 0 ? 1 : seed;
    startRound(state, now);
}

inline void beginRound(GameState& state, uint32_t now) {
    state.running = true;
    state.roundStartedAt = now;
    state.nextShrinkAt = now + SHRINK_START_DELAY_MS;
    state.lastPowerUpAt = now;
    for (uint8_t id = 0; id < state.playerCount; ++id) {
        state.players[id].lastMoveAt = now;
    }
}

inline void requestTurn(GameState& state, uint8_t playerId,
                        Direction direction) {
    if (playerId >= state.playerCount || direction == Direction::None) {
        return;
    }
    Player& player = state.players[playerId];
    if (!player.alive || direction == opposite(player.direction)) {
        return;
    }
    if (direction == player.direction) {
        player.hasPendingDirection = false;
        return;
    }
    player.pendingDirection = direction;
    player.hasPendingDirection = true;
}

inline void clearHalfTrails(GameState& state) {
    uint16_t trailCount = 0;
    for (uint16_t index = 0; index < GRID_CELL_COUNT; ++index) {
        if (isTrail(state.cells[index])) {
            ++trailCount;
        }
    }
    uint16_t removeCount = trailCount / 2;
    for (uint16_t index = 0; index < GRID_CELL_COUNT && removeCount > 0; ++index) {
        if (isTrail(state.cells[index])) {
            state.cells[index] = 0;
            --removeCount;
        }
    }
}

inline void applyPowerUp(GameState& state, uint8_t playerId, PowerUpType type) {
    if (playerId >= state.playerCount) {
        return;
    }
    Player& player = state.players[playerId];
    switch (type) {
        case PowerUpType::Energy:
            player.energy = 100;
            break;
        case PowerUpType::Phase:
            if (player.phaseCharges < 3) {
                ++player.phaseCharges;
            }
            break;
        case PowerUpType::Eraser:
            clearHalfTrails(state);
            break;
        case PowerUpType::None:
            break;
    }
}

inline void collectPowerUp(GameState& state, uint8_t playerId,
                           uint8_t x, uint8_t y) {
    for (uint8_t index = 0; index < MAX_POWER_UPS; ++index) {
        PowerUp& powerUp = state.powerUps[index];
        if (powerUp.active && powerUp.x == x && powerUp.y == y) {
            applyPowerUp(state, playerId, powerUp.type);
            powerUp.active = false;
            return;
        }
    }
}

inline void eliminatePlayer(GameState& state, uint8_t playerId, uint32_t now) {
    Player& player = state.players[playerId];
    if (!player.alive) {
        return;
    }
    player.alive = false;
    player.clearAt = now + TRAIL_CLEAR_DELAY_MS;
    state.trailClearPending[playerId] = true;
    if (state.aliveCount > 0) {
        --state.aliveCount;
    }
}

inline void finishRoundIfNeeded(GameState& state) {
    if (state.aliveCount > 1 || state.roundFinished) {
        return;
    }
    state.roundFinished = true;
    state.running = false;
    for (uint8_t id = 0; id < state.playerCount; ++id) {
        if (state.players[id].alive) {
            state.roundWinner = static_cast<int8_t>(id);
            if (state.players[id].wins < 255) {
                ++state.players[id].wins;
            }
            break;
        }
    }
}

inline void clearExpiredTrails(GameState& state, uint32_t now) {
    for (uint8_t id = 0; id < state.playerCount; ++id) {
        Player& player = state.players[id];
        if (!player.alive && state.trailClearPending[id] &&
            static_cast<int32_t>(now - player.clearAt) >= 0) {
            const uint8_t trail = id + 1;
            for (uint16_t index = 0; index < GRID_CELL_COUNT; ++index) {
                if (state.cells[index] == trail) {
                    state.cells[index] = 0;
                }
            }
            state.trailClearPending[id] = false;
        }
    }
}

inline uint8_t reachableCells(const GameState& state, uint8_t playerId,
                              uint8_t startX, uint8_t startY) {
    uint8_t visited[(GRID_CELL_COUNT + 7) / 8] = {};
    uint16_t queue[AI_FLOOD_LIMIT];
    uint8_t head = 0;
    uint8_t tail = 0;
    const uint16_t start = cellIndex(startX, startY);
    visited[start >> 3] |= static_cast<uint8_t>(1u << (start & 7));
    queue[tail++] = start;
    static const int8_t dx[] = {0, 1, 0, -1};
    static const int8_t dy[] = {-1, 0, 1, 0};
    while (head < tail && tail < AI_FLOOD_LIMIT) {
        const uint16_t current = queue[head++];
        const uint8_t x = current % GRID_WIDTH;
        const uint8_t y = current / GRID_WIDTH;
        for (uint8_t direction = 0; direction < 4 && tail < AI_FLOOD_LIMIT;
             ++direction) {
            const int nextX = static_cast<int>(x) + dx[direction];
            const int nextY = static_cast<int>(y) + dy[direction];
            if (blockedForPlayer(state, playerId, nextX, nextY)) {
                continue;
            }
            const uint16_t next = cellIndex(static_cast<uint8_t>(nextX),
                                            static_cast<uint8_t>(nextY));
            const uint8_t mask = static_cast<uint8_t>(1u << (next & 7));
            if ((visited[next >> 3] & mask) == 0) {
                visited[next >> 3] |= mask;
                queue[tail++] = next;
            }
        }
    }
    return tail;
}

inline Direction directionFromIndex(uint8_t index) {
    static const Direction directions[] = {
        Direction::Up, Direction::Right, Direction::Down, Direction::Left};
    return directions[index & 3];
}

inline void directionDelta(Direction direction, int& dx, int& dy) {
    dx = 0;
    dy = 0;
    switch (direction) {
        case Direction::Up: dy = -1; break;
        case Direction::Right: dx = 1; break;
        case Direction::Down: dy = 1; break;
        case Direction::Left: dx = -1; break;
        case Direction::None: break;
    }
}

inline Direction chooseAiDirection(const GameState& state, uint8_t playerId) {
    if (playerId >= state.playerCount || !state.players[playerId].alive) {
        return Direction::None;
    }
    const Player& player = state.players[playerId];
    uint8_t bestScore = 0;
    Direction best = player.direction;
    bool found = false;
    for (uint8_t index = 0; index < 4; ++index) {
        const Direction direction = directionFromIndex(index);
        if (direction == opposite(player.direction)) {
            continue;
        }
        int dx;
        int dy;
        directionDelta(direction, dx, dy);
        const int nextX = static_cast<int>(player.x) + dx;
        const int nextY = static_cast<int>(player.y) + dy;
        if (blockedForPlayer(state, playerId, nextX, nextY)) {
            continue;
        }
        uint8_t score = reachableCells(state, playerId,
                                       static_cast<uint8_t>(nextX),
                                       static_cast<uint8_t>(nextY));
        if (direction == player.direction && score < 250) {
            ++score;
        }
        if (!found || score > bestScore) {
            bestScore = score;
            best = direction;
            found = true;
        }
    }
    return found ? best : player.direction;
}

inline bool botShouldBoost(const GameState& state, uint8_t playerId) {
    const Player& player = state.players[playerId];
    if (player.energy < 30) {
        return false;
    }
    int dx;
    int dy;
    directionDelta(player.direction, dx, dy);
    for (uint8_t other = 0; other < state.playerCount; ++other) {
        if (other == playerId || !state.players[other].alive) {
            continue;
        }
        const Player& rival = state.players[other];
        const int ahead = (static_cast<int>(rival.x) - player.x) * dx +
                          (static_cast<int>(rival.y) - player.y) * dy;
        const int side = (static_cast<int>(rival.x) - player.x) * dy -
                         (static_cast<int>(rival.y) - player.y) * dx;
        if (ahead >= 3 && ahead <= 10 && side >= -1 && side <= 1) {
            return true;
        }
    }
    return false;
}

inline bool nearRivalTrail(const GameState& state, uint8_t playerId) {
    const Player& player = state.players[playerId];
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            const int x = player.x + dx;
            const int y = player.y + dy;
            if (x < 0 || y < 0 || x >= GRID_WIDTH || y >= GRID_HEIGHT) {
                continue;
            }
            const uint8_t cell = state.cells[cellIndex(x, y)];
            if (isTrail(cell) && cell != playerId + 1) {
                return true;
            }
        }
    }
    return false;
}

inline void spawnPowerUp(GameState& state) {
    uint8_t slot = MAX_POWER_UPS;
    for (uint8_t index = 0; index < MAX_POWER_UPS; ++index) {
        if (!state.powerUps[index].active) {
            slot = index;
            break;
        }
    }
    if (slot == MAX_POWER_UPS) {
        return;
    }
    for (uint8_t attempt = 0; attempt < 96; ++attempt) {
        const uint8_t x = randomInRange(state, state.left + 1, state.right - 1);
        const uint8_t y = randomInRange(state, state.top + 1, state.bottom - 1);
        if (state.cells[cellIndex(x, y)] != 0) {
            continue;
        }
        bool occupied = false;
        for (uint8_t id = 0; id < state.playerCount; ++id) {
            if (state.players[id].alive && state.players[id].x == x &&
                state.players[id].y == y) {
                occupied = true;
                break;
            }
        }
        if (occupied) {
            continue;
        }
        PowerUp& powerUp = state.powerUps[slot];
        powerUp.x = x;
        powerUp.y = y;
        powerUp.type = static_cast<PowerUpType>(1 + nextRandom(state) % 3);
        powerUp.active = true;
        return;
    }
}

inline void processShrink(GameState& state, uint32_t now) {
    if (state.settings.mode != Mode::Shrink) {
        return;
    }
    while (static_cast<int32_t>(now - state.nextShrinkAt) >= 0) {
        if (state.right - state.left <= 4 || state.bottom - state.top <= 4) {
            state.nextShrinkAt += SHRINK_STEP_MS;
            break;
        }
        ++state.left;
        --state.right;
        ++state.top;
        --state.bottom;
        for (uint8_t x = state.left; x <= state.right; ++x) {
            state.cells[cellIndex(x, state.top)] = CELL_OBSTACLE;
            state.cells[cellIndex(x, state.bottom)] = CELL_OBSTACLE;
        }
        for (uint8_t y = state.top; y <= state.bottom; ++y) {
            state.cells[cellIndex(state.left, y)] = CELL_OBSTACLE;
            state.cells[cellIndex(state.right, y)] = CELL_OBSTACLE;
        }
        for (uint8_t id = 0; id < state.playerCount; ++id) {
            const Player& player = state.players[id];
            if (player.alive &&
                (player.x <= state.left || player.x >= state.right ||
                 player.y <= state.top || player.y >= state.bottom)) {
                eliminatePlayer(state, id, now);
            }
        }
        state.nextShrinkAt += SHRINK_STEP_MS;
        finishRoundIfNeeded(state);
        if (state.roundFinished) {
            break;
        }
    }
}

inline void movePlayer(GameState& state, uint8_t playerId, bool turbo,
                       uint32_t now) {
    Player& player = state.players[playerId];
    if (player.hasPendingDirection) {
        if (player.pendingDirection != opposite(player.direction)) {
            player.direction = player.pendingDirection;
        }
        player.hasPendingDirection = false;
    }
    int dx;
    int dy;
    directionDelta(player.direction, dx, dy);
    const bool phaseJump = player.jumpQueued && player.phaseCharges > 0;
    player.jumpQueued = false;
    const int distance = phaseJump ? 2 : 1;
    const int nextX = static_cast<int>(player.x) + dx * distance;
    const int nextY = static_cast<int>(player.y) + dy * distance;
    if (phaseJump) {
        --player.phaseCharges;
    }
    if (blockedForPlayer(state, playerId, nextX, nextY)) {
        eliminatePlayer(state, playerId, now);
        finishRoundIfNeeded(state);
        return;
    }

    player.x = static_cast<uint8_t>(nextX);
    player.y = static_cast<uint8_t>(nextY);
    state.cells[cellIndex(player.x, player.y)] = playerId + 1;
    collectPowerUp(state, playerId, player.x, player.y);
    if (turbo) {
        player.energy = player.energy > 3 ? player.energy - 3 : 0;
    } else {
        const uint8_t recovery = nearRivalTrail(state, playerId) ? 3 : 2;
        player.energy = player.energy + recovery > 100
                            ? 100
                            : static_cast<uint8_t>(player.energy + recovery);
    }
}

inline void updateGame(GameState& state, const Input inputs[MAX_PLAYERS],
                       uint32_t now) {
    clearExpiredTrails(state, now);
    if (!state.running || state.roundFinished) {
        return;
    }
    for (uint8_t id = 0; id < state.settings.humans; ++id) {
        requestTurn(state, id, inputs[id].direction);
        if (inputs[id].actionPressed && state.players[id].phaseCharges > 0) {
            state.players[id].jumpQueued = true;
        }
    }
    processShrink(state, now);
    if (state.roundFinished) {
        return;
    }
    if (state.settings.powerUps && now - state.lastPowerUpAt >= 10000) {
        state.lastPowerUpAt = now;
        spawnPowerUp(state);
    }

    for (uint8_t id = 0; id < state.playerCount; ++id) {
        Player& player = state.players[id];
        if (!player.alive) {
            continue;
        }
        const bool bot = id >= state.settings.humans;
        if (bot && now - player.lastMoveAt >=
                       movementInterval(state.settings, false)) {
            requestTurn(state, id, chooseAiDirection(state, id));
        }
        const bool turbo = bot ? botShouldBoost(state, id)
                               : inputs[id].actionDown;
        const bool canTurbo = turbo && player.energy > 0;
        const uint16_t interval = movementInterval(state.settings, canTurbo);
        if (now - player.lastMoveAt < interval) {
            continue;
        }
        player.lastMoveAt = now;
        movePlayer(state, id, canTurbo, now);
        if (state.roundFinished) {
            break;
        }
    }
    finishRoundIfNeeded(state);
}

}  // namespace Tron