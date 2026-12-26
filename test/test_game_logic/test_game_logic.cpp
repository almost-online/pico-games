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
    TEST_ASSERT_TRUE(heavy.moveSpeed < standard.moveSpeed);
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

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_centered_joystick_is_neutral);
    RUN_TEST(test_joystick_selects_cardinal_directions);
    RUN_TEST(test_joystick_uses_dominant_axis_for_diagonals);
    RUN_TEST(test_joystick_direction_inversion);
    RUN_TEST(test_only_map_obstacles_are_solid);
    RUN_TEST(test_all_36_stage_maps_are_deterministic_and_unique);
    RUN_TEST(test_stage_maps_keep_spawns_and_headquarters_clear);
    RUN_TEST(test_packed_maps_round_trip_every_tile);
    RUN_TEST(test_enemy_classes_have_distinct_stats_and_stage_unlocks);
    RUN_TEST(test_campaign_stage_wraps_after_stage_36);
    RUN_TEST(test_rectangles_touching_at_edge_do_not_overlap);
    RUN_TEST(test_rectangles_intersect);
    RUN_TEST(test_bullets_intersecting_between_ticks_collide);
    RUN_TEST(test_only_player_and_enemy_bullets_are_opponents);
    return UNITY_END();
}