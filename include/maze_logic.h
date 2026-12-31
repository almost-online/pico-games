#pragma once

#include <stdint.h>

namespace MazeRunner {

constexpr uint8_t GRID_WIDTH = 29;
constexpr uint8_t GRID_HEIGHT = 21;
constexpr uint16_t CELL_COUNT = GRID_WIDTH * GRID_HEIGHT;
constexpr uint8_t PLAYER_COUNT = 2;
constexpr uint8_t MAX_ITEMS = 32;
constexpr uint8_t COMPASS_PATH_STEPS = 6;
constexpr uint8_t SERIES_WINS = 5;
constexpr uint16_t CELL_PIXELS = 10;
constexpr uint16_t FIXED_ONE = 4;
constexpr uint16_t CELL_FIXED = CELL_PIXELS * FIXED_ONE;
constexpr uint16_t PLAYER_RADIUS = 3 * FIXED_ONE;
constexpr uint32_t TAG_MATCH_MS = 90000;

enum class Mode : uint8_t { TreasureRace, CatMouse };
enum class Opponent : uint8_t { Cpu, LocalPlayer };
enum class Difficulty : uint8_t { Easy, Normal, Hard };
enum class Direction : uint8_t { None, Up, Right, Down, Left };
enum class ItemType : uint8_t { Coin, Boost };

enum Event : uint8_t {
    EventNone = 0,
    EventCoin = 1 << 0,
    EventBoost = 1 << 1,
    EventCompass = 1 << 2,
    EventTrap = 1 << 3,
    EventDash = 1 << 4,
    EventTag = 1 << 5,
    EventRoundEnd = 1 << 6
};

struct Settings {
    Mode mode = Mode::TreasureRace;
    Opponent opponent = Opponent::Cpu;
    Difficulty difficulty = Difficulty::Normal;
    bool fogOfWar = false;
};

struct Input {
    Direction direction = Direction::None;
    bool actionPressed = false;
};

struct Player {
    int32_t x = 0;
    int32_t y = 0;
    Direction direction = Direction::Right;
    uint16_t score = 0;
    uint8_t wins = 0;
    bool isMouse = false;
    uint32_t frozenUntil = 0;
    uint32_t boostUntil = 0;
    uint32_t dashUntil = 0;
    uint32_t slowUntil = 0;
    uint32_t abilityReadyAt = 0;
};

struct Item {
    uint8_t x = 0;
    uint8_t y = 0;
    ItemType type = ItemType::Coin;
    bool active = false;
};

struct GameState {
    Settings settings;
    bool walls[GRID_HEIGHT][GRID_WIDTH] = {};
    Player players[PLAYER_COUNT];
    Item items[MAX_ITEMS];
    uint8_t itemCount = 0;
    int8_t winner = -1;
    bool matchEnded = false;
    uint32_t startedAt = 0;
    uint32_t lastUpdateAt = 0;
    uint32_t lastPassiveScoreAt = 0;
    uint32_t lastAiAt = 0;
    uint32_t rngState = 1;
    uint32_t tagCooldownUntil = 0;
    uint32_t trapUntil = 0;
    uint8_t trapX = 0;
    uint8_t trapY = 0;
    bool trapActive = false;
    uint8_t events = EventNone;
    uint8_t compassCount[PLAYER_COUNT] = {};
    uint8_t compassX[PLAYER_COUNT][COMPASS_PATH_STEPS] = {};
    uint8_t compassY[PLAYER_COUNT][COMPASS_PATH_STEPS] = {};
    uint32_t compassUntil[PLAYER_COUNT] = {};
};

inline uint16_t cellIndex(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(y) * GRID_WIDTH + x;
}

inline bool inBounds(int x, int y) {
    return x >= 0 && y >= 0 && x < GRID_WIDTH && y < GRID_HEIGHT;
}

inline bool wallAt(const GameState& game, int x, int y) {
    return !inBounds(x, y) || game.walls[y][x];
}

inline int directionX(Direction direction) {
    switch (direction) {
        case Direction::Right: return 1;
        case Direction::Left: return -1;
        default: return 0;
    }
}

inline int directionY(Direction direction) {
    switch (direction) {
        case Direction::Down: return 1;
        case Direction::Up: return -1;
        default: return 0;
    }
}

inline Direction directionBetween(int x1, int y1, int x2, int y2) {
    if (x2 > x1) return Direction::Right;
    if (x2 < x1) return Direction::Left;
    if (y2 > y1) return Direction::Down;
    if (y2 < y1) return Direction::Up;
    return Direction::None;
}

inline uint32_t nextRandom(GameState& game) {
    uint32_t value = game.rngState;
    if (value == 0) value = 0x6D2B79F5u;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game.rngState = value;
    return value;
}

inline uint8_t randomDirectionIndex(GameState& game) {
    return static_cast<uint8_t>(nextRandom(game) & 3u);
}

inline void generateMaze(GameState& game, uint32_t seed) {
    game.rngState = seed ? seed : 1;
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            game.walls[y][x] = true;
        }
    }

    static const int8_t stepX[4] = {0, 2, 0, -2};
    static const int8_t stepY[4] = {-2, 0, 2, 0};
    uint16_t stack[CELL_COUNT];
    uint16_t top = 0;
    const uint8_t startX = 1;
    const uint8_t startY = 1;
    game.walls[startY][startX] = false;
    stack[top++] = cellIndex(startX, startY);

    while (top > 0) {
        const uint16_t current = stack[top - 1];
        const int x = current % GRID_WIDTH;
        const int y = current / GRID_WIDTH;
        uint8_t candidates[4];
        uint8_t candidateCount = 0;
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int nx = x + stepX[direction];
            const int ny = y + stepY[direction];
            if (nx > 0 && nx < 28 && ny > 0 && ny < 20 &&
                game.walls[ny][nx]) {
                candidates[candidateCount++] = direction;
            }
        }
        if (candidateCount == 0) {
            --top;
            continue;
        }
        const uint8_t direction = candidates[nextRandom(game) % candidateCount];
        const int nx = x + stepX[direction];
        const int ny = y + stepY[direction];
        game.walls[y + stepY[direction] / 2][x + stepX[direction] / 2] = false;
        game.walls[ny][nx] = false;
        stack[top++] = cellIndex(static_cast<uint8_t>(nx), static_cast<uint8_t>(ny));
    }

    // Keep the 27% braid rate while removing matching walls in mirrored pairs.
    for (uint8_t y = 1; y < 20; ++y) {
        for (uint8_t x = 1; x < 28; ++x) {
            const uint8_t mirrorX = static_cast<uint8_t>(28 - x);
            const uint8_t mirrorY = static_cast<uint8_t>(20 - y);
            if (!game.walls[y][x] || !game.walls[mirrorY][mirrorX]) {
                game.walls[y][x] = false;
                game.walls[mirrorY][mirrorX] = false;
            }
        }
    }

    uint16_t braidWalls[CELL_COUNT];
    uint16_t braidCount = 0;
    for (uint8_t y = 1; y < 20; ++y) {
        for (uint8_t x = 1; x < 28; ++x) {
            const uint8_t mirrorX = static_cast<uint8_t>(28 - x);
            const uint8_t mirrorY = static_cast<uint8_t>(20 - y);
            if (cellIndex(x, y) > cellIndex(mirrorX, mirrorY)) continue;
            if (!game.walls[y][x]) continue;
            const bool horizontalPartition = (x & 1u) == 0 && (y & 1u) != 0 &&
                !game.walls[y][x - 1] && !game.walls[y][x + 1];
            const bool verticalPartition = (y & 1u) == 0 && (x & 1u) != 0 &&
                !game.walls[y - 1][x] && !game.walls[y + 1][x];
            if (horizontalPartition || verticalPartition) {
                braidWalls[braidCount++] = cellIndex(x, y);
            }
        }
    }
    const uint16_t targetBraids = static_cast<uint16_t>(braidCount * 27u / 100u);
    for (uint16_t removed = 0; removed < targetBraids && braidCount > 0; ++removed) {
        const uint16_t selected = static_cast<uint16_t>(nextRandom(game) % braidCount);
        const uint16_t index = braidWalls[selected];
        game.walls[index / GRID_WIDTH][index % GRID_WIDTH] = false;
        const uint8_t mirrorX = static_cast<uint8_t>(28 - index % GRID_WIDTH);
        const uint8_t mirrorY = static_cast<uint8_t>(20 - index / GRID_WIDTH);
        game.walls[mirrorY][mirrorX] = false;
        braidWalls[selected] = braidWalls[--braidCount];
    }

    uint8_t targetX = 1;
    uint8_t targetY = 1;
    uint16_t nearestDistance = 0xFFFF;
    for (uint8_t y = 1; y < 20; ++y) {
        for (uint8_t x = 1; x < 28; ++x) {
            if (game.walls[y][x]) continue;
            const uint16_t distance = static_cast<uint16_t>(
                (x > 14 ? x - 14 : 14 - x) + (y > 10 ? y - 10 : 10 - y));
            if (distance < nearestDistance) {
                nearestDistance = distance;
                targetX = x;
                targetY = y;
            }
        }
    }
    int x = 14;
    int y = 10;
    game.walls[y][x] = false;
    while (x != targetX) {
        x += x < targetX ? 1 : -1;
        game.walls[y][x] = false;
    }
    while (y != targetY) {
        y += y < targetY ? 1 : -1;
        game.walls[y][x] = false;
    }
    for (uint8_t row = 1; row < 20; ++row) {
        for (uint8_t column = 1; column < 28; ++column) {
            const uint8_t mirrorX = static_cast<uint8_t>(28 - column);
            const uint8_t mirrorY = static_cast<uint8_t>(20 - row);
            if (!game.walls[row][column] || !game.walls[mirrorY][mirrorX]) {
                game.walls[row][column] = false;
                game.walls[mirrorY][mirrorX] = false;
            }
        }
    }
}

inline bool canOccupy(const GameState& game, int32_t x, int32_t y) {
    const int32_t radius = PLAYER_RADIUS;
    const int left = (x - radius) / CELL_FIXED;
    const int right = (x + radius) / CELL_FIXED;
    const int top = (y - radius) / CELL_FIXED;
    const int bottom = (y + radius) / CELL_FIXED;
    return !wallAt(game, left, top) && !wallAt(game, right, top) &&
           !wallAt(game, left, bottom) && !wallAt(game, right, bottom);
}

inline uint8_t cellX(int32_t x) {
    return static_cast<uint8_t>(x < 0 ? 0 : (x / CELL_FIXED >= GRID_WIDTH
        ? GRID_WIDTH - 1 : x / CELL_FIXED));
}

inline uint8_t cellY(int32_t y) {
    return static_cast<uint8_t>(y < 0 ? 0 : (y / CELL_FIXED >= GRID_HEIGHT
        ? GRID_HEIGHT - 1 : y / CELL_FIXED));
}

inline int16_t wrappedCenterOffset(int32_t coordinate) {
    int32_t offset = CELL_FIXED / 2 - (coordinate % CELL_FIXED);
    if (offset > CELL_FIXED / 2) offset -= CELL_FIXED;
    if (offset < -CELL_FIXED / 2) offset += CELL_FIXED;
    return static_cast<int16_t>(offset);
}

inline void movePlayer(GameState& game, Player& player, Direction direction,
                       uint32_t now, uint32_t deltaMs) {
    if (direction == Direction::None ||
        static_cast<int32_t>(now - player.frozenUntil) < 0) return;
    player.direction = direction;
    uint16_t speed = player.isMouse ? 64 : 69;
    if (static_cast<int32_t>(now - player.boostUntil) < 0) speed = speed * 135 / 100;
    if (static_cast<int32_t>(now - player.dashUntil) < 0) speed = speed * 205 / 100;
    if (game.settings.mode == Mode::CatMouse && !player.isMouse &&
        static_cast<int32_t>(now - player.slowUntil) < 0) speed = speed / 2;
    int32_t distance = static_cast<int32_t>(speed * deltaMs * FIXED_ONE / 1000u);
    if (distance < 1) distance = 1;
    const int32_t dx = directionX(direction) * distance;
    const int32_t dy = directionY(direction) * distance;
    const int32_t nextX = player.x + dx;
    const int32_t nextY = player.y + dy;
    if (canOccupy(game, nextX, nextY)) {
        player.x = nextX;
        player.y = nextY;
        return;
    }

    const int32_t lateral = directionX(direction) == 0 ? player.x : player.y;
    const int16_t align = wrappedCenterOffset(lateral);
    if (align == 0 || align > 3 * FIXED_ONE || align < -3 * FIXED_ONE) return;
    const int32_t centeredX = directionX(direction) == 0 ? nextX + align : nextX;
    const int32_t centeredY = directionX(direction) == 0 ? nextY : nextY + align;
    if (canOccupy(game, centeredX, centeredY)) {
        player.x = centeredX;
        player.y = centeredY;
        return;
    }
    const int step = align > 0 ? 1 : -1;
    for (int16_t adjustment = step; adjustment != align + step; adjustment += step) {
        const int32_t adjustedX = directionX(direction) == 0
            ? nextX + adjustment : nextX;
        const int32_t adjustedY = directionX(direction) == 0
            ? nextY : nextY + adjustment;
        if (canOccupy(game, adjustedX, adjustedY)) {
            player.x = adjustedX;
            player.y = adjustedY;
            return;
        }
    }
}

inline uint8_t findPath(const GameState& game, uint8_t startX, uint8_t startY,
                        uint8_t goalX, uint8_t goalY, uint8_t* pathX,
                        uint8_t* pathY, uint8_t maxSteps) {
    if (wallAt(game, startX, startY) || wallAt(game, goalX, goalY)) return 0;
    if (startX == goalX && startY == goalY) return 0;
    uint16_t queue[CELL_COUNT];
    uint16_t parent[CELL_COUNT];
    uint16_t reversePath[CELL_COUNT];
    bool visited[CELL_COUNT] = {};
    for (uint16_t index = 0; index < CELL_COUNT; ++index) parent[index] = 0xFFFF;
    uint16_t head = 0;
    uint16_t tail = 0;
    const uint16_t start = cellIndex(startX, startY);
    const uint16_t goal = cellIndex(goalX, goalY);
    queue[tail++] = start;
    visited[start] = true;
    static const int8_t dx[4] = {0, 1, 0, -1};
    static const int8_t dy[4] = {-1, 0, 1, 0};
    while (head < tail && !visited[goal]) {
        const uint16_t current = queue[head++];
        const int x = current % GRID_WIDTH;
        const int y = current / GRID_WIDTH;
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int nx = x + dx[direction];
            const int ny = y + dy[direction];
            if (wallAt(game, nx, ny)) continue;
            const uint16_t neighbor = cellIndex(static_cast<uint8_t>(nx),
                                                static_cast<uint8_t>(ny));
            if (visited[neighbor]) continue;
            visited[neighbor] = true;
            parent[neighbor] = current;
            queue[tail++] = neighbor;
        }
    }
    if (!visited[goal]) return 0;

    uint16_t length = 0;
    for (uint16_t current = goal; current != start && length < CELL_COUNT;
         current = parent[current]) {
        if (parent[current] == 0xFFFF) return 0;
        reversePath[length++] = current;
    }
    const uint16_t copied = length < maxSteps ? length : maxSteps;
    for (uint16_t index = 0; index < copied; ++index) {
        const uint16_t step = reversePath[length - index - 1];
        pathX[index] = static_cast<uint8_t>(step % GRID_WIDTH);
        pathY[index] = static_cast<uint8_t>(step / GRID_WIDTH);
    }
    return static_cast<uint8_t>(copied);
}

inline uint16_t distanceMap(const GameState& game, uint8_t startX, uint8_t startY,
                            uint16_t* distances) {
    uint16_t queue[CELL_COUNT];
    for (uint16_t index = 0; index < CELL_COUNT; ++index) distances[index] = 0xFFFF;
    if (wallAt(game, startX, startY)) return 0;
    uint16_t head = 0;
    uint16_t tail = 0;
    const uint16_t start = cellIndex(startX, startY);
    queue[tail++] = start;
    distances[start] = 0;
    static const int8_t dx[4] = {0, 1, 0, -1};
    static const int8_t dy[4] = {-1, 0, 1, 0};
    while (head < tail) {
        const uint16_t current = queue[head++];
        const int x = current % GRID_WIDTH;
        const int y = current / GRID_WIDTH;
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int nx = x + dx[direction];
            const int ny = y + dy[direction];
            if (wallAt(game, nx, ny)) continue;
            const uint16_t neighbor = cellIndex(static_cast<uint8_t>(nx),
                                                static_cast<uint8_t>(ny));
            if (distances[neighbor] != 0xFFFF) continue;
            distances[neighbor] = static_cast<uint16_t>(distances[current] + 1);
            queue[tail++] = neighbor;
        }
    }
    return tail;
}

inline void placeItems(GameState& game) {
    game.itemCount = 0;
    const uint8_t desiredCoins = 24;
    const uint8_t desiredBoosts = 4;
    for (uint8_t typeIndex = 0; typeIndex < 2; ++typeIndex) {
        const uint8_t amount = typeIndex == 0 ? desiredCoins : desiredBoosts;
        for (uint8_t itemIndex = 0; itemIndex < amount && game.itemCount < MAX_ITEMS;
             ++itemIndex) {
            for (uint16_t attempt = 0; attempt < 400; ++attempt) {
                const uint8_t x = static_cast<uint8_t>(1 + nextRandom(game) % 27);
                const uint8_t y = static_cast<uint8_t>(1 + nextRandom(game) % 19);
                if (game.walls[y][x] || (x == 14 && y == 10) ||
                    (x <= 2 && y <= 2) || (x >= 26 && y >= 18)) continue;
                bool occupied = false;
                for (uint8_t existing = 0; existing < game.itemCount; ++existing) {
                    if (game.items[existing].x == x && game.items[existing].y == y) {
                        occupied = true;
                        break;
                    }
                }
                if (occupied) continue;
                Item& item = game.items[game.itemCount++];
                item.x = x;
                item.y = y;
                item.type = typeIndex == 0 ? ItemType::Coin : ItemType::Boost;
                item.active = true;
                break;
            }
        }
    }
}

inline void beginMatch(GameState& game, const Settings& settings,
                       uint32_t seed, uint32_t now) {
    game = GameState{};
    game.settings = settings;
    game.startedAt = now;
    game.lastUpdateAt = now;
    game.lastPassiveScoreAt = now;
    game.lastAiAt = now;
    generateMaze(game, seed);
    game.players[0].x = (1 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[0].y = (1 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[0].direction = Direction::Right;
    game.players[0].isMouse = settings.mode == Mode::CatMouse;
    game.players[1].x = (27 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[1].y = (19 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[1].direction = Direction::Left;
    game.players[1].isMouse = false;
    placeItems(game);
}

inline void beginNextRound(GameState& game, uint32_t seed, uint32_t now) {
    const Settings settings = game.settings;
    const uint16_t scores[PLAYER_COUNT] = {game.players[0].score, game.players[1].score};
    const uint8_t wins[PLAYER_COUNT] = {game.players[0].wins, game.players[1].wins};
    beginMatch(game, settings, seed, now);
    for (uint8_t player = 0; player < PLAYER_COUNT; ++player) {
        game.players[player].score = scores[player];
        game.players[player].wins = wins[player];
    }
}

inline bool isHuman(const GameState& game, uint8_t player) {
    return player == 0 || game.settings.opponent == Opponent::LocalPlayer;
}

inline Direction randomOpenDirection(GameState& game, uint8_t x, uint8_t y) {
    static const int8_t dx[4] = {0, 1, 0, -1};
    static const int8_t dy[4] = {-1, 0, 1, 0};
    static const Direction directions[4] = {
        Direction::Up, Direction::Right, Direction::Down, Direction::Left};
    Direction choices[4];
    uint8_t count = 0;
    for (uint8_t direction = 0; direction < 4; ++direction) {
        if (!wallAt(game, x + dx[direction], y + dy[direction])) {
            choices[count++] = directions[direction];
        }
    }
    return count == 0 ? Direction::None : choices[nextRandom(game) % count];
}

inline Direction aiDirection(GameState& game, uint8_t player) {
    const uint8_t x = cellX(game.players[player].x);
    const uint8_t y = cellY(game.players[player].y);
    uint8_t pathX[CELL_COUNT];
    uint8_t pathY[CELL_COUNT];
    static const int8_t junctionX[4] = {0, 1, 0, -1};
    static const int8_t junctionY[4] = {-1, 0, 1, 0};
    uint8_t exits = 0;
    for (uint8_t direction = 0; direction < 4; ++direction) {
        if (!wallAt(game, x + junctionX[direction], y + junctionY[direction])) {
            ++exits;
        }
    }
    const uint8_t mistakeChance = game.settings.difficulty == Difficulty::Easy
        ? 35 : (game.settings.difficulty == Difficulty::Normal ? 8 : 0);
    if (exits >= 3 && nextRandom(game) % 100 < mistakeChance) {
        return randomOpenDirection(game, x, y);
    }
    if (game.settings.mode == Mode::TreasureRace) {
        const uint8_t count = findPath(game, x, y, 14, 10, pathX, pathY, 1);
        if (count > 0) return directionBetween(x, y, pathX[0], pathY[0]);
        return Direction::None;
    }

    const uint8_t opponent = static_cast<uint8_t>(player ^ 1u);
    if (game.players[player].isMouse) {
        uint16_t distances[CELL_COUNT];
        distanceMap(game, cellX(game.players[opponent].x),
                    cellY(game.players[opponent].y), distances);
        static const int8_t dx[4] = {0, 1, 0, -1};
        static const int8_t dy[4] = {-1, 0, 1, 0};
        static const Direction directions[4] = {
            Direction::Up, Direction::Right, Direction::Down, Direction::Left};
        uint16_t bestDistance = 0;
        Direction bestDirection = Direction::None;
        for (uint8_t direction = 0; direction < 4; ++direction) {
            const int nx = x + dx[direction];
            const int ny = y + dy[direction];
            if (wallAt(game, nx, ny)) continue;
            const uint16_t distance = distances[cellIndex(nx, ny)];
            if (distance != 0xFFFF &&
                (bestDirection == Direction::None || distance > bestDistance)) {
                bestDistance = distance;
                bestDirection = directions[direction];
            }
        }
        if (bestDirection != Direction::None) return bestDirection;
    }

    const Player& mouse = game.players[opponent];
    const uint8_t mouseX = cellX(mouse.x);
    const uint8_t mouseY = cellY(mouse.y);
    int goalX = mouseX + directionX(mouse.direction) * 2;
    int goalY = mouseY + directionY(mouse.direction) * 2;
    if (wallAt(game, goalX, goalY)) {
        goalX = mouseX;
        goalY = mouseY;
    }
    const uint8_t count = findPath(game, x, y, static_cast<uint8_t>(goalX),
                                   static_cast<uint8_t>(goalY), pathX, pathY, 1);
    if (count > 0) return directionBetween(x, y, pathX[0], pathY[0]);
    return Direction::None;
}

inline void triggerRoundEnd(GameState& game, int8_t winner) {
    game.matchEnded = true;
    game.winner = winner;
    if (winner >= 0) ++game.players[static_cast<uint8_t>(winner)].wins;
    game.events |= EventRoundEnd;
}

inline void activateAbility(GameState& game, uint8_t id, uint32_t now) {
    Player& player = game.players[id];
    if (static_cast<int32_t>(now - player.abilityReadyAt) < 0) return;
    const uint8_t x = cellX(player.x);
    const uint8_t y = cellY(player.y);
    if (game.settings.mode == Mode::TreasureRace) {
        if (findPath(game, x, y, 14, 10, game.compassX[id], game.compassY[id],
                     COMPASS_PATH_STEPS) == 0) return;
        game.compassCount[id] = findPath(game, x, y, 14, 10,
            game.compassX[id], game.compassY[id], COMPASS_PATH_STEPS);
        game.compassUntil[id] = now + 1200;
        player.abilityReadyAt = now + 5000;
        game.events |= EventCompass;
        return;
    }
    if (player.isMouse) {
        const int trapX = static_cast<int>(x) - directionX(player.direction);
        const int trapY = static_cast<int>(y) - directionY(player.direction);
        if (wallAt(game, trapX, trapY) || (trapX == x && trapY == y)) return;
        game.trapX = static_cast<uint8_t>(trapX);
        game.trapY = static_cast<uint8_t>(trapY);
        game.trapActive = true;
        game.trapUntil = now + 10000;
        player.abilityReadyAt = now + 6000;
        game.events |= EventTrap;
    } else {
        player.dashUntil = now + 400;
        player.abilityReadyAt = now + 5000;
        game.events |= EventDash;
    }
}

inline void collectItem(GameState& game, uint8_t id, uint32_t now) {
    Player& player = game.players[id];
    const uint8_t x = cellX(player.x);
    const uint8_t y = cellY(player.y);
    for (uint8_t index = 0; index < game.itemCount; ++index) {
        Item& item = game.items[index];
        if (!item.active || item.x != x || item.y != y) continue;
        item.active = false;
        if (item.type == ItemType::Coin) {
            player.score = static_cast<uint16_t>(player.score + 10);
            game.events |= EventCoin;
        } else {
            player.boostUntil = now + 5000;
            game.events |= EventBoost;
        }
    }
}

inline void updateGame(GameState& game, const Input inputs[PLAYER_COUNT],
                       uint32_t now) {
    if (game.matchEnded) return;
    game.events = EventNone;
    uint32_t deltaMs = now - game.lastUpdateAt;
    game.lastUpdateAt = now;
    if (deltaMs > 60) deltaMs = 60;
    if (game.settings.mode == Mode::CatMouse) {
        while (now - game.lastPassiveScoreAt >= 1000) {
            for (uint8_t id = 0; id < PLAYER_COUNT; ++id) {
                if (game.players[id].isMouse) {
                    game.players[id].score = static_cast<uint16_t>(
                        game.players[id].score + 10);
                    break;
                }
            }
            game.lastPassiveScoreAt += 1000;
        }
    }

    Input resolved[PLAYER_COUNT] = {inputs[0], inputs[1]};
    if (game.settings.opponent == Opponent::Cpu && now - game.lastAiAt >= 110) {
        resolved[1].direction = aiDirection(game, 1);
        game.lastAiAt = now;
    } else if (game.settings.opponent == Opponent::Cpu) {
        resolved[1].direction = game.players[1].direction;
    }

    if (game.trapActive && static_cast<int32_t>(now - game.trapUntil) >= 0) {
        game.trapActive = false;
    }
    for (uint8_t id = 0; id < PLAYER_COUNT; ++id) {
        if (resolved[id].actionPressed && isHuman(game, id)) {
            activateAbility(game, id, now);
        }
        if (resolved[id].direction != Direction::None) {
            game.players[id].direction = resolved[id].direction;
        }
        movePlayer(game, game.players[id], resolved[id].direction, now, deltaMs);
        collectItem(game, id, now);
        if (game.trapActive && !game.players[id].isMouse &&
            cellX(game.players[id].x) == game.trapX &&
            cellY(game.players[id].y) == game.trapY) {
            game.players[id].slowUntil = now + 2000;
            game.trapActive = false;
            game.events |= EventTrap;
        }
    }

    if (game.settings.mode == Mode::CatMouse &&
        static_cast<int32_t>(now - game.tagCooldownUntil) >= 0) {
        const int32_t dx = game.players[0].x - game.players[1].x;
        const int32_t dy = game.players[0].y - game.players[1].y;
        const int32_t tagDistance = 7 * FIXED_ONE;
        if (dx * dx + dy * dy <= tagDistance * tagDistance) {
            uint8_t cat = game.players[0].isMouse ? 1 : 0;
            const uint8_t mouse = static_cast<uint8_t>(cat ^ 1u);
            game.players[cat].isMouse = true;
            game.players[mouse].isMouse = false;
            game.players[cat].score = static_cast<uint16_t>(
                game.players[cat].score + 50);
            game.players[mouse].frozenUntil = now + 2000;
            game.tagCooldownUntil = now + 450;
            game.events |= EventTag;
        }
    }

    if (game.settings.mode == Mode::TreasureRace) {
        for (uint8_t id = 0; id < PLAYER_COUNT; ++id) {
            if (cellX(game.players[id].x) == 14 && cellY(game.players[id].y) == 10) {
                game.players[id].score = static_cast<uint16_t>(
                    game.players[id].score + 100);
                triggerRoundEnd(game, static_cast<int8_t>(id));
                return;
            }
        }
    } else if (now - game.startedAt >= TAG_MATCH_MS) {
        const int8_t winner = game.players[0].score == game.players[1].score
            ? -1 : (game.players[0].score > game.players[1].score ? 0 : 1);
        triggerRoundEnd(game, winner);
    }
}

inline bool visibleToHumans(const GameState& game, uint8_t x, uint8_t y) {
    if (!game.settings.fogOfWar) return true;
    const uint8_t humanCount = game.settings.opponent == Opponent::LocalPlayer ? 2 : 1;
    for (uint8_t player = 0; player < humanCount; ++player) {
        const int dx = static_cast<int>(x) - cellX(game.players[player].x);
        const int dy = static_cast<int>(y) - cellY(game.players[player].y);
        if (dx >= -5 && dx <= 5 && dy >= -5 && dy <= 5) return true;
    }
    return false;
}

inline uint16_t remainingSeconds(const GameState& game, uint32_t now) {
    if (game.settings.mode != Mode::CatMouse) return 0;
    const uint32_t elapsed = now - game.startedAt;
    if (elapsed >= TAG_MATCH_MS) return 0;
    return static_cast<uint16_t>((TAG_MATCH_MS - elapsed + 999) / 1000);
}

}  // namespace MazeRunner