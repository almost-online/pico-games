#include <unity.h>

#include "combat_logic.h"

using namespace Combat;

namespace {

GameState game;

void begin(Settings settings = Settings{}, uint32_t now = 1000) {
    beginMatch(game, settings, 0xC0B47u, now);
}

void stopMovement(Input inputs[MAX_PLAYERS]) {
    inputs[0] = Input{};
    inputs[1] = Input{};
}

void setUp() {}
void tearDown() {}

}  // namespace

void test_angle_table_covers_32_evenly_spaced_directions() {
    for (uint8_t angle = 0; angle < 32; ++angle) {
        const int32_t x = Detail::DIRECTIONS[angle][0];
        const int32_t y = Detail::DIRECTIONS[angle][1];
        TEST_ASSERT_EQUAL_UINT8(angle, Detail::vectorAngle(x, y));
    }
    TEST_ASSERT_EQUAL_UINT8(16, Detail::reflectX(0));
    TEST_ASSERT_EQUAL_UINT8(28, Detail::reflectY(4));
}

void test_arena_maps_have_aabb_walls_and_open_player_spawn_lanes() {
    for (uint8_t map = 0; map < 4; ++map) {
        Settings settings;
        settings.arena = static_cast<Arena>(map);
        begin(settings);
        TEST_ASSERT_TRUE(game.wallCount > 0);
        TEST_ASSERT_TRUE(game.wallCount <= MAX_WALLS);
        TEST_ASSERT_FALSE(Detail::wallAt(game, game.players[0].x,
                                         game.players[0].y, TANK_RADIUS));
        TEST_ASSERT_FALSE(Detail::wallAt(game, game.players[1].x,
                                         game.players[1].y, TANK_RADIUS));
        TEST_ASSERT_TRUE(Detail::wallAt(game, 1 * FIXED_ONE,
                                        100 * FIXED_ONE, 0));
    }
    begin();
    TEST_ASSERT_TRUE(Detail::wallAt(game, 150 * FIXED_ONE,
                                    60 * FIXED_ONE, TANK_RADIUS));
}

void test_direct_vector_moves_proportionally_and_steering_rotates_body() {
    begin();
    Input inputs[MAX_PLAYERS] = {};
    inputs[0].stickX = 2048;
    updateGame(game, inputs, 1016);
    const int32_t fullSpeedX = game.players[0].x;
    TEST_ASSERT_TRUE(fullSpeedX > 30 * FIXED_ONE);
    TEST_ASSERT_EQUAL_UINT8(0, game.players[0].angle);

    begin();
    inputs[0].stickX = 900;
    updateGame(game, inputs, 1016);
    const int32_t partialSpeedX = game.players[0].x;
    TEST_ASSERT_TRUE(partialSpeedX > 30 * FIXED_ONE);
    TEST_ASSERT_TRUE(partialSpeedX < fullSpeedX);

    begin();
    inputs[0].stickX = 0;
    inputs[0].stickY = 2048;
    updateGame(game, inputs, 1016);
    TEST_ASSERT_EQUAL_UINT8(8, game.players[0].angle);
    TEST_ASSERT_EQUAL_INT32(30 * FIXED_ONE, game.players[0].x);
    TEST_ASSERT_TRUE(game.players[0].y > 110 * FIXED_ONE);

    begin();
    inputs[0].stickX = 2048;
    inputs[0].stickY = 1000;
    updateGame(game, inputs, 1016);
    TEST_ASSERT_EQUAL_UINT8(0, game.players[0].angle);
    TEST_ASSERT_EQUAL_INT32(110 * FIXED_ONE, game.players[0].y);

    Settings steering;
    steering.control = Control::TankSteering;
    begin(steering);
    stopMovement(inputs);
    inputs[0].stickX = 2048;
    updateGame(game, inputs, 1016);
    TEST_ASSERT_EQUAL_UINT8(1, game.players[0].angle);
    TEST_ASSERT_EQUAL_INT32(30 * FIXED_ONE, game.players[0].x);
}

void test_tank_collision_stops_at_rectangular_obstacle_and_reveals_invisible() {
    Settings settings;
    settings.mode = Mode::InvisibleTanks;
    begin(settings);
    Tank& tank = game.players[0];
    tank.x = 128 * FIXED_ONE;
    tank.y = 68 * FIXED_ONE;
    tank.angle = 0;
    Input inputs[MAX_PLAYERS] = {};
    inputs[0].stickX = 2048;
    updateGame(game, inputs, 1016);
    TEST_ASSERT_EQUAL_INT32(128 * FIXED_ONE, tank.x);
    TEST_ASSERT_TRUE((game.events & EventWall) != 0);
    TEST_ASSERT_TRUE(isVisible(game, 0, 1016));
    TEST_ASSERT_FALSE(isVisible(game, 1, 1500));
}

void test_three_shots_limit_and_reload_after_a_projectile_disappears() {
    Settings settings;
    settings.opponent = Opponent::LocalPlayer;
    settings.mode = Mode::DirectHit;
    begin(settings);
    for (uint8_t shot = 0; shot < 4; ++shot) {
        Input inputs[MAX_PLAYERS] = {};
        inputs[0].firePressed = true;
        updateGame(game, inputs, 1000);
    }
    TEST_ASSERT_EQUAL_UINT8(3, activeBulletCount(game, 0));
    TEST_ASSERT_EQUAL_UINT8(0, availableAmmo(game, 0, 1000));
    Bullet& bullet = game.bullets[0];
    bullet.x = 295 * FIXED_ONE;
    bullet.y = 110 * FIXED_ONE;
    bullet.angle = 0;
    Input inputs[MAX_PLAYERS] = {};
    updateGame(game, inputs, 1016);
    TEST_ASSERT_FALSE(bullet.active);
    TEST_ASSERT_EQUAL_UINT8(0, availableAmmo(game, 0, 1415));
    TEST_ASSERT_EQUAL_UINT8(1, availableAmmo(game, 0, 1416));
}

void test_tank_pong_bounces_four_times_then_removes_bullet() {
    begin();
    Bullet& bullet = game.bullets[0];
    bullet.active = true;
    bullet.owner = 0;
    bullet.slot = 0;
    bullet.x = 293 * FIXED_ONE;
    bullet.y = 110 * FIXED_ONE;
    bullet.speed = 4 * FIXED_ONE;
    bullet.angle = 0;
    Input inputs[MAX_PLAYERS] = {};
    for (uint8_t bounce = 1; bounce <= 4; ++bounce) {
        updateGame(game, inputs, 1000 + bounce * 16);
        TEST_ASSERT_TRUE(bullet.active);
        TEST_ASSERT_EQUAL_UINT8(bounce, bullet.bounces);
        TEST_ASSERT_EQUAL_UINT8(16, bullet.angle);
        bullet.x = 293 * FIXED_ONE;
        bullet.angle = 0;
    }
    updateGame(game, inputs, 1080);
    TEST_ASSERT_FALSE(bullet.active);
}

void test_direct_hit_scores_one_and_ricochet_hit_scores_two() {
    Settings settings;
    settings.opponent = Opponent::LocalPlayer;
    settings.mode = Mode::DirectHit;
    begin(settings);
    game.players[0].x = 40 * FIXED_ONE;
    game.players[0].y = 110 * FIXED_ONE;
    game.players[1].x = 80 * FIXED_ONE;
    game.players[1].y = 110 * FIXED_ONE;
    game.players[0].angle = 0;
    Input inputs[MAX_PLAYERS] = {};
    inputs[0].firePressed = true;
    updateGame(game, inputs, 1000);
    for (uint32_t now = 1016; now <= 1100 && game.players[1].alive; now += 16) {
        stopMovement(inputs);
        updateGame(game, inputs, now);
    }
    TEST_ASSERT_FALSE(game.players[1].alive);
    TEST_ASSERT_EQUAL_UINT16(1, game.players[0].score);
    TEST_ASSERT_EQUAL_UINT16(1, game.players[0].kills);
    TEST_ASSERT_EQUAL_UINT16(1, game.players[1].deaths);

    begin(settings);
    game.players[0].score = 0;
    Bullet& ricochet = game.bullets[0];
    ricochet.active = true;
    ricochet.owner = 0;
    ricochet.bounces = 1;
    Detail::destroyTank(game, 1, 0, ricochet.bounces, 1100);
    TEST_ASSERT_EQUAL_UINT16(2, game.players[0].score);
}

void test_respawn_waits_one_second_and_grants_timed_invulnerability() {
    begin();
    game.players[0].alive = false;
    game.players[0].respawnAt = 2000;
    Input inputs[MAX_PLAYERS] = {};
    updateGame(game, inputs, 1999);
    TEST_ASSERT_FALSE(game.players[0].alive);
    updateGame(game, inputs, 2000);
    TEST_ASSERT_TRUE(game.players[0].alive);
    TEST_ASSERT_TRUE(game.players[0].invulnerableUntil >= 3500);
    TEST_ASSERT_TRUE(Detail::spawnIsSafe(game, 0, game.players[0].x,
                                        game.players[0].y));
}

void test_guided_shot_turns_only_after_hold_threshold() {
    Settings settings;
    settings.opponent = Opponent::LocalPlayer;
    begin(settings);
    Input inputs[MAX_PLAYERS] = {};
    inputs[0].firePressed = true;
    inputs[0].fireDown = true;
    updateGame(game, inputs, 1016);
    const uint8_t originalAngle = game.bullets[0].angle;
    inputs[0].firePressed = false;
    inputs[0].stickY = 2048;
    updateGame(game, inputs, 1100);
    TEST_ASSERT_EQUAL_UINT8(originalAngle, game.bullets[0].angle);
    updateGame(game, inputs, 1400);
    TEST_ASSERT_TRUE(game.bullets[0].angle != originalAngle);
}

void test_biplanes_move_continuously_and_fire_a_three_shot_burst() {
    Settings settings;
    settings.mode = Mode::Biplanes;
    settings.opponent = Opponent::LocalPlayer;
    begin(settings);
    Input inputs[MAX_PLAYERS] = {};
    inputs[0].firePressed = true;
    inputs[0].fireDown = true;
    const int32_t startingX = game.players[0].x;
    updateGame(game, inputs, 1016);
    TEST_ASSERT_TRUE(game.players[0].x > startingX);
    inputs[0].firePressed = false;
    for (uint32_t now = 1032; now <= 1210; now += 16) {
        updateGame(game, inputs, now);
    }
    TEST_ASSERT_EQUAL_UINT8(3, activeBulletCount(game, 0));
}

void test_cpu_uses_obstacle_and_projectile_rays_and_timer_ties_draw() {
    begin();
    const Input cpu = Detail::cpuInput(game, 1000);
    TEST_ASSERT_TRUE(Detail::rayClearance(game, game.players[1].x,
                                          game.players[1].y, cpu.stickX == 0 ? 16 : 0) >= 0);
    game.players[0].score = 2;
    game.players[1].score = 2;
    Input inputs[MAX_PLAYERS] = {};
    updateGame(game, inputs, 121000);
    TEST_ASSERT_TRUE(game.matchEnded);
    TEST_ASSERT_EQUAL_INT8(-1, game.roundWinner);
    TEST_ASSERT_EQUAL_UINT16(0, remainingSeconds(game, 121000));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_angle_table_covers_32_evenly_spaced_directions);
    RUN_TEST(test_arena_maps_have_aabb_walls_and_open_player_spawn_lanes);
    RUN_TEST(test_direct_vector_moves_proportionally_and_steering_rotates_body);
    RUN_TEST(test_tank_collision_stops_at_rectangular_obstacle_and_reveals_invisible);
    RUN_TEST(test_three_shots_limit_and_reload_after_a_projectile_disappears);
    RUN_TEST(test_tank_pong_bounces_four_times_then_removes_bullet);
    RUN_TEST(test_direct_hit_scores_one_and_ricochet_hit_scores_two);
    RUN_TEST(test_respawn_waits_one_second_and_grants_timed_invulnerability);
    RUN_TEST(test_guided_shot_turns_only_after_hold_threshold);
    RUN_TEST(test_biplanes_move_continuously_and_fire_a_three_shot_burst);
    RUN_TEST(test_cpu_uses_obstacle_and_projectile_rays_and_timer_ties_draw);
    return UNITY_END();
}