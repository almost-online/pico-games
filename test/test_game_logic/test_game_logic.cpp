#include <unity.h>

#include "game_logic.h"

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

void test_only_map_obstacles_are_solid() {
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Brick));
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Steel));
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Base));
    TEST_ASSERT_TRUE(isSolidTile(MapTile::Water));
    TEST_ASSERT_FALSE(isSolidTile(MapTile::Bush));
    TEST_ASSERT_FALSE(isSolidTile(MapTile::Empty));
    TEST_ASSERT_FALSE(isBulletBlockingTile(MapTile::Water));
    TEST_ASSERT_TRUE(isBulletBlockingTile(MapTile::Steel));
}

void test_all_36_stage_maps_are_deterministic_and_unique() {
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

void test_game_over_stage_skip_limits_and_targets() {
    TEST_ASSERT_EQUAL_UINT8(35, maximumStageSkips(1));
    TEST_ASSERT_EQUAL_UINT8(1, clampStageSkipCount(1, 0));
    TEST_ASSERT_EQUAL_UINT8(35, clampStageSkipCount(1, 36));
    TEST_ASSERT_EQUAL_UINT8(1, adjustStageSkipCount(1, 1, -1));
    TEST_ASSERT_EQUAL_UINT8(2, adjustStageSkipCount(1, 1, 1));
    TEST_ASSERT_EQUAL_UINT8(35, adjustStageSkipCount(1, 35, 1));
    TEST_ASSERT_EQUAL_UINT8(1, maximumStageSkips(35));
    TEST_ASSERT_EQUAL_UINT8(36, stageAfterSkipping(1, 35));
    TEST_ASSERT_EQUAL_UINT8(36, stageAfterSkipping(35, 1));
    TEST_ASSERT_EQUAL_UINT8(0, maximumStageSkips(36));
    TEST_ASSERT_EQUAL_UINT8(0, clampStageSkipCount(36, 1));
    TEST_ASSERT_EQUAL_UINT8(36, stageAfterSkipping(36, 1));
}

void test_stage_maps_keep_spawns_and_headquarters_clear() {
    MapTile map[STAGE_MAP_ROWS][STAGE_MAP_COLUMNS];
    for (uint8_t stage = 1; stage <= BATTLE_STAGE_COUNT; ++stage) {
        generateStageMap(stage, map);
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Base),
                          static_cast<uint8_t>(map[16][6]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[1][2]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[1][6]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[1][10]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[14][2]));
        TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Empty),
                          static_cast<uint8_t>(map[14][10]));
    }
}

void test_packed_maps_round_trip_every_tile() {
    static_assert(PACKED_STAGE_MAP_BYTES == 126, "packed 14x18 map should use 126 bytes");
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

void test_campaign_stage_wraps_after_stage_36() {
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

    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel), static_cast<uint8_t>(map.get(15, 5)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel), static_cast<uint8_t>(map.get(15, 6)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel), static_cast<uint8_t>(map.get(15, 7)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel), static_cast<uint8_t>(map.get(16, 5)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Steel), static_cast<uint8_t>(map.get(16, 7)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Base), static_cast<uint8_t>(map.get(16, 6)));

    setHeadquartersArmor(map, false);
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick), static_cast<uint8_t>(map.get(15, 5)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick), static_cast<uint8_t>(map.get(15, 6)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick), static_cast<uint8_t>(map.get(15, 7)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick), static_cast<uint8_t>(map.get(16, 5)));
    TEST_ASSERT_EQUAL(static_cast<uint8_t>(MapTile::Brick), static_cast<uint8_t>(map.get(16, 7)));
}

void test_armor_deadline_handles_millis_wraparound() {
    TEST_ASSERT_FALSE(deadlineReached(100, 200));
    TEST_ASSERT_TRUE(deadlineReached(200, 200));
    TEST_ASSERT_TRUE(deadlineReached(300, 200));
    TEST_ASSERT_FALSE(deadlineReached(0xFFFFFFF0u, 20u));
    TEST_ASSERT_TRUE(deadlineReached(20u, 20u));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_centered_joystick_is_neutral);
    RUN_TEST(test_joystick_selects_cardinal_directions);
    RUN_TEST(test_joystick_uses_dominant_axis_for_diagonals);
    RUN_TEST(test_joystick_direction_inversion);
    RUN_TEST(test_only_map_obstacles_are_solid);
    RUN_TEST(test_all_36_stage_maps_are_deterministic_and_unique);
    RUN_TEST(test_game_over_stage_skip_limits_and_targets);
    RUN_TEST(test_stage_maps_keep_spawns_and_headquarters_clear);
    RUN_TEST(test_packed_maps_round_trip_every_tile);
    RUN_TEST(test_enemy_classes_have_distinct_stats_and_stage_unlocks);
    RUN_TEST(test_campaign_stage_wraps_after_stage_36);
    RUN_TEST(test_rectangles_touching_at_edge_do_not_overlap);
    RUN_TEST(test_rectangles_intersect);
    RUN_TEST(test_bullets_intersecting_between_ticks_collide);
    RUN_TEST(test_only_player_and_enemy_bullets_are_opponents);
    RUN_TEST(test_enemy_kills_are_credited_to_the_player_who_fired_the_final_shot);
    RUN_TEST(test_power_up_drop_chance_and_random_types);
    RUN_TEST(test_power_ups_spawn_only_on_passable_tiles);
    RUN_TEST(test_headquarters_armor_becomes_bricks_after_expiration);
    RUN_TEST(test_armor_deadline_handles_millis_wraparound);
    return UNITY_END();
}