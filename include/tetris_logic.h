#pragma once

#include <stdint.h>
#include <string.h>

namespace Tetris {

constexpr uint8_t BOARD_WIDTH = 10;
constexpr uint8_t BOARD_HEIGHT = 20;
constexpr uint16_t BOARD_CELL_COUNT = BOARD_WIDTH * BOARD_HEIGHT;
constexpr uint8_t PLAYER_COUNT = 2;
constexpr uint8_t SERIES_WINS = 5;
constexpr uint8_t MAX_GARBAGE_LINES = 40;
constexpr uint32_t DAS_MS = 220;
constexpr uint32_t ARR_MS = 120;
constexpr uint32_t SOFT_DROP_MS = 45;

enum class PieceType : uint8_t { I, O, T, S, Z, J, L };
enum class Opponent : uint8_t { Cpu, LocalPlayer };
enum class Mode : uint8_t { Duel, Marathon };
enum class Difficulty : uint8_t { Easy, Normal, Hard, Insane };

struct Settings {
    Opponent opponent = Opponent::Cpu;
    Mode mode = Mode::Duel;
    Difficulty difficulty = Difficulty::Normal;
    uint8_t startLevel = 1;
};

struct Piece {
    PieceType type = PieceType::I;
    uint8_t rotation = 0;
    int8_t x = 3;
    int8_t y = 0;

    Piece(PieceType pieceType = PieceType::I, uint8_t pieceRotation = 0,
          int8_t pieceX = 3, int8_t pieceY = 0)
        : type(pieceType), rotation(pieceRotation), x(pieceX), y(pieceY) {}
};

struct Input {
    int8_t horizontal = 0;
    bool softDrop = false;
    bool hardDrop = false;
    bool centered = true;
    bool rotatePressed = false;
};

struct PlayerState {
    uint8_t board[BOARD_CELL_COUNT] = {};
    Piece current;
    PieceType next = PieceType::I;
    uint32_t pieceNumber = 0;
    uint32_t score = 0;
    uint16_t lines = 0;
    uint16_t deaths = 0;
    uint16_t garbageReceived = 0;
    uint8_t wins = 0;
    uint8_t level = 1;
    uint8_t pendingGarbage = 0;
    uint8_t garbageHoles[MAX_GARBAGE_LINES] = {};
    int8_t horizontalDirection = 0;
    int8_t cpuTargetX = 3;
    uint8_t cpuTargetRotation = 0;
    uint32_t horizontalNextAt = 0;
    uint32_t lastFallAt = 0;
    uint32_t lastSoftDropAt = 0;
    uint32_t cpuNextActionAt = 0;
    uint32_t cpuPieceNumber = UINT32_MAX;
    bool hardDropArmed = true;
    bool toppedOut = false;
};

struct GameState {
    Settings settings;
    PlayerState players[PLAYER_COUNT];
    uint32_t seed = 1;
    uint32_t randomState = 1;
    int8_t roundWinner = -1;
    uint8_t roundNumber = 0;
    bool roundEnded = false;
    bool matchFinished = false;
};

inline uint16_t cellIndex(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(y) * BOARD_WIDTH + x;
}

inline uint8_t levelForLines(uint8_t startLevel, uint16_t lines) {
    const uint16_t level = static_cast<uint16_t>(startLevel) + lines / 10;
    return static_cast<uint8_t>(level > 20 ? 20 : level);
}

inline uint16_t gravityInterval(uint8_t level) {
    if (level < 1) level = 1;
    if (level > 20) level = 20;
    const uint16_t interval = static_cast<uint16_t>(1000 - (level - 1) * 45);
    return interval < 100 ? 100 : interval;
}

inline uint32_t nextRandom(uint32_t& state) {
    if (state == 0) state = 0x6D2B79F5u;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

inline uint32_t mixSeed(uint32_t value) {
    value += 0x9E3779B9u;
    value = (value ^ (value >> 16)) * 0x85EBCA6Bu;
    value = (value ^ (value >> 13)) * 0xC2B2AE35u;
    return value ^ (value >> 16);
}

inline PieceType pieceAt(uint32_t seed, uint32_t number) {
    const uint32_t bagNumber = number / 7;
    uint8_t bag[7] = {0, 1, 2, 3, 4, 5, 6};
    uint32_t random = mixSeed(seed ^ (bagNumber * 0x9E3779B9u));
    for (uint8_t index = 6; index > 0; --index) {
        const uint8_t other = static_cast<uint8_t>(nextRandom(random) % (index + 1));
        const uint8_t temporary = bag[index];
        bag[index] = bag[other];
        bag[other] = temporary;
    }
    return static_cast<PieceType>(bag[number % 7]);
}

inline void pieceCell(PieceType type, uint8_t rotation, uint8_t block,
                      int8_t& x, int8_t& y) {
    static const int8_t baseX[7][4] = {
        {0, 1, 2, 3}, {1, 2, 1, 2}, {1, 0, 1, 2},
        {1, 2, 0, 1}, {0, 1, 1, 2}, {0, 0, 1, 2}, {2, 0, 1, 2}};
    static const int8_t baseY[7][4] = {
        {1, 1, 1, 1}, {0, 0, 1, 1}, {0, 1, 1, 1},
        {0, 0, 1, 1}, {0, 0, 1, 1}, {0, 1, 1, 1}, {0, 1, 1, 1}};
    const uint8_t typeIndex = static_cast<uint8_t>(type);
    x = baseX[typeIndex][block];
    y = baseY[typeIndex][block];
    if (type == PieceType::O) return;
    for (uint8_t turn = 0; turn < (rotation & 3u); ++turn) {
        const int8_t oldX = x;
        x = static_cast<int8_t>(3 - y);
        y = oldX;
    }
}

inline bool canPlace(const PlayerState& player, PieceType type,
                     uint8_t rotation, int8_t x, int8_t y) {
    for (uint8_t block = 0; block < 4; ++block) {
        int8_t offsetX;
        int8_t offsetY;
        pieceCell(type, rotation, block, offsetX, offsetY);
        const int8_t cellX = static_cast<int8_t>(x + offsetX);
        const int8_t cellY = static_cast<int8_t>(y + offsetY);
        if (cellX < 0 || cellX >= BOARD_WIDTH || cellY < 0 ||
            cellY >= BOARD_HEIGHT ||
            player.board[cellIndex(static_cast<uint8_t>(cellX),
                                   static_cast<uint8_t>(cellY))] != 0) {
            return false;
        }
    }
    return true;
}

inline bool moveHorizontal(PlayerState& player, int8_t direction) {
    if (direction == 0) return false;
    const int8_t nextX = static_cast<int8_t>(player.current.x + direction);
    if (!canPlace(player, player.current.type, player.current.rotation,
                  nextX, player.current.y)) {
        return false;
    }
    player.current.x = nextX;
    return true;
}

inline bool rotateClockwise(PlayerState& player) {
    const uint8_t rotation = static_cast<uint8_t>((player.current.rotation + 1) & 3u);
    if (canPlace(player, player.current.type, rotation,
                 player.current.x, player.current.y)) {
        player.current.rotation = rotation;
        return true;
    }
    if (canPlace(player, player.current.type, rotation,
                 static_cast<int8_t>(player.current.x - 1), player.current.y)) {
        --player.current.x;
        player.current.rotation = rotation;
        return true;
    }
    if (canPlace(player, player.current.type, rotation,
                 static_cast<int8_t>(player.current.x + 1), player.current.y)) {
        ++player.current.x;
        player.current.rotation = rotation;
        return true;
    }
    return false;
}

inline uint8_t clearLines(uint8_t* board) {
    uint8_t cleared = 0;
    int8_t y = BOARD_HEIGHT - 1;
    while (y >= 0) {
        bool full = true;
        for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
            if (board[cellIndex(x, static_cast<uint8_t>(y))] == 0) {
                full = false;
                break;
            }
        }
        if (!full) {
            --y;
            continue;
        }
        for (int8_t row = y; row > 0; --row) {
            memcpy(&board[cellIndex(0, static_cast<uint8_t>(row))],
                   &board[cellIndex(0, static_cast<uint8_t>(row - 1))],
                   BOARD_WIDTH);
        }
        memset(&board[cellIndex(0, 0)], 0, BOARD_WIDTH);
        ++cleared;
    }
    return cleared;
}

inline uint8_t garbageAttack(uint8_t lines) {
    switch (lines) {
        case 2: return 1;
        case 3: return 2;
        case 4: return 4;
        default: return 0;
    }
}

inline uint8_t cancelGarbage(PlayerState& player, uint8_t cleared) {
    const uint8_t canceled = player.pendingGarbage < cleared
        ? player.pendingGarbage : cleared;
    if (canceled > 0) {
        const uint8_t remaining = static_cast<uint8_t>(player.pendingGarbage - canceled);
        memmove(player.garbageHoles, player.garbageHoles + canceled, remaining);
        player.pendingGarbage = remaining;
    }
    return static_cast<uint8_t>(cleared - canceled);
}

inline uint8_t enqueueGarbage(GameState& game, uint8_t target, uint8_t lines) {
    PlayerState& receiver = game.players[target];
    const uint8_t available = static_cast<uint8_t>(MAX_GARBAGE_LINES - receiver.pendingGarbage);
    if (lines > available) lines = available;
    if (lines == 0) return 0;
    const uint8_t hole = static_cast<uint8_t>(nextRandom(game.randomState) % BOARD_WIDTH);
    receiver.garbageReceived = static_cast<uint16_t>(receiver.garbageReceived + lines);
    for (uint8_t line = 0; line < lines; ++line) {
        receiver.garbageHoles[receiver.pendingGarbage++] = hole;
    }
    return lines;
}

inline bool applyPendingGarbage(PlayerState& player) {
    while (player.pendingGarbage > 0) {
        for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
            if (player.board[cellIndex(x, 0)] != 0) {
                player.toppedOut = true;
                player.pendingGarbage = 0;
                return false;
            }
        }
        for (uint8_t y = 0; y < BOARD_HEIGHT - 1; ++y) {
            memcpy(&player.board[cellIndex(0, y)],
                   &player.board[cellIndex(0, static_cast<uint8_t>(y + 1))],
                   BOARD_WIDTH);
        }
        const uint8_t hole = player.garbageHoles[0];
        for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
            player.board[cellIndex(x, BOARD_HEIGHT - 1)] = x == hole ? 0 : 8;
        }
        --player.pendingGarbage;
        memmove(player.garbageHoles, player.garbageHoles + 1,
                player.pendingGarbage);
    }
    return true;
}

inline void finishRound(GameState& game, int8_t winner) {
    if (game.roundEnded) return;
    game.roundEnded = true;
    game.roundWinner = winner;
    if (winner >= 0) {
        PlayerState& victor = game.players[static_cast<uint8_t>(winner)];
        if (victor.wins < 99) ++victor.wins;
        game.matchFinished = victor.wins >= SERIES_WINS;
    }
}

inline void beginRound(GameState& game, uint32_t now) {
    const uint8_t wins[PLAYER_COUNT] = {
        game.players[0].wins, game.players[1].wins};
    for (uint8_t index = 0; index < PLAYER_COUNT; ++index) {
        PlayerState& player = game.players[index];
        player = PlayerState{};
        player.wins = wins[index];
        player.level = game.settings.startLevel;
        player.current.type = pieceAt(game.seed, 0);
        player.current.x = 3;
        player.current.y = 0;
        player.next = pieceAt(game.seed, 1);
        player.pieceNumber = 0;
        player.lastFallAt = now;
        player.lastSoftDropAt = now;
        player.hardDropArmed = true;
        player.cpuPieceNumber = UINT32_MAX;
    }
    game.roundNumber = game.roundNumber == 0 ? 1 : game.roundNumber + 1;
    game.roundWinner = -1;
    game.roundEnded = false;
    game.matchFinished = false;
}

inline void beginMatch(GameState& game, const Settings& settings,
                       uint32_t seed, uint32_t now) {
    game = GameState{};
    game.settings = settings;
    if (game.settings.startLevel < 1) game.settings.startLevel = 1;
    if (game.settings.startLevel > 10) game.settings.startLevel = 10;
    game.seed = seed == 0 ? 1 : seed;
    game.randomState = game.seed ^ 0xA341316Cu;
    game.roundNumber = 0;
    beginRound(game, now);
}

inline void sendAttack(GameState& game, uint8_t attacker, uint8_t attack) {
    if (game.settings.mode != Mode::Duel || attack == 0) return;
    enqueueGarbage(game, static_cast<uint8_t>(1 - attacker), attack);
}

inline void lockPiece(GameState& game, uint8_t playerIndex, uint32_t now) {
    PlayerState& player = game.players[playerIndex];
    for (uint8_t block = 0; block < 4; ++block) {
        int8_t offsetX;
        int8_t offsetY;
        pieceCell(player.current.type, player.current.rotation,
                  block, offsetX, offsetY);
        const int8_t x = static_cast<int8_t>(player.current.x + offsetX);
        const int8_t y = static_cast<int8_t>(player.current.y + offsetY);
        if (x >= 0 && x < BOARD_WIDTH && y >= 0 && y < BOARD_HEIGHT) {
            player.board[cellIndex(static_cast<uint8_t>(x),
                                   static_cast<uint8_t>(y))] =
                static_cast<uint8_t>(player.current.type) + 1;
        }
    }

    const uint8_t oldLevel = player.level;
    const uint8_t cleared = clearLines(player.board);
    static const uint16_t linePoints[5] = {0, 100, 300, 500, 800};
    player.score += static_cast<uint32_t>(linePoints[cleared] * oldLevel);
    player.lines = static_cast<uint16_t>(player.lines + cleared);
    player.level = levelForLines(game.settings.startLevel, player.lines);
    if (cleared > 0) {
        const uint8_t attack = garbageAttack(cleared);
        sendAttack(game, playerIndex, cancelGarbage(player, attack));
    }

    if (!applyPendingGarbage(player)) return;
    ++player.pieceNumber;
    player.current = {pieceAt(game.seed, player.pieceNumber), 0, 3, 0};
    player.next = pieceAt(game.seed, player.pieceNumber + 1);
    player.horizontalDirection = 0;
    player.lastFallAt = now;
    player.lastSoftDropAt = now;
    player.cpuPieceNumber = UINT32_MAX;
    player.cpuNextActionAt = now;
    if (!canPlace(player, player.current.type, player.current.rotation,
                  player.current.x, player.current.y)) {
        player.toppedOut = true;
    }
}

inline void dropOne(PlayerState& player, uint32_t now, bool scoreSoftDrop) {
    if (canPlace(player, player.current.type, player.current.rotation,
                 player.current.x, static_cast<int8_t>(player.current.y + 1))) {
        ++player.current.y;
        if (scoreSoftDrop) ++player.score;
        player.lastFallAt = now;
        if (scoreSoftDrop) player.lastSoftDropAt = now;
    }
}

inline void hardDrop(GameState& game, uint8_t playerIndex, uint32_t now) {
    PlayerState& player = game.players[playerIndex];
    uint8_t distance = 0;
    while (canPlace(player, player.current.type, player.current.rotation,
                    player.current.x, static_cast<int8_t>(player.current.y + 1))) {
        ++player.current.y;
        ++distance;
    }
    player.score += static_cast<uint32_t>(distance) * 2;
    lockPiece(game, playerIndex, now);
}

inline void updatePlayer(GameState& game, uint8_t playerIndex,
                         const Input& input, uint32_t now) {
    PlayerState& player = game.players[playerIndex];
    if (player.toppedOut || game.roundEnded) return;

    if (input.centered) player.hardDropArmed = true;
    if (input.horizontal == 0) {
        player.horizontalDirection = 0;
    } else if (input.horizontal != player.horizontalDirection) {
        player.horizontalDirection = input.horizontal;
        moveHorizontal(player, input.horizontal);
        player.horizontalNextAt = now + DAS_MS;
    } else if (static_cast<int32_t>(now - player.horizontalNextAt) >= 0) {
        moveHorizontal(player, input.horizontal);
        player.horizontalNextAt = now + ARR_MS;
    }

    if (input.rotatePressed) rotateClockwise(player);

    if (input.hardDrop && player.hardDropArmed) {
        player.hardDropArmed = false;
        hardDrop(game, playerIndex, now);
        return;
    }

    const uint32_t fallInterval = input.softDrop ? SOFT_DROP_MS
                                                   : gravityInterval(player.level);
    uint32_t& lastStep = input.softDrop ? player.lastSoftDropAt : player.lastFallAt;
    if (now - lastStep >= fallInterval) {
        if (canPlace(player, player.current.type, player.current.rotation,
                     player.current.x, static_cast<int8_t>(player.current.y + 1))) {
            dropOne(player, now, input.softDrop);
        } else {
            lockPiece(game, playerIndex, now);
        }
    }
}

inline int32_t evaluateBoard(const uint8_t* board) {
    int16_t heights[BOARD_WIDTH] = {};
    int16_t aggregateHeight = 0;
    int16_t holes = 0;
    for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
        bool foundBlock = false;
        for (uint8_t y = 0; y < BOARD_HEIGHT; ++y) {
            if (board[cellIndex(x, y)] != 0) {
                if (!foundBlock) {
                    heights[x] = static_cast<int16_t>(BOARD_HEIGHT - y);
                    foundBlock = true;
                }
            } else if (foundBlock) {
                ++holes;
            }
        }
        aggregateHeight = static_cast<int16_t>(aggregateHeight + heights[x]);
    }
    int16_t bumpiness = 0;
    for (uint8_t x = 0; x + 1 < BOARD_WIDTH; ++x) {
        const int16_t difference = static_cast<int16_t>(heights[x] - heights[x + 1]);
        bumpiness = static_cast<int16_t>(bumpiness + (difference < 0 ? -difference : difference));
    }
    return -35L * holes - 5L * aggregateHeight - 3L * bumpiness;
}

struct CpuTarget {
    int8_t x = 3;
    uint8_t rotation = 0;
    int32_t value = INT32_MIN;
};

inline CpuTarget chooseCpuTarget(const PlayerState& player) {
    CpuTarget best;
    for (uint8_t rotation = 0; rotation < 4; ++rotation) {
        for (int8_t x = -2; x < BOARD_WIDTH; ++x) {
            if (!canPlace(player, player.current.type, rotation, x, 0)) continue;
            int8_t landingY = 0;
            while (canPlace(player, player.current.type, rotation, x,
                            static_cast<int8_t>(landingY + 1))) {
                ++landingY;
            }
            uint8_t simulated[BOARD_CELL_COUNT];
            memcpy(simulated, player.board, sizeof(simulated));
            for (uint8_t block = 0; block < 4; ++block) {
                int8_t offsetX;
                int8_t offsetY;
                pieceCell(player.current.type, rotation, block, offsetX, offsetY);
                simulated[cellIndex(static_cast<uint8_t>(x + offsetX),
                                    static_cast<uint8_t>(landingY + offsetY))] =
                    static_cast<uint8_t>(player.current.type) + 1;
            }
            const uint8_t cleared = clearLines(simulated);
            const int32_t value = evaluateBoard(simulated) + cleared * 45L;
            if (value > best.value) {
                best.value = value;
                best.x = x;
                best.rotation = rotation;
            }
        }
    }
    return best;
}

inline uint16_t cpuActionDelay(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return 420;
        case Difficulty::Normal: return 260;
        case Difficulty::Hard: return 150;
        case Difficulty::Insane: return 80;
    }
    return 260;
}

inline Input cpuInput(GameState& game, uint32_t now) {
    PlayerState& bot = game.players[1];
    Input input;
    input.centered = true;
    if (bot.toppedOut || game.roundEnded) return input;
    if (bot.cpuPieceNumber != bot.pieceNumber) {
        const CpuTarget target = chooseCpuTarget(bot);
        bot.cpuTargetX = target.x;
        bot.cpuTargetRotation = target.rotation;
        bot.cpuPieceNumber = bot.pieceNumber;
        bot.cpuNextActionAt = now + cpuActionDelay(game.settings.difficulty);
    }
    if (static_cast<int32_t>(now - bot.cpuNextActionAt) < 0) return input;
    const uint16_t delay = cpuActionDelay(game.settings.difficulty);
    if (bot.current.rotation != bot.cpuTargetRotation) {
        input.rotatePressed = true;
        bot.cpuNextActionAt = now + delay;
    } else if (bot.current.x != bot.cpuTargetX) {
        input.horizontal = bot.current.x < bot.cpuTargetX ? 1 : -1;
        bot.cpuNextActionAt = now + delay;
    } else {
        input.hardDrop = true;
        bot.cpuNextActionAt = now + delay;
    }
    return input;
}

inline void update(GameState& game, const Input (&inputs)[PLAYER_COUNT],
                   uint32_t now) {
    if (game.roundEnded) return;
    updatePlayer(game, 0, inputs[0], now);
    updatePlayer(game, 1, inputs[1], now);

    const bool firstOut = game.players[0].toppedOut;
    const bool secondOut = game.players[1].toppedOut;
    if (!firstOut && !secondOut) return;
    ++game.players[firstOut ? 0 : 1].deaths;
    if (firstOut && secondOut) ++game.players[1].deaths;

    if (game.settings.mode == Mode::Duel) {
        finishRound(game, firstOut == secondOut ? -1 : (firstOut ? 1 : 0));
    } else {
        const int8_t winner = game.players[0].score == game.players[1].score
            ? -1 : (game.players[0].score > game.players[1].score ? 0 : 1);
        finishRound(game, winner);
    }
}

}  // namespace Tetris