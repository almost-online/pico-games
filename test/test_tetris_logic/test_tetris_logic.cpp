#include <unity.h>

#include "tetris_logic.h"

using namespace Tetris;

namespace {

GameState game;

void startGame(Mode mode = Mode::Duel, uint32_t now = 100) {
    Settings settings;
    settings.mode = mode;
    beginMatch(game, settings, 0xC001D00Du, now);
}

void fillRowExcept(PlayerState& player, uint8_t y, uint8_t holeA,
                   uint8_t holeB = BOARD_WIDTH) {
    for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
        if (x != holeA && x != holeB) {
            player.board[cellIndex(x, y)] = 1;
        }
    }
}

void setUp() {}
void tearDown() {}

}  // namespace

void test_seven_bag_contains_every_piece_once_and_is_shared() {
    for (uint32_t bag = 0; bag < 20; ++bag) {
        uint8_t mask = 0;
        for (uint8_t slot = 0; slot < 7; ++slot) {
            const PieceType first = pieceAt(72, bag * 7 + slot);
            const PieceType second = pieceAt(72, bag * 7 + slot);
            TEST_ASSERT_EQUAL(static_cast<int>(first), static_cast<int>(second));
            mask |= static_cast<uint8_t>(1u << static_cast<uint8_t>(first));
        }
        TEST_ASSERT_EQUAL_UINT8(0x7F, mask);
    }
    startGame();
    TEST_ASSERT_EQUAL(static_cast<int>(game.players[0].current.type),
                      static_cast<int>(game.players[1].current.type));
    TEST_ASSERT_EQUAL(static_cast<int>(game.players[0].next),
                      static_cast<int>(game.players[1].next));
}

void test_rotation_uses_one_cell_wall_kick() {
    PlayerState player;
    player.current = {PieceType::T, 0, 7, 5};
    TEST_ASSERT_TRUE(canPlace(player, player.current.type,
                              player.current.rotation, player.current.x,
                              player.current.y));
    TEST_ASSERT_TRUE(rotateClockwise(player));
    TEST_ASSERT_EQUAL_UINT8(1, player.current.rotation);
    TEST_ASSERT_EQUAL_INT8(6, player.current.x);
}

void test_horizontal_das_arr_soft_drop_and_hard_drop_rearm() {
    startGame(Mode::Duel, 100);
    Input inputs[PLAYER_COUNT] = {};
    inputs[0].horizontal = 1;
    inputs[0].centered = false;
    update(game, inputs, 100);
    TEST_ASSERT_EQUAL_INT8(4, game.players[0].current.x);
    update(game, inputs, 319);
    TEST_ASSERT_EQUAL_INT8(4, game.players[0].current.x);
    update(game, inputs, 320);
    TEST_ASSERT_EQUAL_INT8(5, game.players[0].current.x);
    update(game, inputs, 439);
    TEST_ASSERT_EQUAL_INT8(5, game.players[0].current.x);
    update(game, inputs, 440);
    TEST_ASSERT_EQUAL_INT8(6, game.players[0].current.x);

    inputs[0] = {};
    inputs[0].softDrop = true;
    update(game, inputs, 485);
    TEST_ASSERT_EQUAL_INT8(1, game.players[0].current.y);
    TEST_ASSERT_EQUAL_UINT32(1, game.players[0].score);

    inputs[0] = {};
    inputs[0].hardDrop = true;
    inputs[0].centered = false;
    update(game, inputs, 486);
    TEST_ASSERT_FALSE(game.players[0].hardDropArmed);
    const uint32_t pieceNumber = game.players[0].pieceNumber;
    update(game, inputs, 487);
    TEST_ASSERT_EQUAL_UINT32(pieceNumber, game.players[0].pieceNumber);
    inputs[0] = {};
    inputs[0].centered = true;
    update(game, inputs, 488);
    inputs[0].hardDrop = true;
    inputs[0].centered = false;
    update(game, inputs, 489);
    TEST_ASSERT_EQUAL_UINT32(pieceNumber + 1, game.players[0].pieceNumber);
}

void test_line_clear_scores_levels_and_attack_mapping() {
    TEST_ASSERT_EQUAL_UINT8(0, garbageAttack(1));
    TEST_ASSERT_EQUAL_UINT8(1, garbageAttack(2));
    TEST_ASSERT_EQUAL_UINT8(2, garbageAttack(3));
    TEST_ASSERT_EQUAL_UINT8(4, garbageAttack(4));
    startGame();
    PlayerState& player = game.players[0];
    fillRowExcept(player, 19, 5);
    fillRowExcept(player, 18, 5);
    fillRowExcept(player, 17, 5, 7);
    fillRowExcept(player, 16, 5, 7);
    player.current = {PieceType::I, 1, 3, 16};
    hardDrop(game, 0, 200);
    TEST_ASSERT_EQUAL_UINT16(2, player.lines);
    TEST_ASSERT_EQUAL_UINT32(300, player.score);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[1].pendingGarbage);
    TEST_ASSERT_TRUE(game.players[1].garbageHoles[0] < BOARD_WIDTH);
}

void test_counterattack_cancels_pending_rows_before_sending_remaining_attack() {
    startGame();
    PlayerState& player = game.players[0];
    player.pendingGarbage = 2;
    player.garbageHoles[0] = 2;
    player.garbageHoles[1] = 8;
    fillRowExcept(player, 19, 5);
    fillRowExcept(player, 18, 5);
    fillRowExcept(player, 17, 5, 7);
    fillRowExcept(player, 16, 5, 7);
    player.current = {PieceType::I, 1, 3, 16};
    hardDrop(game, 0, 200);
    TEST_ASSERT_EQUAL_UINT8(0, player.pendingGarbage);
    TEST_ASSERT_EQUAL_UINT8(0, game.players[1].pendingGarbage);
    uint8_t remainingGarbageBlocks = 0;
    for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
        remainingGarbageBlocks += player.board[cellIndex(x, 19)] == 8;
    }
    TEST_ASSERT_EQUAL_UINT8(9, remainingGarbageBlocks);
}

void test_garbage_packet_uses_one_hole_and_is_applied_after_lock() {
    startGame();
    TEST_ASSERT_EQUAL_UINT8(4, enqueueGarbage(game, 1, 4));
    const uint8_t sharedHole = game.players[1].garbageHoles[0];
    TEST_ASSERT_EQUAL_UINT16(4, game.players[1].garbageReceived);
    TEST_ASSERT_TRUE(sharedHole < BOARD_WIDTH);
    for (uint8_t index = 1; index < 4; ++index) {
        TEST_ASSERT_EQUAL_UINT8(sharedHole, game.players[1].garbageHoles[index]);
    }
    TEST_ASSERT_EQUAL_UINT8(0, game.players[1].board[cellIndex(0, 19)]);
    hardDrop(game, 1, 200);
    TEST_ASSERT_EQUAL_UINT8(0, game.players[1].pendingGarbage);
    uint8_t garbageBlocks = 0;
    for (uint8_t x = 0; x < BOARD_WIDTH; ++x) {
        garbageBlocks += game.players[1].board[cellIndex(x, 19)] == 8;
    }
    TEST_ASSERT_EQUAL_UINT8(9, garbageBlocks);
}

void test_garbage_push_causes_top_out_when_top_row_is_occupied() {
    startGame();
    PlayerState& player = game.players[0];
    player.board[cellIndex(3, 0)] = 1;
    TEST_ASSERT_EQUAL_UINT8(1, enqueueGarbage(game, 0, 1));
    TEST_ASSERT_FALSE(applyPendingGarbage(player));
    TEST_ASSERT_TRUE(player.toppedOut);
}

void test_cpu_search_is_legal_and_difficulty_changes_action_delay() {
    startGame();
    PlayerState& bot = game.players[1];
    const CpuTarget target = chooseCpuTarget(bot);
    TEST_ASSERT_TRUE(target.value > INT32_MIN);
    TEST_ASSERT_TRUE(canPlace(bot, bot.current.type, target.rotation,
                              target.x, 0));
    TEST_ASSERT_TRUE(cpuActionDelay(Difficulty::Easy) >
                     cpuActionDelay(Difficulty::Normal));
    TEST_ASSERT_TRUE(cpuActionDelay(Difficulty::Normal) >
                     cpuActionDelay(Difficulty::Hard));
    TEST_ASSERT_TRUE(cpuActionDelay(Difficulty::Hard) >
                     cpuActionDelay(Difficulty::Insane));
    const Input firstAction = cpuInput(game, 100);
    TEST_ASSERT_FALSE(firstAction.hardDrop);
}

void test_match_modes_select_winners_and_series_wins_survive_rounds() {
    startGame(Mode::Duel);
    game.players[0].toppedOut = true;
    Input inputs[PLAYER_COUNT] = {};
    update(game, inputs, 110);
    TEST_ASSERT_TRUE(game.roundEnded);
    TEST_ASSERT_EQUAL_INT8(1, game.roundWinner);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[1].wins);
    beginRound(game, 200);
    TEST_ASSERT_EQUAL_UINT8(2, game.roundNumber);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[1].wins);

    startGame(Mode::Marathon);
    game.players[0].score = 500;
    game.players[1].score = 300;
    game.players[1].toppedOut = true;
    update(game, inputs, 110);
    TEST_ASSERT_EQUAL_INT8(0, game.roundWinner);
}

void test_level_gravity_and_settings_limits() {
    Settings settings;
    settings.startLevel = 0;
    beginMatch(game, settings, 1, 0);
    TEST_ASSERT_EQUAL_UINT8(1, game.settings.startLevel);
    TEST_ASSERT_EQUAL_UINT16(1000, gravityInterval(1));
    TEST_ASSERT_EQUAL_UINT16(145, gravityInterval(20));
    TEST_ASSERT_EQUAL_UINT8(2, levelForLines(1, 10));
    TEST_ASSERT_EQUAL_UINT8(20, levelForLines(10, 200));
}

void test_series_finishes_at_five_wins_and_counts_rounds() {
    startGame();
    for (uint8_t win = 0; win < SERIES_WINS; ++win) {
        finishRound(game, 0);
        if (win + 1 < SERIES_WINS) beginRound(game, 200 + win * 100);
    }
    TEST_ASSERT_TRUE(game.matchFinished);
    TEST_ASSERT_EQUAL_UINT8(SERIES_WINS, game.players[0].wins);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_seven_bag_contains_every_piece_once_and_is_shared);
    RUN_TEST(test_rotation_uses_one_cell_wall_kick);
    RUN_TEST(test_horizontal_das_arr_soft_drop_and_hard_drop_rearm);
    RUN_TEST(test_line_clear_scores_levels_and_attack_mapping);
    RUN_TEST(test_counterattack_cancels_pending_rows_before_sending_remaining_attack);
    RUN_TEST(test_garbage_packet_uses_one_hole_and_is_applied_after_lock);
    RUN_TEST(test_garbage_push_causes_top_out_when_top_row_is_occupied);
    RUN_TEST(test_cpu_search_is_legal_and_difficulty_changes_action_delay);
    RUN_TEST(test_match_modes_select_winners_and_series_wins_survive_rounds);
    RUN_TEST(test_level_gravity_and_settings_limits);
    RUN_TEST(test_series_finishes_at_five_wins_and_counts_rounds);
    return UNITY_END();
}