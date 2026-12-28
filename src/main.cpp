#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <SPI.h>

#include "game_logic.h"

namespace {

// Pico 2 wiring is documented in README.md; ESP32-S3 remains an optional target.
#ifdef BATTLECITY_PICO2
constexpr int PIN_TFT_SCLK = 18;
constexpr int PIN_TFT_MOSI = 19;
constexpr int PIN_TFT_CS = 17;
constexpr int PIN_TFT_DC = 20;
constexpr int PIN_TFT_RESET = 21;
constexpr int PIN_JOY1_X = 0;
constexpr int PIN_JOY1_Y = 1;
constexpr int PIN_JOY2_X = 2;
constexpr int PIN_JOY2_Y = 3;
constexpr int PIN_JOYSTICK_MUX_ADC = 28;
constexpr int PIN_JOYSTICK_MUX_S0 = 2;
constexpr int PIN_JOYSTICK_MUX_S1 = 3;
constexpr int PIN_FIRE1 = 14;
constexpr int PIN_FIRE2 = 15;
constexpr int PIN_START = 16;
constexpr int PIN_BUZZER = 22;
#else
constexpr int PIN_TFT_SCLK = 12;
constexpr int PIN_TFT_MOSI = 11;
constexpr int PIN_TFT_CS = 10;
constexpr int PIN_TFT_DC = 9;
constexpr int PIN_TFT_RESET = 14;
constexpr int PIN_JOY1_X = 4;
constexpr int PIN_JOY1_Y = 5;
constexpr int PIN_JOY2_X = 6;
constexpr int PIN_JOY2_Y = 7;
constexpr int PIN_FIRE1 = 15;
constexpr int PIN_FIRE2 = 16;
constexpr int PIN_START = 17;
constexpr int PIN_BUZZER = 18;
#endif

constexpr int MAP_COLUMNS = STAGE_MAP_COLUMNS;
constexpr int MAP_ROWS = STAGE_MAP_ROWS;
#ifdef BATTLECITY_PICO2
constexpr int SCREEN_WIDTH = 320;
constexpr int SCREEN_HEIGHT = 240;
constexpr int PLAYFIELD_SIZE = 240;
constexpr int TILE_SIZE = 13;
constexpr int PLAYFIELD_X = (SCREEN_WIDTH - PLAYFIELD_SIZE) / 2;
constexpr int MAP_X = PLAYFIELD_X + (PLAYFIELD_SIZE - MAP_COLUMNS * TILE_SIZE) / 2;
constexpr int MAP_Y = (SCREEN_HEIGHT - MAP_ROWS * TILE_SIZE) / 2;
constexpr int TANK_SIZE = 10;
#else
constexpr int SCREEN_WIDTH = 240;
constexpr int SCREEN_HEIGHT = 320;
constexpr int TILE_SIZE = 12;
constexpr int MAP_X = (SCREEN_WIDTH - MAP_COLUMNS * TILE_SIZE) / 2;
constexpr int MAP_Y = (SCREEN_HEIGHT - MAP_ROWS * TILE_SIZE) / 2;
constexpr int TANK_SIZE = 12;
#endif
constexpr int TANK_OFFSET = (TILE_SIZE - TANK_SIZE) / 2;
constexpr int JOYSTICK_THRESHOLD = 520;
constexpr uint32_t GAME_TICK_MS = 35;
constexpr uint32_t RENDER_INTERVAL_MS = 90;
constexpr uint8_t MAX_BULLETS = 10;
constexpr uint8_t MAX_ENEMIES = 4;
constexpr uint32_t BASE_ARMOR_DURATION_MS = 60000;

#ifdef BATTLECITY_PICO2
Adafruit_ST7789 display(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RESET);
GFXcanvas16 canvas(SCREEN_WIDTH, SCREEN_HEIGHT);
Adafruit_GFX& tft = canvas;
#else
SPIClass displaySpi(FSPI);
Adafruit_ILI9341 display(&displaySpi, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RESET);
Adafruit_GFX& tft = display;
#endif

enum class Screen : uint8_t {
    Title,
    Playing,
    Result,
    Stats
};

enum class GameOverChoice : uint8_t {
    ReturnToTitle,
    RetryStage,
    SelectStage
};

struct Tank {
    float x = 0;
    float y = 0;
    TankDirection direction = TankDirection::Up;
    EnemyType type = EnemyType::Standard;
    uint16_t color = ILI9341_YELLOW;
    float moveSpeed = 2.0f;
    float bulletSpeed = 4.0f;
    uint16_t fireInterval = 300;
    uint8_t hitPoints = 1;
    bool alive = false;
    bool enemy = false;
    bool miniBoss = false;
    uint32_t spawnInvulnerableUntil = 0;
    uint32_t bonusInvulnerableUntil = 0;
    uint32_t lastShot = 0;
    uint32_t nextTurn = 0;
};

struct Bullet {
    float x = 0;
    float y = 0;
    float previousX = 0;
    float previousY = 0;
    float dx = 0;
    float dy = 0;
    uint8_t owner = 0;
    bool active = false;
};

struct PowerUp {
    float x = 0;
    float y = 0;
    PowerUpType type = PowerUpType::Heart;
    bool active = false;
};

PackedStageMap field;
Tank players[2];
Tank enemies[MAX_ENEMIES];
Bullet bullets[MAX_BULLETS];
PowerUp powerUp;
int playerLives[2] = {3, 3};
uint16_t playerKills[2] = {0, 0};
uint16_t playerTankKills[2][REGULAR_ENEMY_TYPE_COUNT] = {};
uint16_t playerBossHits[2] = {0, 0};
uint32_t playerScores[2] = {0, 0};
StatsScoreTicker statsScoreTicker;
StatsCounterTicker statsCounterTicker;
uint32_t playerRespawnAt[2] = {0, 0};
int centerX[2] = {2048, 2048};
int centerY[2] = {2048, 2048};
uint32_t lastEnemySpawn = 0;
uint32_t lastGameTick = 0;
uint32_t lastRender = 0;
uint32_t lastMenuMove = 0;
uint8_t selectedPlayers = 1;
uint8_t enemiesDefeated = 0;
uint8_t enemiesSpawned = 0;
uint8_t currentStage = 1;
uint8_t selectedGameOverStage = 1;
GameOverChoice gameOverChoice = GameOverChoice::RetryStage;
bool baseDestroyed = false;
bool baseArmorActive = false;
uint32_t baseArmorExpiresAt = 0;
bool victory = false;
bool previousFire1 = false;
bool previousFire2 = false;
bool previousStart = false;
bool soundEnabled = true;
bool soundToggleReady = true;
bool renderNeeded = true;
bool statsPauseComplete = false;
uint32_t statsStartedAt = 0;
Screen screen = Screen::Title;

int readJoystickAxis(int pinOrChannel, uint8_t player) {
#ifdef BATTLECITY_PICO2
    (void)player;
    digitalWrite(PIN_JOYSTICK_MUX_S0, (pinOrChannel & 0x01) ? HIGH : LOW);
    digitalWrite(PIN_JOYSTICK_MUX_S1, (pinOrChannel & 0x02) ? HIGH : LOW);
    delayMicroseconds(5);
    return analogRead(PIN_JOYSTICK_MUX_ADC);
#else
    (void)player;
    return analogRead(pinOrChannel);
#endif
}

TankDirection readDirection(int xPin, int yPin, uint8_t player) {
    return oppositeDirection(directionFromAnalog(readJoystickAxis(xPin, player),
                                                 readJoystickAxis(yPin, player),
                                                 centerX[player], centerY[player],
                                                 JOYSTICK_THRESHOLD));
}

bool pressedEdge(int pin, bool& previousState) {
    const bool down = digitalRead(pin) == LOW;
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

void buildMap() {
    generatePackedStageMap(currentStage, field);
}

MapTile tileAtPixel(float x, float y) {
    const int column = static_cast<int>((x - MAP_X) / TILE_SIZE);
    const int row = static_cast<int>((y - MAP_Y) / TILE_SIZE);
    if (column < 0 || column >= MAP_COLUMNS || row < 0 || row >= MAP_ROWS) {
        return MapTile::Boundary;
    }
    return field.get(row, column);
}

void spawnPowerUpOnKill() {
    if (powerUp.active || !powerUpDropsOnRoll(static_cast<uint8_t>(random(0, 4)))) {
        return;
    }

    int candidateCount = 0;
    int selectedRow = -1;
    int selectedColumn = -1;
    for (int row = 1; row < MAP_ROWS - 1; ++row) {
        for (int column = 1; column < MAP_COLUMNS - 1; ++column) {
            if (!isPowerUpTile(field.get(row, column))) {
                continue;
            }
            const float x = MAP_X + column * TILE_SIZE + (TILE_SIZE - 8) / 2.0f;
            const float y = MAP_Y + row * TILE_SIZE + (TILE_SIZE - 8) / 2.0f;
            bool occupied = false;
            for (const Tank& player : players) {
                occupied = occupied || (player.alive && rectanglesOverlap(
                    x, y, 8, 8, player.x, player.y, TANK_SIZE, TANK_SIZE));
            }
            for (const Tank& enemy : enemies) {
                occupied = occupied || (enemy.alive && rectanglesOverlap(
                    x, y, 8, 8, enemy.x, enemy.y, TANK_SIZE, TANK_SIZE));
            }
            if (occupied) {
                continue;
            }

            ++candidateCount;
            if (random(0, candidateCount) == 0) {
                selectedRow = row;
                selectedColumn = column;
            }
        }
    }
    if (selectedRow < 0) {
        return;
    }

    powerUp.x = MAP_X + selectedColumn * TILE_SIZE + (TILE_SIZE - 8) / 2.0f;
    powerUp.y = MAP_Y + selectedRow * TILE_SIZE + (TILE_SIZE - 8) / 2.0f;
    powerUp.type = powerUpFromChoice(static_cast<uint8_t>(random(0, 4)));
    powerUp.active = true;
}

void updateBaseArmor(uint32_t now) {
    if (baseArmorActive && deadlineReached(now, baseArmorExpiresAt)) {
        setHeadquartersArmor(field, false);
        baseArmorActive = false;
    }
}

bool tankHitsMap(float x, float y) {
    const float inset = 1.0f;
    return isSolidTile(tileAtPixel(x + inset, y + inset)) ||
           isSolidTile(tileAtPixel(x + TANK_SIZE - inset, y + inset)) ||
           isSolidTile(tileAtPixel(x + inset, y + TANK_SIZE - inset)) ||
           isSolidTile(tileAtPixel(x + TANK_SIZE - inset, y + TANK_SIZE - inset));
}

bool canMoveTank(const Tank& tank, float x, float y) {
    if (tankHitsMap(x, y)) {
        return false;
    }

    for (const Tank& other : players) {
        if (&other != &tank && other.alive &&
            rectanglesOverlap(x, y, TANK_SIZE, TANK_SIZE,
                              other.x, other.y, TANK_SIZE, TANK_SIZE)) {
            return false;
        }
    }
    for (const Tank& other : enemies) {
        if (&other != &tank && other.alive &&
            rectanglesOverlap(x, y, TANK_SIZE, TANK_SIZE,
                              other.x, other.y, TANK_SIZE, TANK_SIZE)) {
            return false;
        }
    }
    return true;
}

void moveTank(Tank& tank, TankDirection direction, float distance) {
    if (!tank.alive || direction == TankDirection::None) {
        return;
    }
    tank.direction = direction;
    distance = movementSpeedForTile(
        distance, tileAtPixel(tank.x + TANK_SIZE / 2.0f, tank.y + TANK_SIZE / 2.0f));
    float nextX = tank.x;
    float nextY = tank.y;
    switch (direction) {
        case TankDirection::Up: nextY -= distance; break;
        case TankDirection::Right: nextX += distance; break;
        case TankDirection::Down: nextY += distance; break;
        case TankDirection::Left: nextX -= distance; break;
        case TankDirection::None: return;
    }
    if (canMoveTank(tank, nextX, nextY)) {
        tank.x = nextX;
        tank.y = nextY;
    }
}

void playTone(unsigned int frequency, unsigned long duration) {
    if (soundEnabled) {
        tone(PIN_BUZZER, frequency, duration);
    }
}

void fire(Tank& tank, uint8_t owner, uint32_t now) {
    if (!tank.alive || now - tank.lastShot < tank.fireInterval) {
        return;
    }
    for (Bullet& bullet : bullets) {
        if (bullet.active) {
            continue;
        }

        float velocityX = 0;
        float velocityY = 0;
        switch (tank.direction) {
            case TankDirection::Up: velocityY = -tank.bulletSpeed; break;
            case TankDirection::Right: velocityX = tank.bulletSpeed; break;
            case TankDirection::Down: velocityY = tank.bulletSpeed; break;
            case TankDirection::Left: velocityX = -tank.bulletSpeed; break;
            case TankDirection::None: return;
        }
        bullet.x = tank.x + TANK_SIZE / 2.0f - 2.0f + velocityX;
        bullet.y = tank.y + TANK_SIZE / 2.0f - 2.0f + velocityY;
        bullet.dx = velocityX;
        bullet.dy = velocityY;
        bullet.owner = owner;
        bullet.active = true;
        tank.lastShot = now;
        playTone(owner < 2 ? 880 : 420, 35);
        return;
    }
}

void resetGame() {
    const uint32_t now = millis();
    buildMap();
    powerUp = PowerUp{};
    baseArmorActive = false;
    baseArmorExpiresAt = 0;
    for (Tank& tank : players) {
        tank = Tank{};
    }
    for (Tank& tank : enemies) {
        tank = Tank{};
    }
    for (Bullet& bullet : bullets) {
        bullet = Bullet{};
    }

    players[0].x = MAP_X + TILE_SIZE * PLAYER_SPAWN_LEFT_COLUMN + TANK_OFFSET;
    players[0].y = MAP_Y + TILE_SIZE * PLAYER_SPAWN_ROW + TANK_OFFSET;
    players[0].direction = TankDirection::Up;
    players[0].color = ILI9341_YELLOW;
    players[0].alive = true;
    players[0].spawnInvulnerableUntil = now + PLAYER_SPAWN_INVULNERABILITY_MS;
    if (selectedPlayers == 2) {
        players[1].x = MAP_X + TILE_SIZE * PLAYER_SPAWN_RIGHT_COLUMN + TANK_OFFSET;
        players[1].y = MAP_Y + TILE_SIZE * PLAYER_SPAWN_ROW + TANK_OFFSET;
        players[1].direction = TankDirection::Up;
        players[1].color = ILI9341_CYAN;
        players[1].alive = true;
        players[1].spawnInvulnerableUntil = now + PLAYER_SPAWN_INVULNERABILITY_MS;
    }

    playerKills[0] = 0;
    playerKills[1] = 0;
    for (uint8_t player = 0; player < 2; ++player) {
        playerBossHits[player] = 0;
        for (uint8_t type = 0; type < REGULAR_ENEMY_TYPE_COUNT; ++type) {
            playerTankKills[player][type] = 0;
        }
    }
    resetPlayerScores(playerScores);
    playerRespawnAt[0] = 0;
    playerRespawnAt[1] = 0;
    statsPauseComplete = false;
    statsStartedAt = 0;
    enemiesDefeated = 0;
    enemiesSpawned = 0;
    baseDestroyed = false;
    victory = false;
    lastEnemySpawn = millis();
    lastGameTick = millis();
    screen = Screen::Playing;
    renderNeeded = true;
    playTone(1040, 100);
}

void setEnemyType(Tank& enemy, EnemyType type) {
    enemy.type = type;
    const EnemyStats stats = enemyStats(type);
    enemy.moveSpeed = stats.moveSpeed;
    enemy.bulletSpeed = stats.bulletSpeed;
    enemy.fireInterval = stats.fireInterval;
    enemy.hitPoints = stats.hitPoints;
    switch (type) {
        case EnemyType::Standard: enemy.color = ILI9341_RED; break;
        case EnemyType::Scout: enemy.color = ILI9341_ORANGE; break;
        case EnemyType::Heavy: enemy.color = ILI9341_LIGHTGREY; break;
        case EnemyType::Sniper: enemy.color = ILI9341_MAGENTA; break;
        case EnemyType::SuperBoss: enemy.color = ILI9341_GREEN; break;
    }
}

void spawnEnemy(uint32_t now) {
    uint8_t activeCount = 0;
    for (const Tank& enemy : enemies) {
        activeCount += enemy.alive ? 1 : 0;
    }
    if (activeCount >= MAX_ENEMIES ||
        !canSpawnStageEnemy(currentStage, enemiesSpawned) ||
        enemiesDefeated >= enemiesToDefeatForStage(currentStage) ||
        now - lastEnemySpawn < 1500) {
        return;
    }

    for (Tank& enemy : enemies) {
        if (enemy.alive) {
            continue;
        }
        constexpr int spawnColumns[] = {
            ENEMY_SPAWN_LEFT_COLUMN, HEADQUARTERS_COLUMN, ENEMY_SPAWN_RIGHT_COLUMN};
        const int column = spawnColumns[random(0, 3)];
        enemy.x = MAP_X + column * TILE_SIZE + TANK_OFFSET;
        enemy.y = MAP_Y + TILE_SIZE + TANK_OFFSET;
        enemy.direction = TankDirection::Down;
        enemy.miniBoss = isMiniBossSpawn(currentStage, enemiesSpawned);
        const EnemyType type = enemy.miniBoss ? EnemyType::Sniper :
                               enemyTypeForStage(currentStage, random(0, 100));
        setEnemyType(enemy, type);
        enemy.alive = true;
        enemy.enemy = true;
        ++enemiesSpawned;
        enemy.lastShot = now;
        enemy.nextTurn = now + random(500, 1400);
        lastEnemySpawn = now;
        return;
    }
}

void damagePlayer(uint8_t player, uint32_t now) {
    if (!players[player].alive ||
        isPlayerProtected(now, players[player].spawnInvulnerableUntil,
                          players[player].bonusInvulnerableUntil)) {
        return;
    }
    players[player].alive = false;
    if (playerLives[player] > 0) {
        --playerLives[player];
    }
    playerRespawnAt[player] = now + 900;
    playTone(180, 220);
}

TankDirection directionTowardClosestTarget(const Tank& enemy) {
    const float headquartersX = MAP_X + HEADQUARTERS_COLUMN * TILE_SIZE + TANK_OFFSET;
    const float headquartersY = MAP_Y + HEADQUARTERS_ROW * TILE_SIZE + TANK_OFFSET;
    const EnemyAimTarget target = closestEnemyAimTarget(
        enemy.x, enemy.y, players[0].x, players[0].y, players[0].alive,
        players[1].x, players[1].y, players[1].alive,
        headquartersX, headquartersY, baseArmorActive);
    float targetX = headquartersX;
    float targetY = headquartersY;
    if (target == EnemyAimTarget::Player0) {
        targetX = players[0].x;
        targetY = players[0].y;
    } else if (target == EnemyAimTarget::Player1) {
        targetX = players[1].x;
        targetY = players[1].y;
    } else if (target == EnemyAimTarget::None) {
        return TankDirection::Down;
    }
    const float deltaX = targetX - enemy.x;
    const float deltaY = targetY - enemy.y;
    if (abs(static_cast<int>(deltaX)) > abs(static_cast<int>(deltaY))) {
        return deltaX > 0 ? TankDirection::Right : TankDirection::Left;
    }
    return deltaY > 0 ? TankDirection::Down : TankDirection::Up;
}

void updateEnemies(uint32_t now) {
    for (Tank& enemy : enemies) {
        if (!enemy.alive) {
            continue;
        }
        const bool aimsAtClosestTarget = enemy.type == EnemyType::Sniper ||
                                         enemy.type == EnemyType::SuperBoss;
        if (now >= enemy.nextTurn) {
            if (aimsAtClosestTarget) {
                enemy.direction = directionTowardClosestTarget(enemy);
            } else {
                enemy.direction = static_cast<TankDirection>(random(0, 4));
            }
            const uint32_t turnDelay = enemy.type == EnemyType::SuperBoss ? random(500, 800) :
                                       enemy.type == EnemyType::Heavy ? random(1500, 2800) :
                                       enemy.type == EnemyType::Scout ? random(350, 850) :
                                       random(700, 1600);
            enemy.nextTurn = now + turnDelay;
        }
        const float oldX = enemy.x;
        const float oldY = enemy.y;
        moveTank(enemy, enemy.direction, enemy.moveSpeed);
        if (oldX == enemy.x && oldY == enemy.y) {
            enemy.direction = aimsAtClosestTarget ?
                              directionTowardClosestTarget(enemy) :
                              static_cast<TankDirection>(random(0, 4));
            enemy.nextTurn = now + random(400, 900);
        }
        if (now - enemy.lastShot > enemy.fireInterval) {
            fire(enemy, 2, now);
        }
    }
}

void updateBullets(uint32_t now) {
    for (Bullet& bullet : bullets) {
        if (!bullet.active) {
            continue;
        }
        bullet.previousX = bullet.x;
        bullet.previousY = bullet.y;
        bullet.x += bullet.dx;
        bullet.y += bullet.dy;
    }

    for (uint8_t first = 0; first < MAX_BULLETS; ++first) {
        if (!bullets[first].active) {
            continue;
        }
        for (uint8_t second = first + 1; second < MAX_BULLETS; ++second) {
            if (!bullets[second].active ||
                !opposingBulletOwners(bullets[first].owner, bullets[second].owner)) {
                continue;
            }
            if (movingRectanglesOverlap(bullets[first].previousX, bullets[first].previousY,
                                        bullets[first].x, bullets[first].y, 4, 4,
                                        bullets[second].previousX, bullets[second].previousY,
                                        bullets[second].x, bullets[second].y, 4, 4)) {
                bullets[first].active = false;
                bullets[second].active = false;
                playTone(680, 35);
                break;
            }
        }
    }

    for (Bullet& bullet : bullets) {
        if (!bullet.active) {
            continue;
        }

        const int column = static_cast<int>((bullet.x + 2 - MAP_X) / TILE_SIZE);
        const int row = static_cast<int>((bullet.y + 2 - MAP_Y) / TILE_SIZE);
        if (column < 0 || column >= MAP_COLUMNS || row < 0 || row >= MAP_ROWS) {
            bullet.active = false;
            continue;
        }
        MapTile tile = field.get(row, column);
        if (isBulletBlockingTile(tile)) {
            if (tile == MapTile::Brick) {
                field.set(row, column, MapTile::Empty);
                playTone(280, 25);
            } else if (tile == MapTile::Base) {
                baseDestroyed = true;
            }
            bullet.active = false;
            continue;
        }

        if (bullet.owner < 2) {
            for (Tank& enemy : enemies) {
                if (enemy.alive && rectanglesOverlap(bullet.x, bullet.y, 4, 4,
                                                     enemy.x, enemy.y, TANK_SIZE, TANK_SIZE)) {
                    bullet.active = false;
                    if (enemy.miniBoss || enemy.type == EnemyType::SuperBoss) {
                        recordBossHit(playerBossHits, playerScores, bullet.owner);
                    }
                    bool defeated = false;
                    if (enemy.miniBoss) {
                        const MiniBossHitResult result =
                            applyMiniBossHit(enemy.type, enemy.hitPoints);
                        defeated = result == MiniBossHitResult::Defeated;
                        if (result == MiniBossHitResult::Damaged) {
                            playTone(620, 55);
                        } else if (result == MiniBossHitResult::PhaseChanged) {
                            setEnemyType(enemy, enemy.type);
                            enemy.lastShot = now;
                            enemy.nextTurn = now;
                            playTone(520, 100);
                        }
                    } else if (enemy.hitPoints > 1) {
                        --enemy.hitPoints;
                        playTone(620, 55);
                    } else {
                        defeated = true;
                    }
                    if (defeated) {
                        enemy.alive = false;
                        ++enemiesDefeated;
                        if (enemy.miniBoss || enemy.type == EnemyType::SuperBoss) {
                            recordPlayerKill(playerKills, bullet.owner);
                        } else {
                            recordRegularEnemyKill(playerKills, playerTankKills, playerScores,
                                                   bullet.owner, enemy.type);
                        }
                        spawnPowerUpOnKill();
                        playTone(1320, 90);
                    }
                    break;
                }
            }
        } else {
            for (uint8_t player = 0; player < selectedPlayers; ++player) {
                if (players[player].alive &&
                    rectanglesOverlap(bullet.x, bullet.y, 4, 4,
                                      players[player].x, players[player].y,
                                      TANK_SIZE, TANK_SIZE)) {
                    damagePlayer(player, now);
                    bullet.active = false;
                    break;
                }
            }
        }
    }
}

bool updatePlayers(uint32_t now, bool fire1, bool fire2) {
    const TankDirection direction1 = readDirection(PIN_JOY1_X, PIN_JOY1_Y, 0);
    moveTank(players[0], direction1, players[0].moveSpeed);
    if (fire1) {
        fire(players[0], 0, now);
    }

    if (selectedPlayers == 2) {
        const TankDirection direction2 = readDirection(PIN_JOY2_X, PIN_JOY2_Y, 1);
        moveTank(players[1], direction2, players[1].moveSpeed);
        if (fire2) {
            fire(players[1], 1, now);
        }
    }

    for (uint8_t player = 0; player < selectedPlayers; ++player) {
        if (playerLives[player] > 0 && !players[player].alive &&
            now >= playerRespawnAt[player]) {
            players[player].alive = true;
            players[player].x = MAP_X + TILE_SIZE *
                (player == 0 ? PLAYER_SPAWN_LEFT_COLUMN : PLAYER_SPAWN_RIGHT_COLUMN) +
                TANK_OFFSET;
            players[player].y = MAP_Y + TILE_SIZE * PLAYER_SPAWN_ROW + TANK_OFFSET;
            players[player].direction = TankDirection::Up;
            players[player].spawnInvulnerableUntil = now + PLAYER_SPAWN_INVULNERABILITY_MS;
        }
    }

    bool grenadeUsed = false;
    if (powerUp.active) {
        for (uint8_t player = 0; player < selectedPlayers; ++player) {
            if (!players[player].alive || !rectanglesOverlap(
                    players[player].x, players[player].y, TANK_SIZE, TANK_SIZE,
                    powerUp.x, powerUp.y, 8, 8)) {
                continue;
            }

            switch (powerUp.type) {
                case PowerUpType::Heart:
                    grantHeartLife(playerLives, player, selectedPlayers);
                    playTone(1040, 120);
                    break;
                case PowerUpType::Armor:
                    setHeadquartersArmor(field, true);
                    baseArmorActive = true;
                    baseArmorExpiresAt = now + BASE_ARMOR_DURATION_MS;
                    playTone(740, 180);
                    break;
                case PowerUpType::Grenade:
                    for (Tank& enemy : enemies) {
                        if (enemy.alive && grenadeAffectsEnemy(enemy.type, enemy.miniBoss)) {
                            enemy.alive = false;
                            ++enemiesDefeated;
                            recordRegularEnemyKill(playerKills, playerTankKills, playerScores,
                                                   player, enemy.type);
                        }
                    }
                    grenadeUsed = true;
                    playTone(180, 260);
                    break;
                case PowerUpType::Invulnerability:
                    grantInvulnerability(now, INVULNERABILITY_POWER_UP_MS,
                                         players[player].bonusInvulnerableUntil);
                    playTone(1040, 220);
                    break;
            }
            powerUp.active = false;
            break;
        }
    }
    return grenadeUsed;
}

void drawTile(int column, int row) {
    const int x = MAP_X + column * TILE_SIZE;
    const int y = MAP_Y + row * TILE_SIZE;
    const MapTile tile = field.get(row, column);
    switch (tile) {
        case MapTile::Empty:
            break;
        case MapTile::Brick:
            tft.fillRect(x, y, TILE_SIZE, TILE_SIZE, ILI9341_BLACK);
#ifdef BATTLECITY_PICO2
            tft.fillRect(x + 1, y + 1, 4, 4, ILI9341_ORANGE);
            tft.fillRect(x + 7, y + 1, 4, 4, ILI9341_ORANGE);
            tft.fillRect(x + 1, y + 7, 4, 4, ILI9341_ORANGE);
            tft.fillRect(x + 7, y + 7, 4, 4, ILI9341_ORANGE);
#else
            tft.fillRect(x + 1, y + 1, 6, 6, ILI9341_ORANGE);
            tft.fillRect(x + 9, y + 1, 6, 6, ILI9341_ORANGE);
            tft.fillRect(x + 1, y + 9, 6, 6, ILI9341_ORANGE);
            tft.fillRect(x + 9, y + 9, 6, 6, ILI9341_ORANGE);
#endif
            break;
        case MapTile::Steel:
        case MapTile::Boundary:
            tft.fillRect(x, y, TILE_SIZE, TILE_SIZE, ILI9341_LIGHTGREY);
#ifdef BATTLECITY_PICO2
            tft.drawRect(x + 1, y + 1, TILE_SIZE - 2, TILE_SIZE - 2, ILI9341_WHITE);
            tft.drawLine(x + 2, y + 6, x + 9, y + 6, ILI9341_DARKGREY);
#else
            tft.drawRect(x + 2, y + 2, TILE_SIZE - 4, TILE_SIZE - 4, ILI9341_WHITE);
            tft.drawLine(x + 2, y + 8, x + 13, y + 8, ILI9341_DARKGREY);
#endif
            break;
        case MapTile::Sand:
            tft.fillRect(x, y, TILE_SIZE, TILE_SIZE, ILI9341_ORANGE);
#ifdef BATTLECITY_PICO2
            tft.drawFastHLine(x + 1, y + 4, 10, ILI9341_YELLOW);
            tft.drawFastHLine(x + 2, y + 8, 8, ILI9341_YELLOW);
#else
            tft.drawFastHLine(x + 2, y + 5, 12, ILI9341_YELLOW);
            tft.drawFastHLine(x + 3, y + 11, 10, ILI9341_YELLOW);
#endif
            break;
        case MapTile::Water:
            tft.fillRect(x, y, TILE_SIZE, TILE_SIZE, ILI9341_BLUE);
#ifdef BATTLECITY_PICO2
            tft.drawFastHLine(x + 2, y + 4, 7, ILI9341_CYAN);
            tft.drawFastHLine(x + 4, y + 8, 6, ILI9341_CYAN);
#else
            tft.drawFastHLine(x + 2, y + 5, 9, ILI9341_CYAN);
            tft.drawFastHLine(x + 6, y + 11, 8, ILI9341_CYAN);
#endif
            break;
        case MapTile::Bush:
            tft.fillRect(x, y, TILE_SIZE, TILE_SIZE, ILI9341_BLACK);
#ifdef BATTLECITY_PICO2
            tft.fillCircle(x + 4, y + 5, 3, ILI9341_GREEN);
            tft.fillCircle(x + 8, y + 5, 3, ILI9341_GREEN);
            tft.fillCircle(x + 6, y + 9, 3, ILI9341_GREEN);
#else
            tft.fillCircle(x + 5, y + 7, 4, ILI9341_GREEN);
            tft.fillCircle(x + 11, y + 6, 4, ILI9341_GREEN);
            tft.fillCircle(x + 8, y + 12, 4, ILI9341_GREEN);
#endif
            break;
        case MapTile::Base:
            tft.fillRect(x, y, TILE_SIZE, TILE_SIZE, ILI9341_BLACK);
#ifdef BATTLECITY_PICO2
            tft.fillTriangle(x + 1, y + 10, x + 6, y + 1, x + 10, y + 10, ILI9341_YELLOW);
            tft.fillRect(x + 4, y + 6, 4, 4, ILI9341_RED);
#else
            tft.fillTriangle(x + 2, y + 13, x + 8, y + 2, x + 14, y + 13, ILI9341_YELLOW);
            tft.fillRect(x + 6, y + 8, 4, 5, ILI9341_RED);
#endif
            break;
    }
}

void drawPowerUp() {
    if (!powerUp.active) {
        return;
    }
    const int x = static_cast<int>(powerUp.x);
    const int y = static_cast<int>(powerUp.y);
    switch (powerUp.type) {
        case PowerUpType::Heart:
            tft.fillCircle(x + 2, y + 3, 2, ILI9341_RED);
            tft.fillCircle(x + 6, y + 3, 2, ILI9341_RED);
            tft.fillTriangle(x, y + 4, x + 8, y + 4, x + 4, y + 8, ILI9341_RED);
            break;
        case PowerUpType::Armor:
            tft.fillTriangle(x, y + 1, x + 8, y + 1, x + 4, y + 8, ILI9341_CYAN);
            tft.drawTriangle(x, y + 1, x + 8, y + 1, x + 4, y + 8, ILI9341_WHITE);
            break;
        case PowerUpType::Grenade:
            tft.fillCircle(x + 4, y + 5, 3, ILI9341_GREEN);
            tft.drawFastVLine(x + 4, y, 3, ILI9341_YELLOW);
            break;
        case PowerUpType::Invulnerability:
            tft.drawCircle(x + 4, y + 4, 4, ILI9341_CYAN);
            tft.drawCircle(x + 4, y + 4, 2, ILI9341_WHITE);
            tft.drawPixel(x + 4, y + 4, ILI9341_YELLOW);
            break;
    }
}

void drawTank(const Tank& tank) {
    if (!tank.alive) {
        return;
    }
    const uint32_t now = millis();
    const bool bonusProtected = !tank.enemy &&
                                isInvulnerable(now, tank.bonusInvulnerableUntil);
    const bool spawnProtected = !tank.enemy &&
                                isInvulnerable(now, tank.spawnInvulnerableUntil);
    if (spawnProtected && !bonusProtected && (now / 150) % 2 != 0) {
        return;
    }
    const int x = static_cast<int>(tank.x);
    const int y = static_cast<int>(tank.y);
    if (tank.type == EnemyType::SuperBoss) {
        constexpr int BOSS_HEALTH_BAR_WIDTH = 18;
        const int healthWidth = (tank.hitPoints * BOSS_HEALTH_BAR_WIDTH + 19) / 20;
        tft.fillRect(x - 4, y - 5, BOSS_HEALTH_BAR_WIDTH, 3, ILI9341_RED);
        tft.fillRect(x - 4, y - 5, healthWidth, 3, ILI9341_GREEN);
    }
    tft.fillRect(x, y, TANK_SIZE, TANK_SIZE, tank.color);
#ifdef BATTLECITY_PICO2
    tft.fillRect(x + 2, y + 2, 6, 6, ILI9341_BLACK);
    tft.fillRect(x + 4, y + 4, 2, 2, tank.color);
    switch (tank.direction) {
        case TankDirection::Up: tft.fillRect(x + 4, y - 2, 2, 6, tank.color); break;
        case TankDirection::Right: tft.fillRect(x + 7, y + 4, 6, 2, tank.color); break;
        case TankDirection::Down: tft.fillRect(x + 4, y + 6, 2, 6, tank.color); break;
        case TankDirection::Left: tft.fillRect(x - 3, y + 4, 6, 2, tank.color); break;
        case TankDirection::None: break;
    }
#else
    tft.fillRect(x + 2, y + 2, 8, 8, ILI9341_BLACK);
    tft.fillRect(x + 4, y + 4, 4, 4, tank.color);
    switch (tank.direction) {
        case TankDirection::Up: tft.fillRect(x + 5, y - 3, 2, 8, tank.color); break;
        case TankDirection::Right: tft.fillRect(x + 7, y + 5, 8, 2, tank.color); break;
        case TankDirection::Down: tft.fillRect(x + 5, y + 7, 2, 8, tank.color); break;
        case TankDirection::Left: tft.fillRect(x - 3, y + 5, 8, 2, tank.color); break;
        case TankDirection::None: break;
    }
#endif
    if (tank.miniBoss) {
        tft.drawRect(x - 1, y - 1, TANK_SIZE + 2, TANK_SIZE + 2, ILI9341_WHITE);
    }
    if (bonusProtected) {
        tft.drawRoundRect(x - 2, y - 2, TANK_SIZE + 4, TANK_SIZE + 4, 2, ILI9341_CYAN);
        tft.drawRoundRect(x - 4, y - 4, TANK_SIZE + 8, TANK_SIZE + 8, 3, ILI9341_CYAN);
    }
}

uint8_t superBossHitPointsRemaining() {
    for (const Tank& enemy : enemies) {
        if (enemy.alive && enemy.type == EnemyType::SuperBoss) {
            return enemy.hitPoints;
        }
    }
    return 0;
}

const Tank* activeMiniBoss() {
    for (const Tank& enemy : enemies) {
        if (enemy.alive && enemy.miniBoss) {
            return &enemy;
        }
    }
    return nullptr;
}

void drawGame() {
    tft.fillScreen(ILI9341_BLACK);
    const Tank* miniBoss = activeMiniBoss();
#ifdef BATTLECITY_PICO2
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(3, 10);
    tft.print("LIVES");
    tft.setTextColor(ILI9341_YELLOW);
    tft.setCursor(3, 28);
    tft.print("P1:");
    tft.print(playerLives[0]);
    tft.setCursor(3, 44);
    tft.setTextColor(ILI9341_CYAN);
    tft.print("P2:");
    if (selectedPlayers == 2) {
        tft.print(playerLives[1]);
    } else {
        tft.print("-");
    }

    tft.setCursor(283, 10);
    tft.setTextColor(ILI9341_WHITE);
    tft.print("STAGE");
    tft.setCursor(283, 28);
    tft.print(currentStage);
    tft.setCursor(283, 52);
    tft.setTextColor(currentStage == BATTLE_STAGE_COUNT || miniBoss != nullptr ?
                      ILI9341_GREEN : ILI9341_ORANGE);
    if (currentStage == BATTLE_STAGE_COUNT) {
        tft.print("BOSS");
        tft.setCursor(283, 68);
        tft.print("HP:");
        tft.print(superBossHitPointsRemaining());
    } else if (miniBoss != nullptr) {
        tft.print("MINI");
        tft.setCursor(283, 68);
        tft.print("HP:");
        tft.print(miniBoss->hitPoints);
    } else {
        tft.print("TANKS");
        tft.setCursor(283, 68);
        tft.print(enemiesToDefeatForStage(currentStage) - enemiesDefeated);
    }
    tft.drawFastVLine(PLAYFIELD_X - 1, 0, SCREEN_HEIGHT, ILI9341_DARKGREY);
    tft.drawFastVLine(PLAYFIELD_X + PLAYFIELD_SIZE, 0, SCREEN_HEIGHT, ILI9341_DARKGREY);
#else
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(7, 7);
    tft.print("P1:");
    tft.print(playerLives[0]);
    if (selectedPlayers == 2) {
        tft.setCursor(48, 7);
        tft.setTextColor(ILI9341_CYAN);
        tft.print("P2:");
        tft.print(playerLives[1]);
    }
    tft.setCursor(112, 7);
    tft.setTextColor(ILI9341_WHITE);
    tft.print("STAGE ");
    tft.print(currentStage);
    tft.setCursor(174, 7);
    tft.setTextColor(currentStage == BATTLE_STAGE_COUNT ? ILI9341_GREEN : ILI9341_ORANGE);
    if (currentStage == BATTLE_STAGE_COUNT) {
        tft.print("BOSS HP ");
        tft.print(superBossHitPointsRemaining());
    } else if (miniBoss != nullptr) {
        tft.print("MINI HP ");
        tft.print(miniBoss->hitPoints);
    } else {
        tft.print("ENEMY ");
        tft.print(enemiesDefeated);
    }
    tft.drawFastHLine(0, 22, SCREEN_WIDTH, ILI9341_DARKGREY);
#endif

    for (int row = 0; row < MAP_ROWS; ++row) {
        for (int column = 0; column < MAP_COLUMNS; ++column) {
            drawTile(column, row);
        }
    }
    drawPowerUp();
    for (const Tank& enemy : enemies) {
        drawTank(enemy);
    }
    for (const Tank& player : players) {
        drawTank(player);
    }
    for (const Bullet& bullet : bullets) {
        if (bullet.active) {
            tft.fillRect(static_cast<int>(bullet.x), static_cast<int>(bullet.y),
                         4, 4, ILI9341_WHITE);
        }
    }
}

void drawTitle() {
    tft.fillScreen(ILI9341_BLACK);
#ifdef BATTLECITY_PICO2
    tft.setTextColor(ILI9341_WHITE);
    tft.setTextSize(1);
    tft.setCursor(10, 8);
    tft.print("I-      00 HI- 20000");

    tft.setTextColor(ILI9341_ORANGE);
    tft.setTextSize(3);
    tft.setCursor(104, 35);
    tft.print("BATTLE");
    tft.setCursor(122, 68);
    tft.print("CITY");

    tft.setTextColor(ILI9341_YELLOW);
    tft.setTextSize(1);
    tft.setCursor(108, 112);
    tft.print(selectedPlayers == 1 ? ">" : " ");
    tft.print(" 1 PLAYER");
    tft.setCursor(108, 130);
    tft.print(selectedPlayers == 2 ? ">" : " ");
    tft.print(" 2 PLAYERS");
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(112, 148);
    tft.print("SOUND: ");
    tft.setTextColor(soundEnabled ? ILI9341_GREEN : ILI9341_RED);
    tft.print(soundEnabled ? "ON" : "OFF");
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(106, 164);
    tft.print("UP/DN: PLAYERS L/R: SOUND");
    tft.setCursor(126, 181);
    tft.print("STAGE ");
    tft.print(currentStage);
    tft.print(" / ");
    tft.print(BATTLE_STAGE_COUNT);
    tft.setCursor(112, 198);
    tft.print("PRESS START TO PLAY");
    tft.setCursor(128, 218);
    tft.print("© 1985 NAMCO LTD.");
#else
    tft.setTextColor(ILI9341_WHITE);
    tft.setTextSize(1);
    tft.setCursor(8, 18);
    tft.print("I-      00 HI- 20000");

    tft.setTextColor(ILI9341_ORANGE);
    tft.setTextSize(3);
    tft.setCursor(22, 56);
    tft.print("BATTLE");
    tft.setCursor(62, 92);
    tft.print("CITY");

    tft.setTextColor(ILI9341_YELLOW);
    tft.setTextSize(1);
    tft.setCursor(54, 166);
    tft.print(selectedPlayers == 1 ? ">" : " ");
    tft.print(" 1 PLAYER");
    tft.setCursor(54, 184);
    tft.print(selectedPlayers == 2 ? ">" : " ");
    tft.print(" 2 PLAYERS");
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(54, 202);
    tft.print("SOUND: ");
    tft.setTextColor(soundEnabled ? ILI9341_GREEN : ILI9341_RED);
    tft.print(soundEnabled ? "ON" : "OFF");
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(40, 222);
    tft.print("UP/DN: PLAYERS L/R: SOUND");
    tft.setCursor(44, 238);
    tft.print("STAGE ");
    tft.print(currentStage);
    tft.print(" / ");
    tft.print(BATTLE_STAGE_COUNT);
    tft.setCursor(44, 254);
    tft.print("PRESS START TO PLAY");
    tft.setCursor(48, 278);
    tft.print("© 1985 NAMCO LTD.");
#endif
}

void startSelectedGame(bool continueLives = false);

void drawGameOverChoices(int x, int firstY, int lineHeight) {
    const uint8_t choiceCount = 3;
    for (uint8_t index = 0; index < choiceCount; ++index) {
        const GameOverChoice choice = static_cast<GameOverChoice>(index);
        tft.setCursor(x, firstY + index * lineHeight);
        tft.setTextColor(gameOverChoice == choice ? ILI9341_YELLOW : ILI9341_WHITE);
        tft.print(gameOverChoice == choice ? "> " : "  ");
        switch (choice) {
            case GameOverChoice::ReturnToTitle:
                tft.print("BACK TO TITLE");
                break;
            case GameOverChoice::RetryStage:
                tft.print("RETRY STAGE ");
                tft.print(currentStage);
                break;
            case GameOverChoice::SelectStage:
                tft.print("GO TO LEVEL ");
                tft.print(selectedGameOverStage);
                break;
        }
    }
}

void drawResult() {
    tft.fillScreen(ILI9341_BLACK);
#ifdef BATTLECITY_PICO2
    tft.setTextSize(2);
    tft.setTextColor(victory ? ILI9341_YELLOW : ILI9341_RED);
    tft.setCursor(68, 72);
    if (victory && currentStage == BATTLE_STAGE_COUNT) {
        tft.print("SUPER BOSS!");
    } else if (victory) {
        tft.print("STAGE ");
        tft.print(currentStage);
        tft.print(" CLEAR!");
    } else {
        tft.print("GAME OVER");
    }
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(125, 112);
    tft.print("PLAYER KILLS");
    tft.setTextColor(ILI9341_YELLOW);
    tft.setCursor(120, 132);
    tft.print("P1: ");
    tft.print(playerKills[0]);
    if (selectedPlayers == 2) {
        tft.setTextColor(ILI9341_CYAN);
        tft.setCursor(172, 132);
        tft.print("P2: ");
        tft.print(playerKills[1]);
    }
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(119, 158);
    tft.print("ENEMIES DEFEATED: ");
    tft.print(enemiesDefeated);
    if (victory && currentStage < BATTLE_STAGE_COUNT) {
        tft.setCursor(104, 190);
        tft.print("START: NEXT STAGE");
    } else if (victory) {
        tft.setCursor(104, 190);
        tft.print("START: NEW CAMPAIGN");
    } else {
        drawGameOverChoices(92, 178, 16);
        tft.setCursor(88, 226);
        tft.setTextColor(ILI9341_DARKGREY);
        tft.print("UP/DN SELECT  L/R LEVEL");
    }
#else
    tft.setTextSize(2);
    tft.setTextColor(victory ? ILI9341_YELLOW : ILI9341_RED);
    tft.setCursor(24, 95);
    if (victory && currentStage == BATTLE_STAGE_COUNT) {
        tft.print("SUPER BOSS!");
    } else if (victory) {
        tft.print("STAGE ");
        tft.print(currentStage);
        tft.print(" CLEAR!");
    } else {
        tft.print("GAME OVER");
    }
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(90, 164);
    tft.print("PLAYER KILLS");
    tft.setTextColor(ILI9341_YELLOW);
    tft.setCursor(54, 184);
    tft.print("P1: ");
    tft.print(playerKills[0]);
    if (selectedPlayers == 2) {
        tft.setTextColor(ILI9341_CYAN);
        tft.setCursor(128, 184);
        tft.print("P2: ");
        tft.print(playerKills[1]);
    }
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(36, 212);
    tft.print("ENEMIES DEFEATED: ");
    tft.print(enemiesDefeated);
    if (victory && currentStage < BATTLE_STAGE_COUNT) {
        tft.setCursor(46, 248);
        tft.print("START: NEXT STAGE");
    } else if (victory) {
        tft.setCursor(46, 248);
        tft.print("START: NEW CAMPAIGN");
    } else {
        drawGameOverChoices(28, 240, 16);
        tft.setCursor(30, 294);
        tft.setTextColor(ILI9341_DARKGREY);
        tft.print("UP/DN SELECT  L/R LEVEL");
    }
#endif
}

void drawStatsTankIcon(int x, int y, uint16_t color) {
    tft.fillRect(x, y + 1, 12, 3, color);
    tft.fillRect(x, y + 8, 12, 3, color);
    tft.fillRect(x + 2, y + 4, 9, 4, color);
    tft.fillRect(x + 5, y + 3, 4, 6, color);
    tft.fillRect(x + 8, y + 5, 7, 2, color);
    tft.drawFastHLine(x + 2, y + 2, 2, ILI9341_BLACK);
    tft.drawFastHLine(x + 7, y + 2, 2, ILI9341_BLACK);
    tft.drawFastHLine(x + 2, y + 9, 2, ILI9341_BLACK);
    tft.drawFastHLine(x + 7, y + 9, 2, ILI9341_BLACK);
}

uint16_t statsTarget(uint8_t player, uint8_t row) {
    return row < REGULAR_ENEMY_TYPE_COUNT ?
        playerTankKills[player][row] : playerBossHits[player];
}

uint16_t statsPlayerCount(uint8_t player, uint8_t row, uint32_t elapsed) {
    return animatedStatsPlayerCount(statsTarget(0, row),
                                    selectedPlayers == 2 ? statsTarget(1, row) : 0,
                                    player, elapsed);
}

uint32_t statsRowDuration(uint8_t row) {
    const uint16_t p1Target = statsTarget(0, row);
    const uint16_t p2Target = selectedPlayers == 2 ? statsTarget(1, row) : 0;
    return statsCountPhaseDuration(p1Target, p2Target);
}

uint32_t statsAnimationDuration() {
    uint32_t duration = 0;
    for (uint8_t row = 0; row <= REGULAR_ENEMY_TYPE_COUNT; ++row) {
        duration += statsRowDuration(row);
    }
    duration += STATS_SCORE_ANIMATION_MS;
    return duration;
}

uint32_t statsRowElapsed(uint8_t row, uint32_t elapsed) {
    uint32_t offset = 0;
    for (uint8_t previousRow = 0; previousRow < row; ++previousRow) {
        offset += statsRowDuration(previousRow);
    }
    return elapsed > offset ? elapsed - offset : 0;
}

uint32_t statsScoreElapsed(uint32_t elapsed) {
    uint32_t offset = 0;
    for (uint8_t row = 0; row <= REGULAR_ENEMY_TYPE_COUNT; ++row) {
        offset += statsRowDuration(row);
    }
    return elapsed > offset ? elapsed - offset : 0;
}

void drawStatsRow(uint8_t row, int y, uint32_t elapsed) {
    const uint16_t colors[REGULAR_ENEMY_TYPE_COUNT + 1] = {
        ILI9341_RED, ILI9341_ORANGE, ILI9341_LIGHTGREY, ILI9341_MAGENTA, ILI9341_GREEN};
    const char* labels[REGULAR_ENEMY_TYPE_COUNT + 1] = {
        "STANDARD", "SCOUT", "HEAVY", "SNIPER", "BOSS HITS"};
#ifdef BATTLECITY_PICO2
    constexpr int p1CountX = 144;
    constexpr int p2CountX = 232;
#else
    constexpr int p1CountX = 130;
    constexpr int p2CountX = 194;
#endif
    drawStatsTankIcon(8, y, colors[row]);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(28, y + 2);
    tft.print(labels[row]);
    if (statsCounterIsVisible(elapsed)) {
        tft.setTextColor(ILI9341_YELLOW);
        tft.setCursor(p1CountX, y + 2);
        tft.print(statsPlayerCount(0, row, elapsed));
        if (selectedPlayers == 2) {
            tft.setTextColor(ILI9341_CYAN);
            tft.setCursor(p2CountX, y + 2);
            tft.print(statsPlayerCount(1, row, elapsed));
        }
    }
}

void drawStats() {
    const uint32_t elapsed = millis() - statsStartedAt;
    const uint32_t scoreElapsed = statsScoreElapsed(elapsed);
    const uint32_t playerOneScore = animatedStatsValue(
        playerScores[0], scoreElapsed, STATS_SCORE_ANIMATION_MS);
    const uint32_t playerTwoScore = selectedPlayers == 2 ? animatedStatsValue(
        playerScores[1], scoreElapsed, STATS_SCORE_ANIMATION_MS) : 0;
    bool statsCounterAdvanced = false;
    tft.fillScreen(ILI9341_BLACK);
    tft.setTextColor(ILI9341_YELLOW);
    tft.setTextSize(2);
#ifdef BATTLECITY_PICO2
    tft.setCursor(67, 4);
#else
    tft.setCursor(23, 24);
#endif
    tft.print("STAGE ");
    tft.print(currentStage);
    tft.print(victory ? " SCORE" : " LOST");

    tft.setTextSize(1);
    tft.setTextColor(ILI9341_YELLOW);
#ifdef BATTLECITY_PICO2
    tft.setCursor(139, 27);
#else
    tft.setCursor(111, 54);
#endif
    tft.print("1 PLAYER");
    if (selectedPlayers == 2) {
        tft.setTextColor(ILI9341_CYAN);
#ifdef BATTLECITY_PICO2
        tft.setCursor(227, 27);
#else
        tft.setCursor(175, 54);
#endif
        tft.print("2 PLAYER");
    }

#ifdef BATTLECITY_PICO2
    const int firstRowY = 43;
    const int rowSpacing = 25;
#else
    const int firstRowY = 69;
    const int rowSpacing = 26;
#endif
    for (uint8_t row = 0; row <= REGULAR_ENEMY_TYPE_COUNT; ++row) {
        const uint32_t rowElapsed = statsRowElapsed(row, elapsed);
        const uint16_t playerOneCount = statsPlayerCount(0, row, rowElapsed);
        const uint16_t playerTwoCount = selectedPlayers == 2 ?
            statsPlayerCount(1, row, rowElapsed) : 0;
        statsCounterAdvanced = statsCounterTicker.update(row, playerOneCount, playerTwoCount) ||
                               statsCounterAdvanced;
        drawStatsRow(row, firstRowY + row * rowSpacing, rowElapsed);
    }
    if (statsScoreTicker.update(playerOneScore, playerTwoScore) || statsCounterAdvanced) {
        playTone(1200, 18);
    }

    tft.setTextColor(ILI9341_YELLOW);
#ifdef BATTLECITY_PICO2
    tft.setCursor(70, firstRowY + (REGULAR_ENEMY_TYPE_COUNT + 1) * rowSpacing + 2);
#else
    tft.setCursor(8, firstRowY + (REGULAR_ENEMY_TYPE_COUNT + 1) * rowSpacing + 2);
#endif
    tft.print("P1 SCORE: ");
    if (statsCounterIsVisible(scoreElapsed)) {
        tft.print(playerOneScore);
    }
    if (selectedPlayers == 2) {
        tft.setTextColor(ILI9341_CYAN);
#ifdef BATTLECITY_PICO2
        tft.setCursor(170, firstRowY + (REGULAR_ENEMY_TYPE_COUNT + 1) * rowSpacing + 2);
#else
        tft.setCursor(8, firstRowY + (REGULAR_ENEMY_TYPE_COUNT + 1) * rowSpacing + 18);
#endif
        tft.print("P2 SCORE: ");
        if (statsCounterIsVisible(scoreElapsed)) {
            tft.print(playerTwoScore);
        }
    }
    tft.setTextColor(ILI9341_DARKGREY);
    tft.setCursor(48, SCREEN_HEIGHT - 14);
    if (!statsMayContinue(elapsed, statsAnimationDuration())) {
        tft.print("PLEASE WAIT...");
    } else if (victory) {
        tft.print(currentStage == BATTLE_STAGE_COUNT ?
                  "START: NEW CAMPAIGN" : "START: NEXT LEVEL");
    } else {
        tft.print("START: GAME OVER");
    }
}

void resetGameOverMenu(uint32_t now) {
    gameOverChoice = GameOverChoice::RetryStage;
    selectedGameOverStage = currentStage;
    lastMenuMove = now;
}

void handleGameOverInput(uint32_t now, TankDirection direction, bool confirm) {
    if (now - lastMenuMove > 220) {
        const uint8_t choiceCount = 3;
        if (direction == TankDirection::Up || direction == TankDirection::Down) {
            int choice = static_cast<int>(gameOverChoice);
            choice += direction == TankDirection::Down ? 1 : choiceCount - 1;
            gameOverChoice = static_cast<GameOverChoice>(choice % choiceCount);
            lastMenuMove = now;
            renderNeeded = true;
        } else if (gameOverChoice == GameOverChoice::SelectStage &&
                   (direction == TankDirection::Left || direction == TankDirection::Right)) {
            const uint8_t adjusted = adjustStageSelection(
                selectedGameOverStage, direction == TankDirection::Right ? 1 : -1);
            if (adjusted != selectedGameOverStage) {
                selectedGameOverStage = adjusted;
                renderNeeded = true;
            }
            lastMenuMove = now;
        }
    }

    if (!confirm) {
        return;
    }
    switch (gameOverChoice) {
        case GameOverChoice::ReturnToTitle:
            currentStage = 1;
            screen = Screen::Title;
            victory = false;
            renderNeeded = true;
            break;
        case GameOverChoice::RetryStage:
            startSelectedGame(false);
            break;
        case GameOverChoice::SelectStage:
            currentStage = clampStageSelection(selectedGameOverStage);
            startSelectedGame(true);
            break;
    }
}

void presentFrame() {
#ifdef BATTLECITY_PICO2
    display.startWrite();
    display.setAddrWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    display.writePixels(canvas.getBuffer(),
                        static_cast<uint32_t>(SCREEN_WIDTH) * SCREEN_HEIGHT);
    display.endWrite();
#endif
}

void startSelectedGame(bool continueLives) {
    if (continueLives) {
        preparePlayerLivesForNextStage(playerLives, selectedPlayers);
    } else {
        initializePlayerLives(playerLives, selectedPlayers);
    }
    resetGame();
    renderNeeded = true;
}

} // namespace

void setup() {
    pinMode(PIN_FIRE1, INPUT_PULLUP);
    pinMode(PIN_FIRE2, INPUT_PULLUP);
    pinMode(PIN_START, INPUT_PULLUP);
    pinMode(PIN_BUZZER, OUTPUT);
    analogReadResolution(12);

#ifdef BATTLECITY_PICO2
    pinMode(PIN_JOYSTICK_MUX_S0, OUTPUT);
    pinMode(PIN_JOYSTICK_MUX_S1, OUTPUT);
    SPI.setSCK(PIN_TFT_SCLK);
    SPI.setTX(PIN_TFT_MOSI);
    SPI.begin();
#else
    displaySpi.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
    display.begin();
    display.setRotation(0);
#endif
#ifdef BATTLECITY_PICO2
    display.init(240, 320);
    display.setSPISpeed(40000000);
    display.setRotation(1);
    display.invertDisplay(false);
    uint8_t madctl = ST77XX_MADCTL_MV | 0x08;
    display.sendCommand(ST77XX_MADCTL, &madctl, 1);
#endif
    display.fillScreen(ILI9341_BLACK);

    delay(250);
    uint32_t totalX1 = 0;
    uint32_t totalY1 = 0;
    uint32_t totalX2 = 0;
    uint32_t totalY2 = 0;
    for (int sample = 0; sample < 24; ++sample) {
        totalX1 += readJoystickAxis(PIN_JOY1_X, 0);
        totalY1 += readJoystickAxis(PIN_JOY1_Y, 0);
        totalX2 += readJoystickAxis(PIN_JOY2_X, 1);
        totalY2 += readJoystickAxis(PIN_JOY2_Y, 1);
        delay(4);
    }
    centerX[0] = totalX1 / 24;
    centerY[0] = totalY1 / 24;
    centerX[1] = totalX2 / 24;
    centerY[1] = totalY2 / 24;
    randomSeed(readJoystickAxis(PIN_JOY1_X, 0) ^ micros());

    drawTitle();
    presentFrame();
    playTone(660, 80);
}

void loop() {
    const uint32_t now = millis();
    const bool fire1 = pressedEdge(PIN_FIRE1, previousFire1);
    const bool fire2 = pressedEdge(PIN_FIRE2, previousFire2);
    const bool start = pressedEdge(PIN_START, previousStart);

    if (screen == Screen::Title) {
        const TankDirection menuDirection = readDirection(PIN_JOY1_X, PIN_JOY1_Y, 0);
        const bool horizontalMenuDirection = menuDirection == TankDirection::Left ||
                                             menuDirection == TankDirection::Right;
        if (!horizontalMenuDirection) {
            soundToggleReady = true;
        }
        if (now - lastMenuMove > 220 &&
            (menuDirection == TankDirection::Up || menuDirection == TankDirection::Down)) {
            selectedPlayers = selectedPlayers == 1 ? 2 : 1;
            lastMenuMove = now;
            renderNeeded = true;
        } else if (now - lastMenuMove > 220 && horizontalMenuDirection && soundToggleReady) {
            soundEnabled = soundEnabledAfterMenuInput(soundEnabled, menuDirection);
            soundToggleReady = false;
            lastMenuMove = now;
            renderNeeded = true;
        }
        if (start || fire1 || fire2) {
            startSelectedGame(false);
        }
    } else if (screen == Screen::Playing) {
        if (now - lastGameTick >= GAME_TICK_MS) {
            lastGameTick = now;
            updateBaseArmor(now);
            const bool grenadeUsed = updatePlayers(
                now, fire1 || digitalRead(PIN_FIRE1) == LOW,
                fire2 || digitalRead(PIN_FIRE2) == LOW);
            updateEnemies(now);
            updateBullets(now);
            if (!grenadeUsed) {
                spawnEnemy(now);
            }

            bool noLives = true;
            for (uint8_t player = 0; player < selectedPlayers; ++player) {
                noLives = noLives && playerLives[player] == 0 && !players[player].alive;
            }
            if (baseDestroyed || noLives) {
                screen = Screen::Stats;
                victory = false;
                resetGameOverMenu(now);
                statsPauseComplete = false;
                statsStartedAt = now;
                statsScoreTicker.reset();
                statsCounterTicker.reset();
                lastRender = now - RENDER_INTERVAL_MS;
                renderNeeded = true;
            } else if (enemiesDefeated >= enemiesToDefeatForStage(currentStage)) {
                screen = Screen::Stats;
                victory = true;
                statsPauseComplete = false;
                statsStartedAt = now;
                statsScoreTicker.reset();
                statsCounterTicker.reset();
                lastRender = now - RENDER_INTERVAL_MS;
                renderNeeded = true;
            } else {
                renderNeeded = true;
            }
        }
    } else if (screen == Screen::Stats) {
        if (statsPauseComplete && (start || fire1 || fire2)) {
            if (statsCompletionAction(victory) == StatsCompletionAction::NextStage) {
                currentStage = nextCampaignStage(currentStage);
                startSelectedGame(true);
            } else {
                screen = Screen::Result;
                resetGameOverMenu(now);
                renderNeeded = true;
            }
        }
    } else if (screen == Screen::Result) {
        if (!victory) {
            const TankDirection physicalDirection =
                oppositeDirection(readDirection(PIN_JOY1_X, PIN_JOY1_Y, 0));
            handleGameOverInput(now, physicalDirection, start || fire1 || fire2);
        }
    }

    if (screen == Screen::Stats && !statsPauseComplete) {
        renderNeeded = true;
    }
    if (renderNeeded && now - lastRender >= RENDER_INTERVAL_MS) {
        if (screen == Screen::Title) {
            drawTitle();
        } else if (screen == Screen::Playing) {
            drawGame();
        } else if (screen == Screen::Stats) {
            drawStats();
        } else {
            drawResult();
        }
        presentFrame();
        if (screen == Screen::Stats &&
            statsMayContinue(now - statsStartedAt, statsAnimationDuration())) {
            statsPauseComplete = true;
        }
        lastRender = now;
        renderNeeded = false;
    }
}
