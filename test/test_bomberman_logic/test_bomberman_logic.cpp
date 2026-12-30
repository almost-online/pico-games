#include <unity.h>

#include "bomberman_logic.h"
#include "sprites.h"

using namespace AtomicBomberman;

void test_generated_map_is_deterministic_and_has_safe_spawn_exits() {
    Tile first[GRID_HEIGHT][GRID_WIDTH];
    Tile second[GRID_HEIGHT][GRID_WIDTH];
    generateMap(first, 0x12345678u);
    generateMap(second, 0x12345678u);

    uint16_t softTiles = 0;
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            TEST_ASSERT_EQUAL(static_cast<int>(first[y][x]),
                              static_cast<int>(second[y][x]));
            if (first[y][x] == Tile::Soft) {
                ++softTiles;
            }
        }
    }
    TEST_ASSERT_GREATER_THAN(0, softTiles);
    for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
        TEST_ASSERT_TRUE(spawnExitsAreClear(first, spawn));
    }

    for (uint32_t seed = 0; seed < 32; ++seed) {
        generateMap(first, seed);
        for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
            TEST_ASSERT_TRUE(spawnExitsAreClear(first, spawn));
        }
    }
}

void test_map_has_hard_border_and_even_even_pillars() {
    Tile map[GRID_HEIGHT][GRID_WIDTH];
    generateMap(map, 42);
    for (uint8_t coordinate = 0; coordinate < GRID_WIDTH; ++coordinate) {
        TEST_ASSERT_EQUAL(static_cast<int>(Tile::Hard),
                          static_cast<int>(map[0][coordinate]));
        TEST_ASSERT_EQUAL(static_cast<int>(Tile::Hard),
                          static_cast<int>(map[GRID_HEIGHT - 1][coordinate]));
        TEST_ASSERT_EQUAL(static_cast<int>(Tile::Hard),
                          static_cast<int>(map[coordinate][0]));
        TEST_ASSERT_EQUAL(static_cast<int>(Tile::Hard),
                          static_cast<int>(map[coordinate][GRID_WIDTH - 1]));
    }
    TEST_ASSERT_EQUAL(static_cast<int>(Tile::Hard),
                      static_cast<int>(map[4][4]));
}

void test_spawn_selection_wraps_and_avoids_the_other_human() {
    TEST_ASSERT_EQUAL_UINT8(2, adjustSpawnSlot(1, 1, 4));
    TEST_ASSERT_EQUAL_UINT8(5, adjustSpawnSlot(0, -1, 2));
    TEST_ASSERT_EQUAL_UINT8(1, adjustSpawnSlot(3, -1, 2));
}

void test_cpu_cannot_place_bombs_on_even_even_crossings() {
    TEST_ASSERT_FALSE(cpuMayPlaceBomb(2, 4));
    TEST_ASSERT_FALSE(cpuMayPlaceBomb(0, 0));
    TEST_ASSERT_TRUE(cpuMayPlaceBomb(1, 2));
    TEST_ASSERT_TRUE(cpuMayPlaceBomb(3, 5));
    TEST_ASSERT_FALSE(cpuMayPlaceBomb(-1, 3));
}

void test_blast_stops_at_hard_and_soft_tiles() {
    Tile map[GRID_HEIGHT][GRID_WIDTH];
    bool blast[GRID_HEIGHT][GRID_WIDTH];
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            map[y][x] = Tile::Empty;
        }
    }
    map[5][6] = Tile::Soft;
    map[4][5] = Tile::Hard;
    calculateBlast(map, 5, 5, 4, blast);

    TEST_ASSERT_TRUE(blast[5][5]);
    TEST_ASSERT_TRUE(blast[5][6]);
    TEST_ASSERT_FALSE(blast[5][7]);
    TEST_ASSERT_FALSE(blast[4][5]);
    TEST_ASSERT_FALSE(blast[3][5]);
    TEST_ASSERT_TRUE(blast[5][1]);
    TEST_ASSERT_TRUE(blast[9][5]);
    TEST_ASSERT_FALSE(blast[10][5]);
}

void test_escape_route_must_reach_a_safe_cell_before_fuse() {
    Tile map[GRID_HEIGHT][GRID_WIDTH];
    bool blocked[GRID_HEIGHT][GRID_WIDTH] = {};
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            map[y][x] = Tile::Empty;
        }
    }
    TEST_ASSERT_FALSE(hasEscapeRoute(map, 5, 5, 2, 1, blocked));
    TEST_ASSERT_TRUE(hasEscapeRoute(map, 5, 5, 2, 2, blocked));

    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            blocked[y][x] = true;
        }
    }
    TEST_ASSERT_FALSE(hasEscapeRoute(map, 5, 5, 2, 8, blocked));
}

void test_bonus_upgrades_have_caps_and_trail_is_persistent() {
    Upgrades upgrades = defaultUpgrades();
    TEST_ASSERT_EQUAL_UINT8(1, upgrades.bombCapacity);
    TEST_ASSERT_EQUAL_UINT8(2, upgrades.blastRange);
    TEST_ASSERT_EQUAL_UINT16(DEFAULT_SPEED_INTERVAL_MS, upgrades.speedIntervalMs);
    TEST_ASSERT_FALSE(upgrades.bombTrail);

    for (uint8_t count = 0; count < MAX_PLAYER_BOMBS + 2; ++count) {
        applyBonus(upgrades, Bonus::ExtraBomb);
    }
    for (uint8_t count = 0; count < MAX_BLAST_RANGE + 2; ++count) {
        applyBonus(upgrades, Bonus::ExtraRange);
    }
    for (uint8_t count = 0; count < 12; ++count) {
        applyBonus(upgrades, Bonus::Speed);
    }
    applyBonus(upgrades, Bonus::BombTrail);
    applyBonus(upgrades, Bonus::Kick);
    applyBonus(upgrades, Bonus::LineBomb);
    applyBonus(upgrades, Bonus::Trigger);

    TEST_ASSERT_EQUAL_UINT8(MAX_PLAYER_BOMBS, upgrades.bombCapacity);
    TEST_ASSERT_EQUAL_UINT8(MAX_BLAST_RANGE, upgrades.blastRange);
    TEST_ASSERT_EQUAL_UINT16(MIN_SPEED_INTERVAL_MS, upgrades.speedIntervalMs);
    TEST_ASSERT_TRUE(upgrades.bombTrail);
    TEST_ASSERT_TRUE(upgrades.kickBombs);
    TEST_ASSERT_TRUE(upgrades.lineBomb);
    TEST_ASSERT_TRUE(upgrades.triggerFuse);

    Upgrades cursed = defaultUpgrades();
    applyBonus(cursed, Bonus::Skull);
    TEST_ASSERT_EQUAL_UINT8(1, cursed.blastRange);
    TEST_ASSERT_EQUAL_UINT16(DEFAULT_SPEED_INTERVAL_MS + 40,
                             cursed.speedIntervalMs);
}

void test_sprite_data_uses_the_compact_4bit_20_by_20_format() {
    TEST_ASSERT_EQUAL_UINT8(20, BombermanSprites::TILE_SIZE);
    TEST_ASSERT_EQUAL_UINT8(0, BombermanSprites::TRANSPARENT_IDX);
    TEST_ASSERT_EQUAL_UINT16(0xFFFF, BombermanSprites::PALETTE[15]);
    TEST_ASSERT_EQUAL_UINT16(0xFFFF, BombermanSprites::PLAYER_COLORS[0]);
    TEST_ASSERT_EQUAL_UINT16(0x07E0, BombermanSprites::PLAYER_COLORS[1]);
    TEST_ASSERT_EQUAL_UINT16(200, sizeof(BombermanSprites::SPR_WALL));
    TEST_ASSERT_EQUAL_UINT16(200, sizeof(BombermanSprites::SPR_CRATE));
    TEST_ASSERT_EQUAL_UINT16(200, sizeof(BombermanSprites::SPR_BOMB));
    TEST_ASSERT_EQUAL_UINT16(200, sizeof(BombermanSprites::SPR_PLAYER));
    TEST_ASSERT_EQUAL_UINT16(200, sizeof(BombermanSprites::SPR_EXPLOSION_CENTER));
}

void test_scores_and_last_player_result() {
    bool alive[PLAYER_COUNT] = {false, false, false, false, false, false};
    TEST_ASSERT_EQUAL_INT(-1, lastPlayerStanding(alive));
    alive[4] = true;
    TEST_ASSERT_EQUAL_INT(4, lastPlayerStanding(alive));
    alive[1] = true;
    TEST_ASSERT_EQUAL_INT(-1, lastPlayerStanding(alive));
    TEST_ASSERT_EQUAL_UINT16(100, pointsForElimination());
    TEST_ASSERT_EQUAL_UINT16(10, pointsForBonus());
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_generated_map_is_deterministic_and_has_safe_spawn_exits);
    RUN_TEST(test_map_has_hard_border_and_even_even_pillars);
    RUN_TEST(test_spawn_selection_wraps_and_avoids_the_other_human);
    RUN_TEST(test_cpu_cannot_place_bombs_on_even_even_crossings);
    RUN_TEST(test_blast_stops_at_hard_and_soft_tiles);
    RUN_TEST(test_escape_route_must_reach_a_safe_cell_before_fuse);
    RUN_TEST(test_bonus_upgrades_have_caps_and_trail_is_persistent);
    RUN_TEST(test_sprite_data_uses_the_compact_4bit_20_by_20_format);
    RUN_TEST(test_scores_and_last_player_result);
    return UNITY_END();
}