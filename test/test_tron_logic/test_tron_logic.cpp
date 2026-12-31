#include <unity.h>

#include "tron_logic.h"

using namespace Tron;

namespace {

GameState game;

void setupTwoPlayers(uint32_t now = 100) {
    Settings settings;
    settings.humans = 2;
    settings.bots = 0;
    settings.powerUps = false;
    beginMatch(game, settings, 0x1234ABCDu, now);
    beginRound(game, now);
}

}  // namespace

void test_participant_limits_and_bot_count_keep_matches_playable() {
    Settings settings;
    settings.humans = 1;
    settings.bots = 0;
    normalizeSettings(settings);
    TEST_ASSERT_EQUAL_UINT8(1, settings.humans);
    TEST_ASSERT_EQUAL_UINT8(1, settings.bots);
    TEST_ASSERT_EQUAL_UINT8(2, participantCount(settings));

    settings.humans = 2;
    settings.bots = 2;
    normalizeSettings(settings);
    TEST_ASSERT_EQUAL_UINT8(4, participantCount(settings));
    TEST_ASSERT_EQUAL_UINT8(0, adjustBotCount(2, 0, -1));
    TEST_ASSERT_EQUAL_UINT8(1, adjustBotCount(1, 1, -1));
    TEST_ASSERT_EQUAL_UINT8(2, adjustBotCount(2, 2, 1));
}

void test_obstacle_map_is_symmetric_and_preserves_spawn_routes() {
    Settings settings;
    settings.mode = Mode::Obstacles;
    settings.humans = 2;
    settings.bots = 2;
    settings.powerUps = false;
    beginMatch(game, settings, 7, 0);

    uint16_t innerObstacles = 0;
    for (uint8_t y = 1; y < GRID_HEIGHT - 1; ++y) {
        for (uint8_t x = 1; x < GRID_WIDTH - 1; ++x) {
            if (game.cells[cellIndex(x, y)] != CELL_OBSTACLE) {
                continue;
            }
            ++innerObstacles;
            const uint8_t mirrorX = GRID_WIDTH - 1 - x;
            const uint8_t mirrorY = GRID_HEIGHT - 1 - y;
            TEST_ASSERT_EQUAL_UINT8(
                CELL_OBSTACLE, game.cells[cellIndex(mirrorX, mirrorY)]);
        }
    }
    TEST_ASSERT_TRUE(innerObstacles >= GRID_CELL_COUNT * 10 / 100);
    TEST_ASSERT_TRUE(innerObstacles <= GRID_CELL_COUNT * 15 / 100);

    static const uint8_t spawnX[] = {6, 68, 6, 68};
    static const uint8_t spawnY[] = {6, 6, 48, 48};
    for (uint8_t index = 0; index < MAX_PLAYERS; ++index) {
        const uint8_t x = spawnX[index];
        const uint8_t y = spawnY[index];
        TEST_ASSERT_EQUAL_UINT8(x, game.players[index].spawnX);
        TEST_ASSERT_EQUAL_UINT8(y, game.players[index].spawnY);
        for (uint8_t other = 0; other < index; ++other) {
            const int dx = static_cast<int>(x) - game.players[other].spawnX;
            const int dy = static_cast<int>(y) - game.players[other].spawnY;
            TEST_ASSERT_TRUE(dx * dx + dy * dy >= 42 * 42);
        }
        TEST_ASSERT_NOT_EQUAL(CELL_OBSTACLE, game.cells[cellIndex(x, y)]);
        TEST_ASSERT_NOT_EQUAL(CELL_OBSTACLE, game.cells[cellIndex(x + 1, y)]);
        TEST_ASSERT_NOT_EQUAL(CELL_OBSTACLE, game.cells[cellIndex(x - 1, y)]);
        TEST_ASSERT_NOT_EQUAL(CELL_OBSTACLE, game.cells[cellIndex(x, y + 1)]);
        TEST_ASSERT_NOT_EQUAL(CELL_OBSTACLE, game.cells[cellIndex(x, y - 1)]);
    }
}

void test_turn_buffer_applies_a_perpendicular_turn_and_blocks_reversal() {
    setupTwoPlayers();
    requestTurn(game, 0, Direction::Down);
    requestTurn(game, 0, Direction::Left);
    TEST_ASSERT_TRUE(game.players[0].hasPendingDirection);
    TEST_ASSERT_EQUAL(static_cast<int>(Direction::Down),
                      static_cast<int>(game.players[0].pendingDirection));

    Input inputs[MAX_PLAYERS] = {};
    updateGame(game, inputs, 195);
    TEST_ASSERT_EQUAL(static_cast<int>(Direction::Down),
                      static_cast<int>(game.players[0].direction));
    TEST_ASSERT_EQUAL_UINT8(7, game.players[0].y);
    TEST_ASSERT_FALSE(game.players[0].hasPendingDirection);
}

void test_wall_collision_ends_round_and_clears_trail_after_half_second() {
    setupTwoPlayers(1000);
    Player& player = game.players[0];
    player.x = 1;
    player.y = 5;
    player.direction = Direction::Left;
    game.cells[cellIndex(1, 5)] = 1;

    Input inputs[MAX_PLAYERS] = {};
    updateGame(game, inputs, 1095);
    TEST_ASSERT_FALSE(player.alive);
    TEST_ASSERT_TRUE(game.roundFinished);
    TEST_ASSERT_EQUAL_INT8(1, game.roundWinner);
    TEST_ASSERT_EQUAL_UINT8(1, game.cells[cellIndex(1, 5)]);

    clearExpiredTrails(game, 1594);
    TEST_ASSERT_EQUAL_UINT8(1, game.cells[cellIndex(1, 5)]);
    clearExpiredTrails(game, 1595);
    TEST_ASSERT_EQUAL_UINT8(0, game.cells[cellIndex(1, 5)]);
}

void test_turbo_is_about_one_point_seven_times_faster_and_spends_energy() {
    setupTwoPlayers();
    TEST_ASSERT_EQUAL_UINT16(95, movementInterval(game.settings, false));
    TEST_ASSERT_EQUAL_UINT16(56, movementInterval(game.settings, true));

    Input inputs[MAX_PLAYERS] = {};
    inputs[0].actionDown = true;
    updateGame(game, inputs, 156);
    TEST_ASSERT_EQUAL_UINT8(7, game.players[0].x);
    TEST_ASSERT_EQUAL_UINT8(97, game.players[0].energy);
    TEST_ASSERT_EQUAL_UINT8(100, game.players[1].energy);
}

void test_phase_charge_jumps_over_a_wall_and_energy_bonus_refills() {
    setupTwoPlayers();
    game.cells[cellIndex(7, 6)] = CELL_OBSTACLE;
    game.players[0].phaseCharges = 1;
    game.players[0].energy = 12;
    game.powerUps[0] = {8, 6, PowerUpType::Energy, true};

    Input inputs[MAX_PLAYERS] = {};
    inputs[0].actionPressed = true;
    updateGame(game, inputs, 195);
    TEST_ASSERT_TRUE(game.players[0].alive);
    TEST_ASSERT_EQUAL_UINT8(8, game.players[0].x);
    TEST_ASSERT_EQUAL_UINT8(6, game.players[0].y);
    TEST_ASSERT_EQUAL_UINT8(0, game.players[0].phaseCharges);
    TEST_ASSERT_EQUAL_UINT8(100, game.players[0].energy);
    TEST_ASSERT_FALSE(game.powerUps[0].active);
}

void test_eraser_removes_half_of_the_existing_light_trails() {
    setupTwoPlayers();
    game.cells[cellIndex(20, 20)] = 1;
    game.cells[cellIndex(21, 20)] = 2;
    game.cells[cellIndex(22, 20)] = 2;
    uint16_t before = 0;
    for (uint16_t index = 0; index < GRID_CELL_COUNT; ++index) {
        before += isTrail(game.cells[index]);
    }
    applyPowerUp(game, 0, PowerUpType::Eraser);
    uint16_t after = 0;
    for (uint16_t index = 0; index < GRID_CELL_COUNT; ++index) {
        after += isTrail(game.cells[index]);
    }
    TEST_ASSERT_EQUAL_UINT16(before / 2, before - after);
}

void test_shrink_starts_after_twenty_seconds_and_advances_every_one_point_five() {
    Settings settings;
    settings.mode = Mode::Shrink;
    settings.humans = 2;
    settings.bots = 0;
    settings.powerUps = false;
    beginMatch(game, settings, 42, 500);
    beginRound(game, 500);
    Input inputs[MAX_PLAYERS] = {};

    updateGame(game, inputs, 20499);
    TEST_ASSERT_EQUAL_UINT8(0, game.left);
    updateGame(game, inputs, 20500);
    TEST_ASSERT_EQUAL_UINT8(1, game.left);
    TEST_ASSERT_EQUAL_UINT8(CELL_OBSTACLE, game.cells[cellIndex(1, 27)]);
    updateGame(game, inputs, 21999);
    TEST_ASSERT_EQUAL_UINT8(1, game.left);
    updateGame(game, inputs, 22000);
    TEST_ASSERT_EQUAL_UINT8(2, game.left);
}

void test_ai_flood_fill_avoids_blocked_forward_cell_and_is_depth_bounded() {
    Settings settings;
    settings.humans = 1;
    settings.bots = 1;
    settings.powerUps = false;
    beginMatch(game, settings, 12, 0);
    Player& bot = game.players[1];
    bot.x = 10;
    bot.y = 10;
    bot.direction = Direction::Right;
    game.cells[cellIndex(10, 10)] = 2;
    game.cells[cellIndex(11, 10)] = CELL_OBSTACLE;

    const Direction direction = chooseAiDirection(game, 1);
    TEST_ASSERT_TRUE(direction == Direction::Up || direction == Direction::Down);
    TEST_ASSERT_TRUE(reachableCells(game, 1, 10, 9) <= AI_FLOOD_LIMIT);
}

void test_round_wins_persist_when_next_round_is_initialized() {
    setupTwoPlayers(1000);
    Player& player = game.players[0];
    player.x = 1;
    player.y = 5;
    player.direction = Direction::Left;
    game.cells[cellIndex(1, 5)] = 1;
    Input inputs[MAX_PLAYERS] = {};
    updateGame(game, inputs, 1095);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[1].wins);

    startRound(game, 2000);
    TEST_ASSERT_EQUAL_UINT8(2, game.roundNumber);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[1].wins);
    TEST_ASSERT_EQUAL_UINT8(game.players[1].spawnX, game.players[1].x);
    TEST_ASSERT_EQUAL_UINT8(game.players[1].spawnY, game.players[1].y);
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_participant_limits_and_bot_count_keep_matches_playable);
    RUN_TEST(test_obstacle_map_is_symmetric_and_preserves_spawn_routes);
    RUN_TEST(test_turn_buffer_applies_a_perpendicular_turn_and_blocks_reversal);
    RUN_TEST(test_wall_collision_ends_round_and_clears_trail_after_half_second);
    RUN_TEST(test_turbo_is_about_one_point_seven_times_faster_and_spends_energy);
    RUN_TEST(test_phase_charge_jumps_over_a_wall_and_energy_bonus_refills);
    RUN_TEST(test_eraser_removes_half_of_the_existing_light_trails);
    RUN_TEST(test_shrink_starts_after_twenty_seconds_and_advances_every_one_point_five);
    RUN_TEST(test_ai_flood_fill_avoids_blocked_forward_cell_and_is_depth_bounded);
    RUN_TEST(test_round_wins_persist_when_next_round_is_initialized);
    return UNITY_END();
}