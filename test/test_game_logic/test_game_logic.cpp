#include <unity.h>

#include "game_logic.h"
#include "input_logic.h"

void test_control_gate_waits_for_neutral_inputs_and_rejects_bounce() {
    InputLogic::ReleaseGate gate;
    gate.reset();

    TEST_ASSERT_FALSE(gate.update(true, 100));
    TEST_ASSERT_FALSE(gate.update(true, 159));
    TEST_ASSERT_FALSE(gate.update(false, 160));
    TEST_ASSERT_FALSE(gate.update(true, 200));
    TEST_ASSERT_FALSE(gate.update(true, 259));
    TEST_ASSERT_TRUE(gate.update(true, 260));
    TEST_ASSERT_TRUE(gate.update(false, 261));
}

void test_control_gate_settle_timer_handles_millis_wraparound() {
    InputLogic::ReleaseGate gate;
    gate.reset();

    TEST_ASSERT_FALSE(gate.update(true, 0xFFFFFFF0u));
    TEST_ASSERT_FALSE(gate.update(true, 0x0000002Bu));
    TEST_ASSERT_TRUE(gate.update(true, 0x0000002Cu));
}

void test_centered_joystick_is_neutral() {
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::None),
                      static_cast<int>(directionFromAnalog(2048, 2048, 2048, 2048, 520)));
}

void test_joystick_selects_cardinal_directions() {
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Up),
                      static_cast<int>(directionFromAnalog(2048, 1000, 2048, 2048, 520)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Right),
                      static_cast<int>(directionFromAnalog(3100, 2048, 2048, 2048, 520)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Down),
                      static_cast<int>(directionFromAnalog(2048, 3100, 2048, 2048, 520)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Left),
                      static_cast<int>(directionFromAnalog(1000, 2048, 2048, 2048, 520)));
}

void test_joystick_uses_dominant_axis_for_diagonals() {
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Right),
                      static_cast<int>(directionFromAnalog(3000, 1700, 2048, 2048, 520)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Up),
                      static_cast<int>(directionFromAnalog(2600, 1200, 2048, 2048, 520)));
}

void test_joystick_direction_inversion() {
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Down),
                      static_cast<int>(oppositeDirection(TankDirection::Up)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Left),
                      static_cast<int>(oppositeDirection(TankDirection::Right)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Up),
                      static_cast<int>(oppositeDirection(TankDirection::Down)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::Right),
                      static_cast<int>(oppositeDirection(TankDirection::Left)));
    TEST_ASSERT_EQUAL(static_cast<int>(TankDirection::None),
                      static_cast<int>(oppositeDirection(TankDirection::None)));
}

void test_player_lives_persist_and_zero_lives_reset_for_next_stage() {
    int lives[2] = {0, 0};
    initializePlayerLives(lives, 2);
    TEST_ASSERT_EQUAL_INT(INITIAL_PLAYER_LIVES, lives[0]);
    TEST_ASSERT_EQUAL_INT(INITIAL_PLAYER_LIVES, lives[1]);

    lives[0] = 4;
    lives[1] = 2;
    preparePlayerLivesForNextStage(lives, 2);
    TEST_ASSERT_EQUAL_INT(4, lives[0]);
    TEST_ASSERT_EQUAL_INT(2, lives[1]);

    lives[0] = 0;
    preparePlayerLivesForNextStage(lives, 2);
    TEST_ASSERT_EQUAL_INT(INITIAL_PLAYER_LIVES, lives[0]);
    TEST_ASSERT_EQUAL_INT(2, lives[1]);

    lives[1] = 5;
    preparePlayerLivesForNextStage(lives, 1);
    TEST_ASSERT_EQUAL_INT(0, lives[1]);
}

void test_heart_goes_to_collector_or_teammate_with_a_five_life_cap() {
    int lives[2] = {3, 2};
    TEST_ASSERT_EQUAL_INT(0, grantHeartLife(lives, 0, 2));
    TEST_ASSERT_EQUAL_INT(4, lives[0]);
    TEST_ASSERT_EQUAL_INT(2, lives[1]);

    lives[0] = MAX_PLAYER_LIVES;
    lives[1] = 0;
    TEST_ASSERT_EQUAL_INT(1, grantHeartLife(lives, 0, 2));
    TEST_ASSERT_EQUAL_INT(MAX_PLAYER_LIVES, lives[0]);
    TEST_ASSERT_EQUAL_INT(1, lives[1]);

    lives[1] = MAX_PLAYER_LIVES;
    TEST_ASSERT_EQUAL_INT(-1, grantHeartLife(lives, 0, 2));
    TEST_ASSERT_EQUAL_INT(MAX_PLAYER_LIVES, lives[1]);

    lives[0] = 4;
    TEST_ASSERT_EQUAL_INT(0, grantHeartLife(lives, 0, 1));
    TEST_ASSERT_EQUAL_INT(MAX_PLAYER_LIVES, lives[0]);
    TEST_ASSERT_EQUAL_INT(-1, grantHeartLife(lives, 0, 1));
}

void test_only_map_obstacles_are_solid() {
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Brick));
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Steel));
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Base));
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Water));
    TEST_ASSERT_FALSE(isSolidTile(MapTile::Sand));
    TEST_ASSERT_FALSE(isSolidTile(MapTile::Bush));
    TEST_ASSERT_FALSE(isSolidTile(MapTile::Empty));
    TEST_ASSERT_FALSE(isBulletBlockingTile(MapTile::Water));
    TEST_ASSERT_TRUE(isBulletBlockingTile(MapTile::Steel));
    TEST_ASSERT_FALSE(isBulletBlockingTile(MapTile::Sand));
}

void test_sand_slows_every_tank_by_thirty_percent() {
    const float speeds[] = {0.8f, 1.15f, 1.5f, 2.3f};
    for (const float speed : speeds) {
        TEST_ASSERT_FLOAT_WITHIN(0.001f, speed * 0.7f,
                                 movementSpeedForTile(speed, MapTile::Sand));
        TEST_ASSERT_FLOAT_WITHIN(0.001f, speed,
                                 movementSpeedForTile(speed, MapTile::Empty));
    }
}

void test_all_stage_maps_are_deterministic_and_unique() {
    MapTile generated[BATTLE_STAGE_COUNT][STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
    MapTile repeated[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
    for (uint8_t stage = 1; stage <= BATTLE_STAGE_COUNT; ++stage) {
        generateStageMap(stage, generated[stage - 1]);
        generateStageMap(stage, repeated);
        for (int row = 0; row < STAGE_MAP_ROWS; ++row) {
            for (int column = 0; column < STAGE_MAP_COLUMNS; ++column) {
                TEST_ASSERT_EQUAL(static_cast<uint8_t>(generated[stage - 1][row][column]),
                                  static_cast<uint8_t>(repeated[row][column]));
            }
        }
        for (uint8_t previous = 0; previous + 1 < stage; ++previous) {
            bool identical = true;
            for (int row = 0; row < STAGE_MAP_ROWS && identical; ++row) {
                for (int column = 0; column < STAGE_MAP_COLUMNS; ++column) {
                    if (generated[stage - 1][row][column] != generated[previous][row][column]) {
                        identical = false;
                        break;
                    }
                }
            }
            TEST_ASSERT_FALSE(identical);
        }
    }
}

void test_game_over_stage_selection_limits_and_adjustment() {
    TEST_ASSERT_EQUAL_UINT8(1, clampStageSelection(0));
    TEST_ASSERT_EQUAL_UINT8(1, clampStageSelection(1));
    TEST_ASSERT_EQUAL_UINT8(25, clampStageSelection(25));
    TEST_ASSERT_EQUAL_UINT8(BATTLE_STAGE_COUNT,
                            clampStageSelection(BATTLE_STAGE_COUNT + 1));
    TEST_ASSERT_EQUAL_UINT8(1, adjustStageSelection(1, -1));
    TEST_ASSERT_EQUAL_UINT8(2, adjustStageSelection(1, 1));
    TEST_ASSERT_EQUAL_UINT8(BATTLE_STAGE_COUNT,
                            adjustStageSelection(BATTLE_STAGE_COUNT - 1, 1));
    TEST_ASSERT_EQUAL_UINT8(BATTLE_STAGE_COUNT,
                            adjustStageSelection(BATTLE_STAGE_COUNT, 1));
    TEST_ASSERT_EQUAL_UINT8(BATTLE_STAGE_COUNT - 1,
                            adjustStageSelection(BATTLE_STAGE_COUNT, -1));
}

void test_stage_maps_keep_spawns_and_headquarters_clear() {
    MapTile map[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
    const uint8_t enemySpawnColumns[] = {
        ENEMY_SPAWN_LEFT_COLUMN, HEADQUARTERS_COLUMN, ENEMY_SPAWN_RIGHT_COLUMN};
    TEST_ASSERT_EQUAL_UINT8(3, ENEMY_SPAWN_LEFT_COLUMN);
    TEST_ASSERT_EQUAL_UINT8(STAGE_MAP_COLUMNS - 3, ENEMY_SPAWN_RIGHT_COLUMN);
    TEST_ASSERT_EQUAL_UINT8(HEADQUARTERS_COLUMN - 3, PLAYER_SPAWN_LEFT_COLUMN);
    TEST_ASSERT_EQUAL_UINT8(HEADQUARTERS_COLUMN + 3, PLAYER_SPAWN_RIGHT_COLUMN);
    for (uint8_t stage = 1; stage <= BATTLE_STAGE_COUNT; ++stage) {
        generateStageMap(stage, map);
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Base),
                          static_cast<uint8_t>(map[HEADQUARTERS_ROW][HEADQUARTERS_COLUMN]));
        for (const uint8_t column : enemySpawnColumns) {
            TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                              static_cast<uint8_t>(map[1][column]));
        }
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[PLAYER_SPAWN_ROW][PLAYER_SPAWN_LEFT_COLUMN]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[PLAYER_SPAWN_ROW][PLAYER_SPAWN_RIGHT_COLUMN]));
        for (uint8_t row = 0; row < STAGE_MAP_ROWS; ++row) {
            TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Boundary),
                              static_cast<uint8_t>(map[row][0]));
            TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Boundary),
                              static_cast<uint8_t>(map[row][STAGE_MAP_COLUMNS - 1]));
        }
        for (uint8_t column = 0; column < STAGE_MAP_COLUMNS; ++column) {
            TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Boundary),
                              static_cast<uint8_t>(map[0][column]));
            TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Boundary),
                              static_cast<uint8_t>(map[STAGE_MAP_ROWS - 1][column]));
        }
    }
}

void test_stage_bricks_increase_with_level_without_overwriting_reserved_cells() {
    const uint8_t stages[] = {1, BATTLE_STAGE_COUNT};
    for (const uint8_t stage : stages) {
        MapTile map[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
        for (uint8_t row = 0; row < STAGE_MAP_ROWS; ++row) {
            for (uint8_t column = 0; column < STAGE_MAP_COLUMNS; ++column) {
                map[row][column] = MapTile::Empty;
            }
        }
        map[2][2] = MapTile::Steel;
        map[HEADQUARTERS_ROW][HEADQUARTERS_COLUMN] = MapTile::Base;
        uint32_t randomState = 0x9E3779B9u ^ (static_cast<uint32_t>(stage) * 0x85EBCA6Bu);

        addStageBricks(stage, map, randomState);

        uint16_t brickCount = 0;
        for (uint8_t row = 0; row < STAGE_MAP_ROWS; ++row) {
            for (uint8_t column = 0; column < STAGE_MAP_COLUMNS; ++column) {
                if (map[row][column] == MapTile::Brick) {
                    ++brickCount;
                    TEST_ASSERT_FALSE(reservedMapCell(row, column));
                }
            }
        }
        TEST_ASSERT_EQUAL_UINT16(stage + 1, brickCount);
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel),
                          static_cast<uint8_t>(map[2][2]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Base),
                          static_cast<uint8_t>(map[HEADQUARTERS_ROW][HEADQUARTERS_COLUMN]));
        for (uint8_t row = 0; row < STAGE_MAP_ROWS; ++row) {
            for (uint8_t column = 0; column < STAGE_MAP_COLUMNS; ++column) {
                if (reservedMapCell(row, column) &&
                    !(row == HEADQUARTERS_ROW && column == HEADQUARTERS_COLUMN)) {
                    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                                      static_cast<uint8_t>(map[row][column]));
                }
            }
        }
    }
}

void test_packed_maps_round_trip_every_tile() {
    static_assert(STAGE_MAP_COLUMNS == 17 && STAGE_MAP_ROWS == 18,
                  "campaign stages should use a 17x18 map");
    static_assert(PACKED_STAGE_MAP_BYTES == 153, "packed 17x18 map should use 153 bytes");
    MapTile expanded[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
    PackedStageMap packed;
    for (uint8_t stage = 1; stage <= BATTLE_STAGE_COUNT; ++stage) {
        generateStageMap(stage, expanded);
        generatePackedStageMap(stage, packed);
        for (uint8_t row = 0; row < STAGE_MAP_ROWS; ++row) {
            for (uint8_t column = 0; column < STAGE_MAP_COLUMNS; ++column) {
                TEST_ASSERT_EQUAL(static_cast<uint8_t>(expanded[row][column]),
                                  static_cast<uint8_t>(packed.get(row, column)));
            }
        }
    }
}

void test_enemy_classes_have_distinct_stats_and_stage_unlocks() {
    const EnemyStats standard = enemyStats(EnemyType::Standard);
    const EnemyStats scout = enemyStats(EnemyType::Scout);
    const EnemyStats heavy = enemyStats(EnemyType::Heavy);
    const EnemyStats sniper = enemyStats(EnemyType::Sniper);
    TEST_ASSERT_TRUE(scout.moveSpeed > standard.moveSpeed);
    TEST_ASSERT_TRUE(standard.moveSpeed > sniper.moveSpeed);
    TEST_ASSERT_TRUE(sniper.moveSpeed > heavy.moveSpeed);
    TEST_ASSERT_EQUAL_UINT8(3, heavy.hitPoints);
    TEST_ASSERT_TRUE(sniper.bulletSpeed > standard.bulletSpeed);
    TEST_ASSERT_TRUE(sniper.fireInterval < standard.fireInterval);
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Standard),
                      static_cast<int>(enemyTypeForStage(4, 5)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Heavy),
                      static_cast<int>(enemyTypeForStage(5, 5)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Heavy),
                      static_cast<int>(enemyTypeForStage(9, 0)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Sniper),
                      static_cast<int>(enemyTypeForStage(10, 0)));
}

void test_snipers_and_bosses_aim_at_closest_player_or_unarmored_headquarters() {
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyAimTarget::Player0),
                      static_cast<int>(closestEnemyAimTarget(
                          0, 0, 10, 0, true, 90, 0, true, 50, 0, false)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyAimTarget::Headquarters),
                      static_cast<int>(closestEnemyAimTarget(
                          75, 0, 10, 0, true, 90, 0, true, 70, 0, false)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyAimTarget::Player1),
                      static_cast<int>(closestEnemyAimTarget(
                          75, 0, 10, 0, true, 90, 0, true, 70, 0, true)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyAimTarget::Headquarters),
                      static_cast<int>(closestEnemyAimTarget(
                          0, 0, 0, 0, false, 0, 0, false, 20, 0, false)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyAimTarget::None),
                      static_cast<int>(closestEnemyAimTarget(
                          0, 0, 0, 0, false, 0, 0, false, 20, 0, true)));
}

void test_tenth_stages_spawn_the_last_enemy_as_a_mini_boss() {
    const uint8_t miniBossStages[] = {10, 20, 30, 40};
    for (const uint8_t stage : miniBossStages) {
        TEST_ASSERT_TRUE(isMiniBossStage(stage));
        TEST_ASSERT_FALSE(isMiniBossSpawn(stage, ENEMIES_PER_STAGE - 2));
        TEST_ASSERT_TRUE(isMiniBossSpawn(stage, ENEMIES_PER_STAGE - 1));
        TEST_ASSERT_FALSE(isMiniBossSpawn(stage, ENEMIES_PER_STAGE));
    }
    TEST_ASSERT_FALSE(isMiniBossStage(9));
    TEST_ASSERT_FALSE(isMiniBossStage(11));
    TEST_ASSERT_FALSE(isMiniBossStage(BATTLE_STAGE_COUNT));
    TEST_ASSERT_FALSE(isMiniBossSpawn(BATTLE_STAGE_COUNT, 0));
}

void test_mini_boss_downgrades_until_standard_tank_is_defeated() {
    EnemyType type = EnemyType::Sniper;
    uint8_t hitPoints = enemyStats(type).hitPoints;
    TEST_ASSERT_EQUAL(static_cast<int>(MiniBossHitResult::PhaseChanged),
                      static_cast<int>(applyMiniBossHit(type, hitPoints)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Heavy), static_cast<int>(type));
    TEST_ASSERT_EQUAL_UINT8(3, hitPoints);

    TEST_ASSERT_EQUAL(static_cast<int>(MiniBossHitResult::Damaged),
                      static_cast<int>(applyMiniBossHit(type, hitPoints)));
    TEST_ASSERT_EQUAL_UINT8(2, hitPoints);
    TEST_ASSERT_EQUAL(static_cast<int>(MiniBossHitResult::Damaged),
                      static_cast<int>(applyMiniBossHit(type, hitPoints)));
    TEST_ASSERT_EQUAL_UINT8(1, hitPoints);

    TEST_ASSERT_EQUAL(static_cast<int>(MiniBossHitResult::PhaseChanged),
                      static_cast<int>(applyMiniBossHit(type, hitPoints)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Scout), static_cast<int>(type));
    TEST_ASSERT_EQUAL_UINT8(1, hitPoints);
    TEST_ASSERT_EQUAL(static_cast<int>(MiniBossHitResult::PhaseChanged),
                      static_cast<int>(applyMiniBossHit(type, hitPoints)));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::Standard), static_cast<int>(type));
    TEST_ASSERT_EQUAL(static_cast<int>(MiniBossHitResult::Defeated),
                      static_cast<int>(applyMiniBossHit(type, hitPoints)));
}

void test_final_stage_is_a_single_super_boss_encounter() {
    const EnemyStats heavy = enemyStats(EnemyType::Heavy);
    const EnemyStats boss = enemyStats(EnemyType::SuperBoss);
    TEST_ASSERT_EQUAL_UINT8(ENEMIES_PER_STAGE,
                            enemiesToDefeatForStage(BATTLE_STAGE_COUNT - 1));
    TEST_ASSERT_EQUAL_UINT8(1, enemiesToDefeatForStage(BATTLE_STAGE_COUNT));
    TEST_ASSERT_EQUAL(static_cast<int>(EnemyType::SuperBoss),
                      static_cast<int>(enemyTypeForStage(BATTLE_STAGE_COUNT, 42)));
    TEST_ASSERT_EQUAL_UINT8(20, boss.hitPoints);
    TEST_ASSERT_TRUE(boss.hitPoints > heavy.hitPoints);
    TEST_ASSERT_TRUE(boss.bulletSpeed > heavy.bulletSpeed);
    TEST_ASSERT_TRUE(boss.fireInterval < heavy.fireInterval);
}

void test_grenade_affects_regular_enemies_but_not_bosses() {
    TEST_ASSERT_TRUE(grenadeAffectsEnemy(EnemyType::Standard));
    TEST_ASSERT_TRUE(grenadeAffectsEnemy(EnemyType::Scout));
    TEST_ASSERT_TRUE(grenadeAffectsEnemy(EnemyType::Heavy));
    TEST_ASSERT_TRUE(grenadeAffectsEnemy(EnemyType::Sniper));
    TEST_ASSERT_FALSE(grenadeAffectsEnemy(EnemyType::SuperBoss));
    TEST_ASSERT_FALSE(grenadeAffectsEnemy(EnemyType::Sniper, true));
}

void test_regular_enemy_kill_accounting_credits_kills_by_type_and_points() {
    uint16_t playerKills[2] = {};
    uint16_t tankKills[2][REGULAR_ENEMY_TYPE_COUNT] = {};
    uint32_t scores[2] = {};

    recordRegularEnemyKill(playerKills, tankKills, scores, 0, EnemyType::Standard);
    recordRegularEnemyKill(playerKills, tankKills, scores, 0, EnemyType::Scout);
    recordRegularEnemyKill(playerKills, tankKills, scores, 1, EnemyType::Heavy);
    recordRegularEnemyKill(playerKills, tankKills, scores, 1, EnemyType::Sniper);
    recordRegularEnemyKill(playerKills, tankKills, scores, 1, EnemyType::SuperBoss);

    TEST_ASSERT_EQUAL_UINT16(2, playerKills[0]);
    TEST_ASSERT_EQUAL_UINT16(2, playerKills[1]);
    TEST_ASSERT_EQUAL_UINT16(1, tankKills[0][0]);
    TEST_ASSERT_EQUAL_UINT16(1, tankKills[0][1]);
    TEST_ASSERT_EQUAL_UINT16(1, tankKills[1][2]);
    TEST_ASSERT_EQUAL_UINT16(1, tankKills[1][3]);
    TEST_ASSERT_EQUAL_UINT32(300, scores[0]);
    TEST_ASSERT_EQUAL_UINT32(700, scores[1]);
}

void test_stage_score_reset_clears_both_players() {
    uint32_t scores[2] = {2500, 1700};

    resetPlayerScores(scores);

    TEST_ASSERT_EQUAL_UINT32(0, scores[0]);
    TEST_ASSERT_EQUAL_UINT32(0, scores[1]);
}

void test_boss_hit_accounting_rewards_each_hit_and_stats_counter_animates() {
    uint16_t bossHits[2] = {};
    uint32_t scores[2] = {};
    recordBossHit(bossHits, scores, 0);
    recordBossHit(bossHits, scores, 0);
    recordBossHit(bossHits, scores, 1);
    recordBossHit(bossHits, scores, 2);

    TEST_ASSERT_EQUAL_UINT16(2, bossHits[0]);
    TEST_ASSERT_EQUAL_UINT16(1, bossHits[1]);
    TEST_ASSERT_EQUAL_UINT32(2000, scores[0]);
    TEST_ASSERT_EQUAL_UINT32(1000, scores[1]);
    TEST_ASSERT_EQUAL_UINT16(0, animatedStatsCount(5, 0));
    TEST_ASSERT_EQUAL_UINT16(2, animatedStatsCount(5, 2 * STATS_COUNTER_STEP_MS));
    TEST_ASSERT_EQUAL_UINT16(5, animatedStatsCount(5, 10 * STATS_COUNTER_STEP_MS));
    TEST_ASSERT_EQUAL_UINT32(STATS_MIN_ITEM_MS, statsCountPhaseDuration(0, 0));
    TEST_ASSERT_EQUAL_UINT32(STATS_MIN_ITEM_MS, statsCountPhaseDuration(2, 3));
    TEST_ASSERT_EQUAL_UINT32(5 * STATS_COUNTER_STEP_MS,
                             statsCountPhaseDuration(5, 2));
    TEST_ASSERT_EQUAL_UINT16(2, animatedStatsPlayerCount(2, 3, 0,
                                                         2 * STATS_COUNTER_STEP_MS));
    TEST_ASSERT_EQUAL_UINT16(2, animatedStatsPlayerCount(2, 3, 1,
                                                         2 * STATS_COUNTER_STEP_MS));
    TEST_ASSERT_EQUAL_UINT16(3, animatedStatsPlayerCount(2, 3, 1,
                                                         3 * STATS_COUNTER_STEP_MS));
    TEST_ASSERT_FALSE(statsCounterIsVisible(0));
    TEST_ASSERT_FALSE(statsCounterIsVisible(STATS_COUNTER_STEP_MS - 1));
    TEST_ASSERT_TRUE(statsCounterIsVisible(STATS_COUNTER_STEP_MS));
    TEST_ASSERT_EQUAL_UINT32(0, animatedStatsValue(1000, 0,
                                                   STATS_SCORE_ANIMATION_MS));
    TEST_ASSERT_EQUAL_UINT32(500, animatedStatsValue(1000,
        STATS_SCORE_ANIMATION_MS / 2, STATS_SCORE_ANIMATION_MS));
    TEST_ASSERT_EQUAL_UINT32(1000, animatedStatsValue(1000,
        STATS_SCORE_ANIMATION_MS, STATS_SCORE_ANIMATION_MS));
    TEST_ASSERT_FALSE(statsMayContinue(STATS_MIN_DISPLAY_MS - 1,
                                       STATS_MIN_DISPLAY_MS));
    TEST_ASSERT_TRUE(statsMayContinue(STATS_MIN_DISPLAY_MS,
                                      STATS_MIN_DISPLAY_MS));
    TEST_ASSERT_FALSE(statsMayContinue(2999, 3000));
    TEST_ASSERT_TRUE(statsMayContinue(3000, 3000));
    TEST_ASSERT_EQUAL(static_cast<int>(StatsCompletionAction::NextStage),
                      static_cast<int>(statsCompletionAction(true)));
    TEST_ASSERT_EQUAL(static_cast<int>(StatsCompletionAction::GameOver),
                      static_cast<int>(statsCompletionAction(false)));
}

void test_stats_score_ticker_only_ticks_when_a_score_increases() {
    StatsScoreTicker ticker;
    TEST_ASSERT_FALSE(ticker.update(0, 0));
    TEST_ASSERT_TRUE(ticker.update(100, 0));
    TEST_ASSERT_FALSE(ticker.update(100, 0));
    TEST_ASSERT_TRUE(ticker.update(100, 200));

    ticker.reset();
    TEST_ASSERT_FALSE(ticker.update(0, 0));
}

void test_stats_counter_ticker_ticks_for_each_players_tank_count() {
    StatsCounterTicker ticker;
    TEST_ASSERT_FALSE(ticker.update(0, 0, 0));
    TEST_ASSERT_TRUE(ticker.update(0, 1, 0));
    TEST_ASSERT_FALSE(ticker.update(0, 1, 0));
    TEST_ASSERT_TRUE(ticker.update(0, 1, 1));
    TEST_ASSERT_FALSE(ticker.update(1, 0, 0));
    TEST_ASSERT_TRUE(ticker.update(1, 0, 2));
    TEST_ASSERT_FALSE(ticker.update(REGULAR_ENEMY_TYPE_COUNT + 1, 1, 1));

    ticker.reset();
    TEST_ASSERT_FALSE(ticker.update(0, 0, 0));
}

void test_total_enemy_spawns_are_limited_per_stage() {
    const uint8_t stages[] = {1, static_cast<uint8_t>(BATTLE_STAGE_COUNT - 1),
                              BATTLE_STAGE_COUNT};
    for (const uint8_t stage : stages) {
        const uint8_t spawnLimit = enemiesToDefeatForStage(stage);
        for (uint8_t spawned = 0; spawned < spawnLimit; ++spawned) {
            TEST_ASSERT_TRUE(canSpawnStageEnemy(stage, spawned));
        }
        TEST_ASSERT_FALSE(canSpawnStageEnemy(stage, spawnLimit));
    }
}

void test_campaign_stage_wraps_after_final_stage() {
    TEST_ASSERT_EQUAL_UINT8(2, nextCampaignStage(1));
    TEST_ASSERT_EQUAL_UINT8(BATTLE_STAGE_COUNT, nextCampaignStage(BATTLE_STAGE_COUNT - 1));
    TEST_ASSERT_EQUAL_UINT8(1, nextCampaignStage(BATTLE_STAGE_COUNT));
}

void test_rectangles_touching_at_edge_do_not_overlap() {
    TEST_ASSERT_FALSE(rectanglesOverlap(0, 0, 10, 10, 10, 0, 10, 10));
    TEST_ASSERT_FALSE(rectanglesOverlap(0, 0, 10, 10, 0, 10, 10, 10));
}

void test_rectangles_intersect() {
    TEST_ASSERT_TRUE(rectanglesOverlap(0, 0, 10, 10, 9, 9, 10, 10));
    TEST_ASSERT_FALSE(rectanglesOverlap(0, 0, 10, 10, 11, 11, 10, 10));
}

void test_bullets_intersecting_between_ticks_collide() {
    TEST_ASSERT_TRUE(movingRectanglesOverlap(0, 10, 20, 10, 4, 4,
                                             10, 0, 10, 20, 4, 4));
    TEST_ASSERT_TRUE(movingRectanglesOverlap(0, 0, 12, 0, 4, 4,
                                             12, 0, 0, 0, 4, 4));
    TEST_ASSERT_FALSE(movingRectanglesOverlap(0, 0, 20, 0, 4, 4,
                                              10, 10, 10, 10, 4, 4));
}

void test_only_player_and_enemy_bullets_are_opponents() {
    TEST_ASSERT_TRUE(opposingBulletOwners(0, 2));
    TEST_ASSERT_TRUE(opposingBulletOwners(1, 2));
    TEST_ASSERT_FALSE(opposingBulletOwners(0, 1));
    TEST_ASSERT_FALSE(opposingBulletOwners(2, 3));
}

void test_enemy_kills_are_credited_to_the_player_who_fired_the_final_shot() {
    uint8_t kills[2] = {0, 0};
    recordPlayerKill(kills, 0);
    recordPlayerKill(kills, 1);
    recordPlayerKill(kills, 1);
    recordPlayerKill(kills, 2);

    TEST_ASSERT_EQUAL_UINT8(1, kills[0]);
    TEST_ASSERT_EQUAL_UINT8(2, kills[1]);
}

void test_power_up_drop_chance_and_random_types() {
    TEST_ASSERT_TRUE(powerUpDropsOnRoll(0));
    TEST_ASSERT_FALSE(powerUpDropsOnRoll(1));
    TEST_ASSERT_FALSE(powerUpDropsOnRoll(2));
    TEST_ASSERT_FALSE(powerUpDropsOnRoll(3));
    TEST_ASSERT_TRUE(powerUpDropsOnRoll(4));

    TEST_ASSERT_EQUAL(static_cast<int>(PowerUpType::Heart),
                      static_cast<int>(powerUpFromChoice(0)));
    TEST_ASSERT_EQUAL(static_cast<int>(PowerUpType::Armor),
                      static_cast<int>(powerUpFromChoice(1)));
    TEST_ASSERT_EQUAL(static_cast<int>(PowerUpType::Grenade),
                      static_cast<int>(powerUpFromChoice(2)));
    TEST_ASSERT_EQUAL(static_cast<int>(PowerUpType::Invulnerability),
                      static_cast<int>(powerUpFromChoice(3)));
    TEST_ASSERT_EQUAL(static_cast<int>(PowerUpType::Heart),
                      static_cast<int>(powerUpFromChoice(4)));
}

void test_power_ups_spawn_only_on_passable_tiles() {
    TEST_ASSERT_TRUE(isPowerUpTile(MapTile::Empty));
    TEST_ASSERT_TRUE(isPowerUpTile(MapTile::Bush));
    TEST_ASSERT_FALSE(isPowerUpTile(MapTile::Brick));
    TEST_ASSERT_FALSE(isPowerUpTile(MapTile::Steel));
    TEST_ASSERT_FALSE(isPowerUpTile(MapTile::Base));
}

void test_headquarters_armor_becomes_bricks_after_expiration() {
    PackedStageMap map;
    generatePackedStageMap(1, map);
    setHeadquartersArmor(map, true);

    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW - 1,
                                                   HEADQUARTERS_COLUMN - 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW - 1,
                                                   HEADQUARTERS_COLUMN)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW - 1,
                                                   HEADQUARTERS_COLUMN + 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW,
                                                   HEADQUARTERS_COLUMN - 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW,
                                                   HEADQUARTERS_COLUMN + 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Base),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW, HEADQUARTERS_COLUMN)));

    setHeadquartersArmor(map, false);
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW - 1,
                                                   HEADQUARTERS_COLUMN - 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW - 1,
                                                   HEADQUARTERS_COLUMN)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW - 1,
                                                   HEADQUARTERS_COLUMN + 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW,
                                                   HEADQUARTERS_COLUMN - 1)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick),
                      static_cast<uint8_t>(map.get(HEADQUARTERS_ROW,
                                                   HEADQUARTERS_COLUMN + 1)));
}

void test_armor_deadline_handles_millis_wraparound() {
    TEST_ASSERT_FALSE(deadlineReached(100, 200));
    TEST_ASSERT_TRUE(deadlineReached(200, 200));
    TEST_ASSERT_TRUE(deadlineReached(300, 200));
    TEST_ASSERT_FALSE(deadlineReached(0xFFFFFFF0u, 20u));
    TEST_ASSERT_TRUE(deadlineReached(20u, 20u));
}

void test_player_invulnerability_duration_and_extension() {
    uint32_t expiresAt = 0;
    TEST_ASSERT_FALSE(isInvulnerable(100u, expiresAt));

    grantInvulnerability(100u, PLAYER_SPAWN_INVULNERABILITY_MS, expiresAt);
    TEST_ASSERT_EQUAL_UINT32(5100u, expiresAt);
    TEST_ASSERT_TRUE(isInvulnerable(100u, expiresAt));
    TEST_ASSERT_TRUE(isInvulnerable(5099u, expiresAt));
    TEST_ASSERT_FALSE(isInvulnerable(5100u, expiresAt));

    grantInvulnerability(5000u, INVULNERABILITY_POWER_UP_MS, expiresAt);
    TEST_ASSERT_EQUAL_UINT32(35000u, expiresAt);
    grantInvulnerability(30000u, INVULNERABILITY_POWER_UP_MS, expiresAt);
    TEST_ASSERT_EQUAL_UINT32(60000u, expiresAt);

    expiresAt = 100000u;
    grantInvulnerability(50000u, INVULNERABILITY_POWER_UP_MS, expiresAt);
    TEST_ASSERT_EQUAL_UINT32(100000u, expiresAt);
}

void test_spawn_and_bonus_protection_are_independent() {
    const uint32_t spawnExpiresAt = 5100u;
    uint32_t bonusExpiresAt = 0;
    TEST_ASSERT_TRUE(isPlayerProtected(100u, spawnExpiresAt, bonusExpiresAt));
    TEST_ASSERT_TRUE(isPlayerProtected(5099u, spawnExpiresAt, bonusExpiresAt));
    TEST_ASSERT_FALSE(isPlayerProtected(5100u, spawnExpiresAt, bonusExpiresAt));

    bonusExpiresAt = 30100u;
    TEST_ASSERT_TRUE(isPlayerProtected(5100u, spawnExpiresAt, bonusExpiresAt));
    TEST_ASSERT_TRUE(isPlayerProtected(30099u, spawnExpiresAt, bonusExpiresAt));
    TEST_ASSERT_FALSE(isPlayerProtected(30100u, spawnExpiresAt, bonusExpiresAt));
}

void test_player_invulnerability_handles_millis_wraparound() {
    uint32_t expiresAt = 0;
    const uint32_t now = 0xFFFFFF00u;
    grantInvulnerability(now, 1000u, expiresAt);
    TEST_ASSERT_EQUAL_UINT32(744u, expiresAt);
    TEST_ASSERT_TRUE(isInvulnerable(now, expiresAt));
    TEST_ASSERT_TRUE(isInvulnerable(743u, expiresAt));
    TEST_ASSERT_FALSE(isInvulnerable(744u, expiresAt));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_control_gate_waits_for_neutral_inputs_and_rejects_bounce);
    RUN_TEST(test_control_gate_settle_timer_handles_millis_wraparound);
    RUN_TEST(test_centered_joystick_is_neutral);
    RUN_TEST(test_joystick_selects_cardinal_directions);
    RUN_TEST(test_joystick_uses_dominant_axis_for_diagonals);
    RUN_TEST(test_joystick_direction_inversion);
    RUN_TEST(test_player_lives_persist_and_zero_lives_reset_for_next_stage);
    RUN_TEST(test_heart_goes_to_collector_or_teammate_with_a_five_life_cap);
    RUN_TEST(test_only_map_obstacles_are_solid);
    RUN_TEST(test_sand_slows_every_tank_by_thirty_percent);
    RUN_TEST(test_all_stage_maps_are_deterministic_and_unique);
    RUN_TEST(test_game_over_stage_selection_limits_and_adjustment);
    RUN_TEST(test_stage_maps_keep_spawns_and_headquarters_clear);
    RUN_TEST(test_stage_bricks_increase_with_level_without_overwriting_reserved_cells);
    RUN_TEST(test_packed_maps_round_trip_every_tile);
    RUN_TEST(test_enemy_classes_have_distinct_stats_and_stage_unlocks);
    RUN_TEST(test_snipers_and_bosses_aim_at_closest_player_or_unarmored_headquarters);
    RUN_TEST(test_tenth_stages_spawn_the_last_enemy_as_a_mini_boss);
    RUN_TEST(test_mini_boss_downgrades_until_standard_tank_is_defeated);
    RUN_TEST(test_final_stage_is_a_single_super_boss_encounter);
    RUN_TEST(test_grenade_affects_regular_enemies_but_not_bosses);
    RUN_TEST(test_regular_enemy_kill_accounting_credits_kills_by_type_and_points);
    RUN_TEST(test_stage_score_reset_clears_both_players);
    RUN_TEST(test_boss_hit_accounting_rewards_each_hit_and_stats_counter_animates);
    RUN_TEST(test_stats_score_ticker_only_ticks_when_a_score_increases);
    RUN_TEST(test_stats_counter_ticker_ticks_for_each_players_tank_count);
    RUN_TEST(test_total_enemy_spawns_are_limited_per_stage);
    RUN_TEST(test_campaign_stage_wraps_after_final_stage);
    RUN_TEST(test_rectangles_touching_at_edge_do_not_overlap);
    RUN_TEST(test_rectangles_intersect);
    RUN_TEST(test_bullets_intersecting_between_ticks_collide);
    RUN_TEST(test_only_player_and_enemy_bullets_are_opponents);
    RUN_TEST(test_enemy_kills_are_credited_to_the_player_who_fired_the_final_shot);
    RUN_TEST(test_power_up_drop_chance_and_random_types);
    RUN_TEST(test_power_ups_spawn_only_on_passable_tiles);
    RUN_TEST(test_headquarters_armor_becomes_bricks_after_expiration);
    RUN_TEST(test_armor_deadline_handles_millis_wraparound);
    RUN_TEST(test_player_invulnerability_duration_and_extension);
    RUN_TEST(test_spawn_and_bonus_protection_are_independent);
    RUN_TEST(test_player_invulnerability_handles_millis_wraparound);
    return UNITY_END();
}