#include <unity.h>

#include "maze_logic.h"

using namespace MazeRunner;

namespace {

GameState game;

void begin(Settings settings = Settings{}, uint32_t seed = 0x4D415A45u,
           uint32_t now = 1000) {
    beginMatch(game, settings, seed, now);
}

void test_generated_maps_are_braided_connected_symmetric_and_repeatable() {
    for (uint32_t seed = 1; seed <= 100; ++seed) {
        GameState first;
        GameState second;
        generateMaze(first, seed);
        generateMaze(second, seed);
        uint16_t distances[CELL_COUNT];
        distanceMap(first, 1, 1, distances);
        const uint16_t firstDistance = distances[cellIndex(14, 10)];
        distanceMap(first, 27, 19, distances);
        const uint16_t secondDistance = distances[cellIndex(14, 10)];
        TEST_ASSERT_EQUAL_UINT16(firstDistance, secondDistance);
        TEST_ASSERT_TRUE(firstDistance != 0xFFFF);

        uint16_t openCells = 0;
        uint16_t edges = 0;
        for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
            for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
                TEST_ASSERT_EQUAL(first.walls[y][x], second.walls[y][x]);
                if (x == 0 || x == GRID_WIDTH - 1 || y == 0 || y == GRID_HEIGHT - 1) {
                    TEST_ASSERT_TRUE(first.walls[y][x]);
                }
                if (first.walls[y][x]) continue;
                ++openCells;
                if (x + 1 < GRID_WIDTH && !first.walls[y][x + 1]) ++edges;
                if (y + 1 < GRID_HEIGHT && !first.walls[y + 1][x]) ++edges;
            }
        }
        TEST_ASSERT_TRUE(edges >= openCells);
        TEST_ASSERT_FALSE(wallAt(first, 1, 1));
        TEST_ASSERT_FALSE(wallAt(first, 27, 19));
    }
}

void test_bfs_returns_shortest_path_prefix_without_crossing_walls() {
    begin();
    uint8_t pathX[COMPASS_PATH_STEPS] = {};
    uint8_t pathY[COMPASS_PATH_STEPS] = {};
    const uint8_t length = findPath(game, 1, 1, 14, 10, pathX, pathY,
                                    COMPASS_PATH_STEPS);
    TEST_ASSERT_EQUAL_UINT8(COMPASS_PATH_STEPS, length);
    uint8_t previousX = 1;
    uint8_t previousY = 1;
    for (uint8_t index = 0; index < length; ++index) {
        TEST_ASSERT_FALSE(wallAt(game, pathX[index], pathY[index]));
        TEST_ASSERT_EQUAL_UINT8(1, static_cast<uint8_t>(
            (pathX[index] > previousX ? pathX[index] - previousX
                                      : previousX - pathX[index]) +
            (pathY[index] > previousY ? pathY[index] - previousY
                                      : previousY - pathY[index])));
        previousX = pathX[index];
        previousY = pathY[index];
    }
}

void test_pixel_movement_slides_around_wall_corners() {
    GameState state;
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) state.walls[y][x] = true;
    }
    state.walls[1][1] = false;
    state.walls[1][2] = false;
    state.players[0].x = 15 * FIXED_ONE;
    state.players[0].y = 17 * FIXED_ONE;
    const int32_t previousX = state.players[0].x;
    movePlayer(state, state.players[0], Direction::Right, 100, 60);
    TEST_ASSERT_TRUE(state.players[0].x > previousX);
    TEST_ASSERT_EQUAL_INT32(15 * FIXED_ONE, state.players[0].y);
    TEST_ASSERT_TRUE(canOccupy(state, state.players[0].x, state.players[0].y));
}

void test_cpu_chooses_passable_steps_in_both_modes() {
    begin();
    for (uint8_t difficulty = 0; difficulty < 3; ++difficulty) {
        game.settings.difficulty = static_cast<Difficulty>(difficulty);
        const Direction direction = aiDirection(game, 1);
        const int x = cellX(game.players[1].x);
        const int y = cellY(game.players[1].y);
        TEST_ASSERT_FALSE(direction == Direction::None);
        TEST_ASSERT_FALSE(wallAt(game, x + directionX(direction),
                                 y + directionY(direction)));
    }
    Settings settings;
    settings.mode = Mode::CatMouse;
    begin(settings, 0xC0FFEEu);
    const Direction direction = aiDirection(game, 1);
    const int x = cellX(game.players[1].x);
    const int y = cellY(game.players[1].y);
    TEST_ASSERT_FALSE(direction == Direction::None);
    TEST_ASSERT_FALSE(wallAt(game, x + directionX(direction),
                             y + directionY(direction)));
}

void test_race_compass_coin_treasure_and_next_round() {
    begin();
    Input inputs[PLAYER_COUNT] = {};
    inputs[0].actionPressed = true;
    updateGame(game, inputs, 1001);
    TEST_ASSERT_EQUAL_UINT8(COMPASS_PATH_STEPS, game.compassCount[0]);
    TEST_ASSERT_TRUE((game.events & EventCompass) != 0);
    updateGame(game, inputs, 1002);
    TEST_ASSERT_EQUAL(EventNone, game.events);

    game.items[0] = {1, 1, ItemType::Coin, true};
    inputs[0] = Input{};
    updateGame(game, inputs, 1003);
    TEST_ASSERT_EQUAL_UINT16(10, game.players[0].score);
    TEST_ASSERT_FALSE(game.items[0].active);
    TEST_ASSERT_TRUE((game.events & EventCoin) != 0);

    game.players[0].x = (14 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[0].y = (10 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    updateGame(game, inputs, 1004);
    TEST_ASSERT_TRUE(game.matchEnded);
    TEST_ASSERT_EQUAL_INT8(0, game.winner);
    TEST_ASSERT_EQUAL_UINT16(110, game.players[0].score);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[0].wins);

    const uint16_t score = game.players[0].score;
    beginNextRound(game, 0xBEEFu, 2000);
    TEST_ASSERT_FALSE(game.matchEnded);
    TEST_ASSERT_EQUAL_UINT16(score, game.players[0].score);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[0].wins);
}

void test_tag_scoring_role_swap_freeze_dash_and_mouse_trap() {
    Settings settings;
    settings.mode = Mode::CatMouse;
    settings.opponent = Opponent::LocalPlayer;
    begin(settings);
    Input inputs[PLAYER_COUNT] = {};
    game.players[1].x = game.players[0].x;
    game.players[1].y = game.players[0].y;
    game.lastPassiveScoreAt = 1;
    updateGame(game, inputs, 1001);
    TEST_ASSERT_FALSE(game.players[0].isMouse);
    TEST_ASSERT_TRUE(game.players[1].isMouse);
    TEST_ASSERT_EQUAL_UINT16(10, game.players[0].score);
    TEST_ASSERT_EQUAL_UINT16(50, game.players[1].score);
    TEST_ASSERT_EQUAL_UINT32(3001, game.players[0].frozenUntil);
    TEST_ASSERT_TRUE((game.events & EventTag) != 0);

    game.players[0].x = (4 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[0].y = (1 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[1].x = (2 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[1].y = (1 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[1].direction = Direction::Right;
    inputs[1].actionPressed = true;
    updateGame(game, inputs, 1500);
    TEST_ASSERT_TRUE(game.trapActive);
    TEST_ASSERT_EQUAL_UINT8(1, game.trapX);
    TEST_ASSERT_EQUAL_UINT8(1, game.trapY);
    TEST_ASSERT_TRUE((game.events & EventTrap) != 0);

    game.players[1].isMouse = false;
    game.players[1].x = (1 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    game.players[1].y = (1 * CELL_PIXELS + CELL_PIXELS / 2) * FIXED_ONE;
    inputs[1] = Input{};
    updateGame(game, inputs, 1600);
    TEST_ASSERT_FALSE(game.trapActive);
    TEST_ASSERT_EQUAL_UINT32(3600, game.players[1].slowUntil);

    game.players[0].isMouse = false;
    game.players[0].abilityReadyAt = 0;
    inputs[0].actionPressed = true;
    updateGame(game, inputs, 2000);
    TEST_ASSERT_EQUAL_UINT32(2400, game.players[0].dashUntil);
    TEST_ASSERT_TRUE((game.events & EventDash) != 0);
}

void test_tag_timeout_awards_mouse_points_and_selects_winner() {
    Settings settings;
    settings.mode = Mode::CatMouse;
    begin(settings, 42, 1000);
    Input inputs[PLAYER_COUNT] = {};
    updateGame(game, inputs, 91000);
    TEST_ASSERT_TRUE(game.matchEnded);
    TEST_ASSERT_EQUAL_INT8(0, game.winner);
    TEST_ASSERT_EQUAL_UINT16(900, game.players[0].score);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[0].wins);
    TEST_ASSERT_EQUAL_UINT16(0, remainingSeconds(game, 91000));
}

void test_fog_visibility_is_limited_to_human_players() {
    Settings settings;
    settings.fogOfWar = true;
    begin(settings);
    TEST_ASSERT_TRUE(visibleToHumans(game, 6, 6));
    TEST_ASSERT_FALSE(visibleToHumans(game, 12, 12));
    settings.opponent = Opponent::LocalPlayer;
    begin(settings);
    TEST_ASSERT_TRUE(visibleToHumans(game, 27, 19));
    settings.fogOfWar = false;
    begin(settings);
    TEST_ASSERT_TRUE(visibleToHumans(game, 20, 10));
}

void setUp() {}
void tearDown() {}

}  // namespace

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_generated_maps_are_braided_connected_symmetric_and_repeatable);
    RUN_TEST(test_bfs_returns_shortest_path_prefix_without_crossing_walls);
    RUN_TEST(test_pixel_movement_slides_around_wall_corners);
    RUN_TEST(test_cpu_chooses_passable_steps_in_both_modes);
    RUN_TEST(test_race_compass_coin_treasure_and_next_round);
    RUN_TEST(test_tag_scoring_role_swap_freeze_dash_and_mouse_trap);
    RUN_TEST(test_tag_timeout_awards_mouse_points_and_selects_winner);
    RUN_TEST(test_fog_visibility_is_limited_to_human_players);
    return UNITY_END();
}