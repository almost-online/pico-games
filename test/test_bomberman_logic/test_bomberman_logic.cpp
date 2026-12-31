#include <unity.h>

#include "bomberman_logic.h"
#include "sprites.h"

using namespace AtomicBomberman;

void test_generated_map_is_deterministic_with_safe_spawn_l_paths() {
    Tile first[GRID_HEIGHT][GRID_WIDTH];
    Tile second[GRID_HEIGHT][GRID_WIDTH];
    generateMap(first, 0x12345678u);
    generateMap(second, 0x12345678u);

    uint16_t softTiles = 0;
    uint16_t crateCandidates = 0;
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            TEST_ASSERT_EQUAL(static_cast<int>(first[y][x]),
                              static_cast<int>(second[y][x]));
            if (first[y][x] == Tile::Soft) {
                ++softTiles;
            }
            if (first[y][x] != Tile::Hard && !isProtectedSpawnCell(x, y)) {
                ++crateCandidates;
            }
        }
    }
    TEST_ASSERT_EQUAL_UINT16(crateCandidates * 75 / 100, softTiles);
    for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
        TEST_ASSERT_TRUE(spawnLIsClear(first, spawn));
    }

    for (uint32_t seed = 0; seed < 32; ++seed) {
        generateMap(first, seed);
        for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
            TEST_ASSERT_TRUE(spawnLIsClear(first, spawn));
        }
    }
}

void test_map_has_hard_border_and_even_even_pillars() {
    Tile map[GRID_HEIGHT][GRID_WIDTH];
    generateMap(map, 42);
    TEST_ASSERT_EQUAL_UINT8(15, GRID_WIDTH);
    TEST_ASSERT_EQUAL_UINT8(11, GRID_HEIGHT);
    for (uint8_t y = 0; y < GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < GRID_WIDTH; ++x) {
            const bool edge = x == 0 || y == 0 || x == GRID_WIDTH - 1 ||
                              y == GRID_HEIGHT - 1;
            const bool evenEven = (x & 1u) == 0 && (y & 1u) == 0;
            TEST_ASSERT_EQUAL(edge || evenEven,
                              map[y][x] == Tile::Hard);
        }
    }

    const Point expectedSpawns[PLAYER_COUNT] = {
        {1, 1}, {13, 1}, {1, 9}, {13, 9}, {7, 1}, {7, 9}};
    for (uint8_t spawn = 0; spawn < PLAYER_COUNT; ++spawn) {
        TEST_ASSERT_EQUAL_INT8(expectedSpawns[spawn].x, SPAWN_POINTS[spawn].x);
        TEST_ASSERT_EQUAL_INT8(expectedSpawns[spawn].y, SPAWN_POINTS[spawn].y);
    }
}

void test_spawn_selection_wraps_and_avoids_the_other_human() {
    TEST_ASSERT_EQUAL_UINT8(2, adjustSpawnSlot(1, 1, 4));
    TEST_ASSERT_EQUAL_UINT8(5, adjustSpawnSlot(0, -1, 2));
    TEST_ASSERT_EQUAL_UINT8(1, adjustSpawnSlot(3, -1, 2));
}

void test_bot_count_stays_within_participant_limits() {
    TEST_ASSERT_EQUAL_UINT8(1, normalizeBotCount(1, 0));
    TEST_ASSERT_EQUAL_UINT8(4, normalizeBotCount(1, 5));
    TEST_ASSERT_EQUAL_UINT8(0, normalizeBotCount(2, 0));
    TEST_ASSERT_EQUAL_UINT8(4, normalizeBotCount(2, 5));
    TEST_ASSERT_EQUAL_UINT8(1, adjustBotCount(1, 1, -1));
    TEST_ASSERT_EQUAL_UINT8(2, adjustBotCount(1, 1, 1));
    TEST_ASSERT_EQUAL_UINT8(0, adjustBotCount(2, 0, -1));
    TEST_ASSERT_EQUAL_UINT8(4, adjustBotCount(2, 4, 1));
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
    TEST_ASSERT_EQUAL_UINT16(200, DEFAULT_SPEED_INTERVAL_MS);
    TEST_ASSERT_EQUAL_UINT16(600, MAX_SPEED_INTERVAL_MS);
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
    applyBonus(upgrades, Bonus::Speed);
    TEST_ASSERT_EQUAL_UINT16(DEFAULT_SPEED_INTERVAL_MS - 15,
                             upgrades.speedIntervalMs);
    for (uint8_t count = 0; count < 24; ++count) {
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

void test_deathmatch_rules_and_kill_tally() {
    TEST_ASSERT_EQUAL_UINT32(5000, EXIT_COMBO_HOLD_MS);
    TEST_ASSERT_FALSE(exitComboHeld(false, true, false));
    TEST_ASSERT_FALSE(exitComboHeld(true, false, false));
    TEST_ASSERT_TRUE(exitComboHeld(true, true, false));
    TEST_ASSERT_TRUE(exitComboHeld(true, false, true));
    TEST_ASSERT_FALSE(exitComboHoldElapsed(4999, 0));
    TEST_ASSERT_TRUE(exitComboHoldElapsed(5000, 0));
    const uint32_t exitWrapStart = 0xFFFFFF00u;
    TEST_ASSERT_FALSE(exitComboHoldElapsed(exitWrapStart + 4999u, exitWrapStart));
    TEST_ASSERT_TRUE(exitComboHoldElapsed(exitWrapStart + 5000u, exitWrapStart));
    TEST_ASSERT_EQUAL_UINT32(10000, RESULTS_REWARD_WINDOW_MS);
    TEST_ASSERT_FALSE(resultsGraceElapsed(9999, 0));
    TEST_ASSERT_TRUE(resultsGraceElapsed(10000, 0));
    TEST_ASSERT_FALSE(resultsReady(true, false, false, 0, 0));
    TEST_ASSERT_TRUE(resultsReady(true, true, false, 0, 0));
    TEST_ASSERT_FALSE(resultsReady(false, true, false, 10000, 0));
    TEST_ASSERT_FALSE(resultsReady(false, true, true, 9999, 0));
    TEST_ASSERT_TRUE(resultsReady(false, true, true, 10000, 0));
    TEST_ASSERT_TRUE(canMoveThroughCell(true, false, false));
    TEST_ASSERT_FALSE(canMoveThroughCell(true, true, false));
    TEST_ASSERT_FALSE(canMoveThroughCell(false, false, false));
    TEST_ASSERT_FALSE(canMoveThroughCell(true, false, true));
    TEST_ASSERT_TRUE(flameCanDamagePlayer(100, 200, false, 0));
    TEST_ASSERT_FALSE(flameCanDamagePlayer(200, 200, false, 0));
    TEST_ASSERT_FALSE(flameCanDamagePlayer(0x90000000u, 0, false, 0));
    TEST_ASSERT_FALSE(flameCanDamagePlayer(100, 200, true, 300));
    TEST_ASSERT_TRUE(flameCanDamagePlayer(300, 400, true, 300));
    TEST_ASSERT_TRUE(flameCanDamagePlayer(0xFFFFFF00u, 0x00000020u, false, 0));
    TEST_ASSERT_FALSE(flameCanDamagePlayer(0x00000020u, 0x00000020u, false, 0));
    const uint32_t wrapStart = 0xFFFFFF00u;
    TEST_ASSERT_FALSE(resultsGraceElapsed(wrapStart + 9999u, wrapStart));
    TEST_ASSERT_TRUE(resultsGraceElapsed(wrapStart + 10000u, wrapStart));
    TEST_ASSERT_EQUAL_UINT32(150000, DEATHMATCH_DURATION_MS);
    TEST_ASSERT_EQUAL_UINT32(2000, DEATHMATCH_RESPAWN_DELAY_MS);
    TEST_ASSERT_EQUAL_UINT32(3000, DEATHMATCH_INVULNERABILITY_MS);
    TEST_ASSERT_EQUAL_UINT32(15000, CRATE_RESPAWN_INTERVAL_MS);
    TEST_ASSERT_EQUAL_UINT8(15, CRATE_RESPAWN_THRESHOLD);
    TEST_ASSERT_EQUAL_UINT8(4, CRATE_RESPAWN_COUNT);

    const Upgrades base = deathmatchBaseUpgrades();
    TEST_ASSERT_EQUAL_UINT8(1, base.bombCapacity);
    TEST_ASSERT_EQUAL_UINT8(1, base.blastRange);
    TEST_ASSERT_EQUAL_UINT16(380, base.speedIntervalMs);

    uint16_t kills[PLAYER_COUNT] = {2, 5, 1, 0, 0, 0};
    TEST_ASSERT_EQUAL_INT8(1, highestKillsWinner(kills, 3));
    kills[0] = 5;
    TEST_ASSERT_EQUAL_INT8(-1, highestKillsWinner(kills, 3));
    TEST_ASSERT_EQUAL_INT8(-1, highestKillsWinner(kills, 0));

    uint16_t killerKills = 2;
    uint16_t victimKills = 1;
    uint16_t deaths = 0;
    recordDeathmatchDeath(victimKills, deaths, killerKills, false);
    TEST_ASSERT_EQUAL_UINT16(3, killerKills);
    TEST_ASSERT_EQUAL_UINT16(1, victimKills);
    TEST_ASSERT_EQUAL_UINT16(1, deaths);
    recordDeathmatchDeath(victimKills, deaths, victimKills, true);
    TEST_ASSERT_EQUAL_UINT16(0, victimKills);
    TEST_ASSERT_EQUAL_UINT16(2, deaths);
    recordDeathmatchDeath(victimKills, deaths, victimKills, true);
    TEST_ASSERT_EQUAL_UINT16(0, victimKills);
    TEST_ASSERT_EQUAL_UINT16(3, deaths);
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
    const uint16_t bonusPoints[POWERUP_TYPE_COUNT] = {
        10, 20, 30, 40, 50, 60, 70, 80};
    for (uint8_t bonus = 0; bonus < POWERUP_TYPE_COUNT; ++bonus) {
        TEST_ASSERT_EQUAL_UINT16(
            bonusPoints[bonus], pointsForBonus(static_cast<PowerupType>(bonus)));
    }
    TEST_ASSERT_EQUAL_UINT16(0, pointsForBonus(static_cast<PowerupType>(255)));
    TEST_ASSERT_EQUAL_UINT16(5, pointsForCrateDestroyed());
    TEST_ASSERT_EQUAL_UINT16(500, pointsForRoundWin());
    uint32_t score = 310;
    uint32_t wins = 2;
    awardRoundWin(score, wins);
    TEST_ASSERT_EQUAL_UINT32(810, score);
    TEST_ASSERT_EQUAL_UINT32(3, wins);
}

void setUp() {}
void tearDown() {}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_generated_map_is_deterministic_with_safe_spawn_l_paths);
    RUN_TEST(test_map_has_hard_border_and_even_even_pillars);
    RUN_TEST(test_spawn_selection_wraps_and_avoids_the_other_human);
    RUN_TEST(test_bot_count_stays_within_participant_limits);
    RUN_TEST(test_cpu_cannot_place_bombs_on_even_even_crossings);
    RUN_TEST(test_blast_stops_at_hard_and_soft_tiles);
    RUN_TEST(test_escape_route_must_reach_a_safe_cell_before_fuse);
    RUN_TEST(test_bonus_upgrades_have_caps_and_trail_is_persistent);
    RUN_TEST(test_deathmatch_rules_and_kill_tally);
    RUN_TEST(test_sprite_data_uses_the_compact_4bit_20_by_20_format);
    RUN_TEST(test_scores_and_last_player_result);
    return UNITY_END();
}