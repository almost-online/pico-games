#include "combat.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino.h>

#include "../app_platform.h"
#include "combat_logic.h"

namespace CombatGame {
namespace {

constexpr int ARENA_X = 10;
constexpr int ARENA_Y = 20;
constexpr uint32_t EXIT_COMBO_HOLD_MS = 5000;
constexpr uint32_t RENDER_INTERVAL_MS = 35;
constexpr uint32_t ENGINE_TONE_INTERVAL_MS = 520;
constexpr uint16_t COLOR_BACKGROUND = 0x0008;
constexpr uint16_t COLOR_ARENA = 0x0861;
constexpr uint16_t COLOR_WALL = 0x7BEF;
constexpr uint16_t COLOR_WALL_LIGHT = 0xBDF7;
constexpr uint16_t COLOR_PANEL = 0x10A2;
constexpr uint16_t COLOR_CYAN = 0x07FF;
constexpr uint16_t COLOR_RED = 0xF800;
constexpr uint16_t COLOR_GREEN = 0x07E0;
constexpr uint16_t COLOR_YELLOW = 0xFFE0;
constexpr uint16_t COLOR_ORANGE = 0xFD20;
constexpr uint16_t COLOR_WHITE = 0xFFFF;
constexpr uint16_t COLOR_DIM = 0x8410;

enum class Screen : uint8_t { Setup, Playing, Results };

struct ScreenPoint {
    int x;
    int y;
};

Combat::GameState game;
Combat::Settings setupSettings;
Screen screen = Screen::Setup;
uint8_t selectedSetting = 0;
uint32_t lastMenuMoveAt = 0;
uint32_t lastRenderAt = 0;
uint32_t lastEngineToneAt = 0;
uint32_t exitComboStartedAt = 0;
bool exitComboActive = false;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;

bool isPressed(int pin) {
    return digitalRead(pin) == LOW;
}

bool pressedEdge(int pin, bool& previousState) {
    const bool down = isPressed(pin);
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

uint16_t playerColor(uint8_t player) {
    if (player == 0) return COLOR_CYAN;
    return game.settings.opponent == Combat::Opponent::Cpu ? COLOR_GREEN : COLOR_RED;
}

const char* arenaName(Combat::Arena arena) {
    switch (arena) {
        case Combat::Arena::Open: return "OPEN";
        case Combat::Arena::ClassicMaze: return "MAZE";
        case Combat::Arena::Ricochet: return "RICOCHET";
        case Combat::Arena::Bunker: return "BUNKER";
    }
    return "OPEN";
}

const char* modeName(Combat::Mode mode) {
    switch (mode) {
        case Combat::Mode::TankPong: return "TANK PONG";
        case Combat::Mode::DirectHit: return "DIRECT HIT";
        case Combat::Mode::InvisibleTanks: return "INVISIBLE";
        case Combat::Mode::Biplanes: return "BIPLANES";
    }
    return "TANK PONG";
}

const char* settingName(uint8_t setting) {
    static const char* const names[] = {
        "OPPONENT", "ARENA", "GAME MODE", "CONTROL", "GUIDED SHOTS", "START MATCH"};
    return names[setting < 6 ? setting : 0];
}

void playTone(uint16_t frequency, uint16_t duration) {
    if (AppPlatform::isSoundEnabled()) {
        tone(AppPlatform::PIN_BUZZER, frequency, duration);
    }
}

void drawSetup() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 3, COLOR_YELLOW);
    tft.setTextColor(COLOR_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(14, 10);
    tft.print("COMBAT");
    tft.setTextColor(COLOR_WHITE);
    tft.setTextSize(1);
    tft.setCursor(118, 18);
    tft.print("TANK PONG / ATARI 2600 TRIBUTE");
    tft.drawFastHLine(12, 38, 296, 0x31A6);

    const int firstY = 46;
    const int rowHeight = 24;
    const int gap = 4;
    for (uint8_t row = 0; row < 6; ++row) {
        const int y = firstY + row * (rowHeight + gap);
        const bool selected = row == selectedSetting;
        tft.fillRoundRect(14, y, 292, rowHeight, 4,
                          selected ? 0x2125 : COLOR_PANEL);
        tft.drawRoundRect(14, y, 292, rowHeight, 4,
                          selected ? COLOR_YELLOW : 0x31A6);
        tft.setTextColor(selected ? COLOR_YELLOW : 0xBDF7);
        tft.setTextSize(1);
        tft.setCursor(24, y + 8);
        tft.print(settingName(row));
        tft.setTextColor(COLOR_WHITE);
        tft.setCursor(168, y + 8);
        switch (row) {
            case 0:
                tft.print(setupSettings.opponent == Combat::Opponent::Cpu
                              ? "1P VS CPU" : "1P VS 2P");
                break;
            case 1: tft.print(arenaName(setupSettings.arena)); break;
            case 2: tft.print(modeName(setupSettings.mode)); break;
            case 3:
                tft.print(setupSettings.control == Combat::Control::DirectVector
                              ? "DIRECT VECTOR" : "TANK STEERING");
                break;
            case 4: tft.print(setupSettings.guided ? "ON" : "OFF"); break;
            case 5: tft.print("SCORE TO 10  /  2:00"); break;
        }
    }
    tft.setTextColor(0xBDF7);
    tft.setCursor(20, 220);
    tft.print("UP/DOWN SELECT   LEFT/RIGHT CHANGE   START/FIRE PLAY");
    AppPlatform::present();
}

void changeSetting(int direction) {
    switch (selectedSetting) {
        case 0:
            setupSettings.opponent = setupSettings.opponent == Combat::Opponent::Cpu
                ? Combat::Opponent::LocalPlayer : Combat::Opponent::Cpu;
            break;
        case 1: {
            int value = static_cast<int>(setupSettings.arena) + direction;
            if (value < 0) value = 3;
            if (value > 3) value = 0;
            setupSettings.arena = static_cast<Combat::Arena>(value);
            break;
        }
        case 2: {
            int value = static_cast<int>(setupSettings.mode) + direction;
            if (value < 0) value = 3;
            if (value > 3) value = 0;
            setupSettings.mode = static_cast<Combat::Mode>(value);
            break;
        }
        case 3:
            setupSettings.control = setupSettings.control == Combat::Control::DirectVector
                ? Combat::Control::TankSteering : Combat::Control::DirectVector;
            break;
        case 4: setupSettings.guided = !setupSettings.guided; break;
        default: break;
    }
    drawSetup();
}

void drawAmmo(Adafruit_GFX& tft, uint8_t player, int x, uint32_t now) {
    for (uint8_t slot = 0; slot < Combat::MAX_BULLETS_PER_PLAYER; ++slot) {
        const int cx = x + slot * 8;
        const uint8_t bulletIndex = static_cast<uint8_t>(
            player * Combat::MAX_BULLETS_PER_PLAYER + slot);
        const bool available = !game.bullets[bulletIndex].active &&
            static_cast<int32_t>(now - game.reloadAt[player][slot]) >= 0;
        const uint16_t color = available ? playerColor(player) : COLOR_DIM;
        if (available) tft.fillCircle(cx, 10, 2, color);
        else tft.drawCircle(cx, 10, 2, color);
    }
}

void drawWalls(Adafruit_GFX& tft) {
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(ARENA_X, ARENA_Y, Combat::ARENA_WIDTH,
                 Combat::ARENA_HEIGHT, COLOR_WALL);
    tft.fillRect(ARENA_X + 4, ARENA_Y + 4,
                 Combat::ARENA_WIDTH - 8, Combat::ARENA_HEIGHT - 8, COLOR_ARENA);
    tft.drawFastHLine(ARENA_X + 4, ARENA_Y + 4,
                      Combat::ARENA_WIDTH - 8, COLOR_WALL_LIGHT);
    for (uint8_t index = 0; game.settings.mode != Combat::Mode::Biplanes &&
                             index < game.wallCount; ++index) {
        const Combat::Wall& wall = game.walls[index];
        const int x = ARENA_X + wall.x;
        const int y = ARENA_Y + wall.y;
        tft.fillRect(x, y, wall.width, wall.height, COLOR_WALL);
        tft.drawFastHLine(x + 1, y + 1, wall.width - 2, COLOR_WALL_LIGHT);
        tft.drawFastVLine(x + 1, y + 1, wall.height - 2, COLOR_WALL_LIGHT);
        if (wall.width > 18) {
            tft.drawFastVLine(x + wall.width / 2, y + 2,
                              wall.height > 4 ? wall.height - 4 : 1, COLOR_DIM);
        }
    }
}

void drawTank(Adafruit_GFX& tft, uint8_t player, uint32_t now) {
    const Combat::Tank& tank = game.players[player];
    if (!tank.alive) {
        if (static_cast<int32_t>(tank.respawnAt - now) > 0) {
            const int cx = ARENA_X + tank.x / Combat::FIXED_ONE;
            const int cy = ARENA_Y + tank.y / Combat::FIXED_ONE;
            const uint32_t elapsed = Combat::SPIN_DURATION_MS -
                                     (tank.respawnAt - now);
            const int radius = 4 + static_cast<int>((elapsed / 90) % 5);
            const uint16_t color = (elapsed / 80) & 1 ? COLOR_YELLOW : COLOR_ORANGE;
            tft.drawCircle(cx, cy, radius, color);
            tft.drawLine(cx - radius, cy - radius, cx + radius, cy + radius, color);
            tft.drawLine(cx + radius, cy - radius, cx - radius, cy + radius, COLOR_WHITE);
        }
        return;
    }
    if (game.settings.mode == Combat::Mode::InvisibleTanks &&
        !Combat::isVisible(game, player, now)) return;
    if (static_cast<int32_t>(now - tank.invulnerableUntil) < 0 && (now / 100) % 2 == 0) {
        return;
    }

    const int32_t centerX = ARENA_X * Combat::FIXED_ONE + tank.x;
    const int32_t centerY = ARENA_Y * Combat::FIXED_ONE + tank.y;
    const int16_t forwardX = Combat::Detail::DIRECTIONS[tank.angle][0];
    const int16_t forwardY = Combat::Detail::DIRECTIONS[tank.angle][1];
    const uint16_t color = playerColor(player);
    const auto point = [centerX, centerY, forwardX, forwardY](int forward, int side) {
        const int32_t x = centerX + forwardX * forward - forwardY * side;
        const int32_t y = centerY + forwardY * forward + forwardX * side;
        return ScreenPoint{x / Combat::FIXED_ONE, y / Combat::FIXED_ONE};
    };
    const ScreenPoint frontLeft = point(7, -5);
    const ScreenPoint frontRight = point(7, 5);
    const ScreenPoint backRight = point(-7, 5);
    const ScreenPoint backLeft = point(-7, -5);
    const int cx = centerX / Combat::FIXED_ONE;
    const int cy = centerY / Combat::FIXED_ONE;

    if (game.settings.mode == Combat::Mode::Biplanes) {
        const ScreenPoint nose = point(10, 0);
        const ScreenPoint wingLeft = point(-2, -11);
        const ScreenPoint wingRight = point(-2, 11);
        const ScreenPoint tail = point(-8, 0);
        const ScreenPoint tailLeft = point(-4, -5);
        const ScreenPoint tailRight = point(-4, 5);
        tft.fillTriangle(nose.x, nose.y, wingLeft.x, wingLeft.y,
                         wingRight.x, wingRight.y, color);
        tft.fillTriangle(tail.x, tail.y, tailLeft.x, tailLeft.y,
                         tailRight.x, tailRight.y, COLOR_WHITE);
        tft.drawLine(cx, cy, nose.x, nose.y, COLOR_WHITE);
        return;
    }

    tft.fillTriangle(frontLeft.x, frontLeft.y, frontRight.x, frontRight.y,
                     backRight.x, backRight.y, color);
    tft.fillTriangle(frontLeft.x, frontLeft.y, backRight.x, backRight.y,
                     backLeft.x, backLeft.y, color);
    tft.drawLine(frontLeft.x, frontLeft.y, frontRight.x, frontRight.y, COLOR_WHITE);
    tft.drawLine(backLeft.x, backLeft.y, backRight.x, backRight.y, COLOR_DIM);
    const ScreenPoint muzzle = point(15, 0);
    tft.drawLine(cx, cy, muzzle.x, muzzle.y, COLOR_YELLOW);
    tft.drawCircle(cx, cy, 3, COLOR_WHITE);
    tft.fillCircle(cx, cy, 1, COLOR_YELLOW);
}

void drawBullets(Adafruit_GFX& tft, uint32_t now) {
    for (uint8_t index = 0; index < Combat::MAX_BULLETS; ++index) {
        const Combat::Bullet& bullet = game.bullets[index];
        if (!bullet.active) continue;
        const uint16_t color = playerColor(bullet.owner);
        for (uint8_t trail = 0; trail < bullet.trailCount; ++trail) {
            const int x = ARENA_X + bullet.trailX[trail] / Combat::FIXED_ONE;
            const int y = ARENA_Y + bullet.trailY[trail] / Combat::FIXED_ONE;
            tft.drawPixel(x, y, trail == 0 ? color : COLOR_DIM);
        }
        const int x = ARENA_X + bullet.x / Combat::FIXED_ONE;
        const int y = ARENA_Y + bullet.y / Combat::FIXED_ONE;
        tft.fillRect(x - 1, y - 1, 3, 3, COLOR_WHITE);
        tft.drawPixel(x, y, color);
        if (bullet.bounces > 0 && now - bullet.sparkAt < 100) {
            tft.drawCircle(x, y, 4, COLOR_WHITE);
            tft.drawLine(x - 3, y, x + 3, y, COLOR_YELLOW);
            tft.drawLine(x, y - 3, x, y + 3, COLOR_YELLOW);
        }
    }
}

void drawPlaying(uint32_t now) {
    Adafruit_GFX& tft = AppPlatform::display();
    drawWalls(tft);
    drawBullets(tft, now);
    drawTank(tft, 0, now);
    drawTank(tft, 1, now);

    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 20, ILI9341_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_CYAN);
    tft.setCursor(8, 6);
    tft.print("P1:");
    tft.print(game.players[0].score);
    drawAmmo(tft, 0, 58, now);
    const uint16_t seconds = Combat::remainingSeconds(game, now);
    tft.setTextColor(COLOR_YELLOW);
    tft.setCursor(128, 1);
    tft.print(modeName(game.settings.mode));
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(151, 11);
    tft.print(seconds / 60);
    tft.print(":");
    if (seconds % 60 < 10) tft.print("0");
    tft.print(seconds % 60);
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(194, 6);
    tft.print(arenaName(game.settings.arena));
    tft.setTextColor(playerColor(1));
    tft.setCursor(245, 6);
    tft.print(game.settings.opponent == Combat::Opponent::Cpu ? "CPU:" : "P2:");
    tft.print(game.players[1].score);
    drawAmmo(tft, 1, 289, now);
    AppPlatform::present();
}

void drawResults() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 4, COLOR_YELLOW);
    tft.setTextColor(COLOR_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(100, 14);
    tft.print("MATCH RESULTS");
    tft.setTextSize(1);
    for (uint8_t player = 0; player < Combat::MAX_PLAYERS; ++player) {
        const int x = 20 + player * 144;
        const int y = 55;
        const bool winner = game.roundWinner == static_cast<int8_t>(player);
        tft.fillRoundRect(x, y, 132, 112, 6, winner ? 0x2120 : COLOR_PANEL);
        tft.drawRoundRect(x, y, 132, 112, 6,
                          winner ? COLOR_YELLOW : playerColor(player));
        tft.setTextColor(playerColor(player));
        tft.setCursor(x + 12, y + 12);
        tft.print(player == 0 ? "PLAYER 1" :
                  (game.settings.opponent == Combat::Opponent::Cpu ? "CPU" : "PLAYER 2"));
        tft.setTextColor(COLOR_WHITE);
        tft.setCursor(x + 12, y + 34);
        tft.print("SCORE: ");
        tft.print(game.players[player].score);
        tft.setCursor(x + 12, y + 52);
        tft.print("KILLS: ");
        tft.print(game.players[player].kills);
        tft.setCursor(x + 12, y + 70);
        tft.print("DEATHS: ");
        tft.print(game.players[player].deaths);
        tft.setCursor(x + 12, y + 91);
        if (winner) {
            tft.setTextColor(COLOR_GREEN);
            tft.print("WINNER");
        } else if (game.roundWinner < 0) {
            tft.setTextColor(COLOR_YELLOW);
            tft.print("DRAW");
        } else {
            tft.setTextColor(COLOR_RED);
            tft.print("OUT");
        }
    }
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(28, 196);
    tft.print("START: REMATCH    FIRE 1: SETUP    FIRE 2: EXIT");
    AppPlatform::present();
}

void beginMatch(uint32_t now) {
    Combat::beginMatch(game, setupSettings, micros() ^ now, now);
    screen = Screen::Playing;
    lastRenderAt = 0;
    lastEngineToneAt = now;
    drawPlaying(now);
    playTone(680, 90);
}

Combat::Input playerInput(uint8_t player, bool firePressed, bool fireDown) {
    Combat::Input input;
    AppPlatform::readJoystickVector(player, input.stickX, input.stickY);
    input.firePressed = firePressed;
    input.fireDown = fireDown;
    return input;
}

void playGameSounds(uint32_t now, uint8_t events, const Combat::Input inputs[2]) {
    if (events & Combat::EventHit) {
        playTone(130, 260);
    } else if (events & Combat::EventRicochet) {
        playTone(static_cast<uint16_t>(480 + game.eventBounceCount * 170), 75);
    } else if (events & Combat::EventShot) {
        playTone(1180, 55);
    } else if (events & Combat::EventBulletClash) {
        playTone(900, 45);
    } else if (events & Combat::EventWall) {
        playTone(210, 65);
    } else if (events & Combat::EventRespawn) {
        playTone(720, 65);
    }

    const bool moving = inputs[0].stickX > 500 || inputs[0].stickX < -500 ||
                        inputs[0].stickY > 500 || inputs[0].stickY < -500 ||
                        (game.settings.opponent == Combat::Opponent::LocalPlayer &&
                         (inputs[1].stickX > 500 || inputs[1].stickX < -500 ||
                          inputs[1].stickY > 500 || inputs[1].stickY < -500));
    if (moving && now - lastEngineToneAt >= ENGINE_TONE_INTERVAL_MS) {
        playTone(105, 45);
        lastEngineToneAt = now;
    }
}

void updateSetup(uint32_t now, TankDirection direction, bool startPressed,
                 bool firePressed) {
    if (direction != TankDirection::None && now - lastMenuMoveAt >= 180) {
        if (direction == TankDirection::Up) {
            selectedSetting = static_cast<uint8_t>((selectedSetting + 5) % 6);
            drawSetup();
        } else if (direction == TankDirection::Down) {
            selectedSetting = static_cast<uint8_t>((selectedSetting + 1) % 6);
            drawSetup();
        } else if (direction == TankDirection::Left) {
            changeSetting(-1);
        } else if (direction == TankDirection::Right) {
            changeSetting(1);
        }
        lastMenuMoveAt = now;
    }
    if (startPressed || firePressed) beginMatch(now);
}

}  // namespace

void begin() {
    setupSettings = Combat::Settings{};
    selectedSetting = 0;
    screen = Screen::Setup;
    exitComboStartedAt = 0;
    exitComboActive = false;
    previousStart = isPressed(AppPlatform::PIN_START);
    previousFire1 = isPressed(AppPlatform::PIN_FIRE1);
    previousFire2 = isPressed(AppPlatform::PIN_FIRE2);
    lastMenuMoveAt = millis();
    drawSetup();
}

bool update() {
    const uint32_t now = millis();
    bool startPressed = pressedEdge(AppPlatform::PIN_START, previousStart);
    bool fire1Pressed = pressedEdge(AppPlatform::PIN_FIRE1, previousFire1);
    bool fire2Pressed = pressedEdge(AppPlatform::PIN_FIRE2, previousFire2);
    const bool startDown = isPressed(AppPlatform::PIN_START);
    const bool fire1Down = isPressed(AppPlatform::PIN_FIRE1);
    const bool fire2Down = isPressed(AppPlatform::PIN_FIRE2);
    const bool exitComboDown = startDown && (fire1Down || fire2Down);
    if (!exitComboDown) {
        exitComboActive = false;
    } else if (!exitComboActive) {
        exitComboActive = true;
        exitComboStartedAt = now;
    } else if (now - exitComboStartedAt >= EXIT_COMBO_HOLD_MS) {
        noTone(AppPlatform::PIN_BUZZER);
        digitalWrite(AppPlatform::PIN_BUZZER, LOW);
        return true;
    }
    if (exitComboDown) {
        startPressed = false;
        fire1Pressed = false;
        fire2Pressed = false;
    }
    if (!AppPlatform::controlsReady()) return false;

    if (screen == Screen::Setup) {
        updateSetup(now, AppPlatform::readDirection(0), startPressed,
                    fire1Pressed && !startDown);
        return false;
    }
    if (screen == Screen::Results) {
        if (fire1Pressed && !startDown) {
            setupSettings = game.settings;
            selectedSetting = 0;
            screen = Screen::Setup;
            drawSetup();
        } else if (fire2Pressed && !startDown) {
            return true;
        } else if (startPressed) {
            setupSettings = game.settings;
            beginMatch(now);
        }
        return false;
    }

    Combat::Input inputs[Combat::MAX_PLAYERS] = {};
    inputs[0] = playerInput(0, fire1Pressed && !exitComboDown,
                            fire1Down && !startDown && !exitComboDown);
    if (game.settings.opponent == Combat::Opponent::LocalPlayer) {
        inputs[1] = playerInput(1, fire2Pressed && !exitComboDown,
                                fire2Down && !startDown && !exitComboDown);
    }
    Combat::updateGame(game, inputs, now);
    playGameSounds(now, game.events, inputs);
    if (game.matchEnded) {
        screen = Screen::Results;
        playTone(game.roundWinner >= 0 ? 1050 : 360, 220);
        drawResults();
    } else if (now - lastRenderAt >= RENDER_INTERVAL_MS) {
        lastRenderAt = now;
        drawPlaying(now);
    }
    return false;
}

}  // namespace CombatGame