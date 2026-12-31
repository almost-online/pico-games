#include "maze_game.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino.h>

#include "../app_platform.h"
#include "maze_logic.h"

namespace MazeGame {
namespace {

constexpr int ARENA_X = 15;
constexpr int ARENA_Y = 25;
constexpr uint32_t EXIT_COMBO_HOLD_MS = 5000;
constexpr uint32_t RENDER_INTERVAL_MS = 40;
constexpr uint32_t COUNTDOWN_MS = 1800;
constexpr uint16_t COLOR_BACKGROUND = 0x0008;
constexpr uint16_t COLOR_PANEL = 0x10A2;
constexpr uint16_t COLOR_WALL = 0x39C7;
constexpr uint16_t COLOR_WALL_HIGHLIGHT = 0x7BEF;
constexpr uint16_t COLOR_FLOOR = 0x0861;
constexpr uint16_t COLOR_FLOOR_LINE = 0x10A2;
constexpr uint16_t COLOR_CYAN = 0x07FF;
constexpr uint16_t COLOR_ORANGE = 0xFD20;
constexpr uint16_t COLOR_GREEN = 0x07E0;
constexpr uint16_t COLOR_YELLOW = 0xFFE0;
constexpr uint16_t COLOR_RED = 0xF800;
constexpr uint16_t COLOR_WHITE = 0xFFFF;

enum class Screen : uint8_t { Setup, Countdown, Playing, Results };

MazeRunner::GameState game;
MazeRunner::Settings setupSettings;
Screen screen = Screen::Setup;
uint8_t selectedSetting = 0;
uint32_t screenStartedAt = 0;
uint32_t lastRenderAt = 0;
uint32_t lastMenuMoveAt = 0;
uint32_t exitComboStartedAt = 0;
bool exitComboActive = false;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;
uint8_t soundSequenceKind = 0;
uint8_t soundSequenceStep = 0;
uint32_t soundSequenceAt = 0;

bool isPressed(int pin) {
    return digitalRead(pin) == LOW;
}

bool pressedEdge(int pin, bool& previousState) {
    const bool down = isPressed(pin);
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

void playTone(uint16_t frequency, uint16_t duration) {
    if (AppPlatform::isSoundEnabled()) {
        tone(AppPlatform::PIN_BUZZER, frequency, duration);
    }
}

void updateSoundSequence(uint32_t now) {
    if (soundSequenceKind == 0 ||
        static_cast<int32_t>(now - soundSequenceAt) < 0) return;
    if (soundSequenceKind == 1) {
        playTone(960, 100);
        soundSequenceKind = 0;
        soundSequenceStep = 0;
    } else if (soundSequenceStep == 1) {
        playTone(880, 75);
        soundSequenceStep = 2;
        soundSequenceAt = now + 95;
    } else {
        playTone(1240, 170);
        soundSequenceKind = 0;
        soundSequenceStep = 0;
    }
}

uint16_t playerColor(uint8_t player) {
    if (player == 0) return COLOR_CYAN;
    return game.settings.opponent == MazeRunner::Opponent::Cpu
        ? COLOR_GREEN : COLOR_ORANGE;
}

const char* playerName(uint8_t player) {
    if (player == 0) return "P1";
    return game.settings.opponent == MazeRunner::Opponent::Cpu ? "CPU" : "P2";
}

const char* modeName(MazeRunner::Mode mode) {
    return mode == MazeRunner::Mode::TreasureRace ? "TREASURE RACE" : "CAT & MOUSE";
}

const char* settingName(uint8_t setting) {
    static const char* const names[] = {"MODE", "OPPONENT", "CPU SKILL",
                                        "FOG OF WAR", "START MATCH"};
    return names[setting < 5 ? setting : 0];
}

void drawSetup() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 4, COLOR_CYAN);
    tft.setTextColor(COLOR_CYAN);
    tft.setTextSize(2);
    tft.setCursor(14, 10);
    tft.print("MAZE RUNNER");
    tft.setTextColor(COLOR_WHITE);
    tft.setTextSize(1);
    tft.setCursor(184, 18);
    tft.print("RACE / TAG");
    tft.drawFastHLine(12, 38, 296, 0x31A6);

    for (uint8_t row = 0; row < 5; ++row) {
        const int y = 46 + row * 30;
        const bool selected = row == selectedSetting;
        tft.fillRoundRect(14, y, 292, 25, 4, selected ? 0x2125 : COLOR_PANEL);
        tft.drawRoundRect(14, y, 292, 25, 4, selected ? COLOR_YELLOW : 0x31A6);
        tft.setTextColor(selected ? COLOR_YELLOW : 0xBDF7);
        tft.setTextSize(1);
        tft.setCursor(24, y + 9);
        tft.print(settingName(row));
        tft.setTextColor(COLOR_WHITE);
        tft.setCursor(164, y + 9);
        switch (row) {
            case 0:
                tft.print(modeName(setupSettings.mode));
                break;
            case 1:
                tft.print(setupSettings.opponent == MazeRunner::Opponent::Cpu
                              ? "1P VS CPU" : "1P VS 2P");
                break;
            case 2:
                if (setupSettings.difficulty == MazeRunner::Difficulty::Easy) {
                    tft.print("EASY");
                } else if (setupSettings.difficulty == MazeRunner::Difficulty::Hard) {
                    tft.print("HARD");
                } else {
                    tft.print("NORMAL");
                }
                break;
            case 3:
                tft.print(setupSettings.fogOfWar ? "ON" : "OFF");
                break;
            case 4:
                tft.print("FIRST TO 5  /  START");
                break;
        }
    }
    tft.setTextColor(0xBDF7);
    tft.setCursor(16, 211);
    tft.print("UP/DOWN SELECT   LEFT/RIGHT CHANGE   START PLAY");
    AppPlatform::present();
}

void changeSetting(int direction) {
    switch (selectedSetting) {
        case 0:
            setupSettings.mode = setupSettings.mode == MazeRunner::Mode::TreasureRace
                ? MazeRunner::Mode::CatMouse : MazeRunner::Mode::TreasureRace;
            break;
        case 1:
            setupSettings.opponent = setupSettings.opponent == MazeRunner::Opponent::Cpu
                ? MazeRunner::Opponent::LocalPlayer : MazeRunner::Opponent::Cpu;
            break;
        case 2: {
            int value = static_cast<int>(setupSettings.difficulty) + direction;
            if (value < 0) value = 2;
            if (value > 2) value = 0;
            setupSettings.difficulty = static_cast<MazeRunner::Difficulty>(value);
            break;
        }
        case 3:
            setupSettings.fogOfWar = !setupSettings.fogOfWar;
            break;
        default:
            break;
    }
    drawSetup();
}

void drawSetupHelp() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.setTextSize(1);
    tft.setTextColor(0xBDF7);
    tft.setCursor(24, 196);
    if (setupSettings.mode == MazeRunner::Mode::TreasureRace) {
        tft.print("FIRE: COMPASS   COINS +10   TREASURE +100");
    } else {
        tft.print("MOUSE: TRAP   CAT: DASH   TAG +50");
    }
    AppPlatform::present();
}

MazeRunner::Direction convertDirection(TankDirection direction) {
    switch (direction) {
        case TankDirection::Up: return MazeRunner::Direction::Up;
        case TankDirection::Right: return MazeRunner::Direction::Right;
        case TankDirection::Down: return MazeRunner::Direction::Down;
        case TankDirection::Left: return MazeRunner::Direction::Left;
        case TankDirection::None: return MazeRunner::Direction::None;
    }
    return MazeRunner::Direction::None;
}

void drawSetupWithHelp() {
    drawSetup();
    drawSetupHelp();
}

void drawCountdown(uint32_t now) {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.setTextColor(COLOR_CYAN);
    tft.setTextSize(2);
    tft.setCursor(82, 72);
    tft.print(modeName(setupSettings.mode));
    tft.setTextSize(1);
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(88, 112);
    tft.print("GET READY");
    tft.setTextColor(COLOR_YELLOW);
    tft.setTextSize(3);
    tft.setCursor(154, 140);
    const uint32_t elapsed = now - screenStartedAt;
    const uint8_t count = elapsed < 600 ? 3 : (elapsed < 1200 ? 2 : 1);
    tft.print(count);
    AppPlatform::present();
}

void drawWall(Adafruit_GFX& tft, int x, int y) {
    tft.fillRect(x, y, MazeRunner::CELL_PIXELS, MazeRunner::CELL_PIXELS,
                 COLOR_WALL);
    tft.drawFastHLine(x + 1, y + 1, MazeRunner::CELL_PIXELS - 2,
                      COLOR_WALL_HIGHLIGHT);
    tft.drawFastVLine(x + 1, y + 1, MazeRunner::CELL_PIXELS - 2, 0x5AEB);
    tft.drawFastHLine(x + 2, y + MazeRunner::CELL_PIXELS - 2,
                      MazeRunner::CELL_PIXELS - 3, 0x2104);
}

void drawMaze(Adafruit_GFX& tft) {
    tft.fillScreen(COLOR_BACKGROUND);
    for (uint8_t y = 0; y < MazeRunner::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < MazeRunner::GRID_WIDTH; ++x) {
            const int screenX = ARENA_X + x * MazeRunner::CELL_PIXELS;
            const int screenY = ARENA_Y + y * MazeRunner::CELL_PIXELS;
            if (!MazeRunner::visibleToHumans(game, x, y)) {
                tft.fillRect(screenX, screenY, MazeRunner::CELL_PIXELS,
                             MazeRunner::CELL_PIXELS, 0x0000);
                continue;
            }
            if (game.walls[y][x]) {
                drawWall(tft, screenX, screenY);
            } else {
                tft.fillRect(screenX, screenY, MazeRunner::CELL_PIXELS,
                             MazeRunner::CELL_PIXELS, COLOR_FLOOR);
                if ((x + y) & 1u) {
                    tft.drawPixel(screenX + 1, screenY + 1, COLOR_FLOOR_LINE);
                }
            }
        }
    }
}

void drawTreasure(Adafruit_GFX& tft, uint32_t now) {
    if (!MazeRunner::visibleToHumans(game, 14, 10)) return;
    const int cx = ARENA_X + 14 * MazeRunner::CELL_PIXELS + 5;
    const int cy = ARENA_Y + 10 * MazeRunner::CELL_PIXELS + 5;
    const uint16_t color = (now / 180) & 1u ? COLOR_YELLOW : COLOR_WHITE;
    tft.fillRect(cx - 3, cy - 3, 6, 6, color);
    tft.fillRect(cx - 4, cy + 2, 8, 2, COLOR_ORANGE);
    tft.drawFastVLine(cx - 2, cy - 5, 4, COLOR_WHITE);
    tft.drawFastVLine(cx + 2, cy - 5, 4, COLOR_WHITE);
}

void drawItems(Adafruit_GFX& tft) {
    for (uint8_t index = 0; index < game.itemCount; ++index) {
        const MazeRunner::Item& item = game.items[index];
        if (!item.active || !MazeRunner::visibleToHumans(game, item.x, item.y)) continue;
        const int cx = ARENA_X + item.x * MazeRunner::CELL_PIXELS + 5;
        const int cy = ARENA_Y + item.y * MazeRunner::CELL_PIXELS + 5;
        if (item.type == MazeRunner::ItemType::Coin) {
            tft.fillCircle(cx, cy, 3, COLOR_YELLOW);
            tft.drawPixel(cx, cy - 1, COLOR_WHITE);
        } else {
            tft.fillTriangle(cx, cy - 4, cx - 4, cy + 3, cx + 4, cy + 3,
                             COLOR_GREEN);
            tft.drawPixel(cx, cy, COLOR_WHITE);
        }
    }
}

void drawCompass(Adafruit_GFX& tft, uint32_t now) {
    for (uint8_t player = 0; player < MazeRunner::PLAYER_COUNT; ++player) {
        if (static_cast<int32_t>(now - game.compassUntil[player]) >= 0) continue;
        for (uint8_t step = 0; step < game.compassCount[player]; ++step) {
            const uint8_t x = game.compassX[player][step];
            const uint8_t y = game.compassY[player][step];
            if (!MazeRunner::visibleToHumans(game, x, y) || (step & 1u)) continue;
            const int cx = ARENA_X + x * MazeRunner::CELL_PIXELS + 5;
            const int cy = ARENA_Y + y * MazeRunner::CELL_PIXELS + 5;
            tft.fillCircle(cx, cy, 2, COLOR_WHITE);
            tft.drawPixel(cx, cy, COLOR_YELLOW);
        }
    }
}

void drawTrap(Adafruit_GFX& tft) {
    if (!game.trapActive ||
        !MazeRunner::visibleToHumans(game, game.trapX, game.trapY)) return;
    const int x = ARENA_X + game.trapX * MazeRunner::CELL_PIXELS;
    const int y = ARENA_Y + game.trapY * MazeRunner::CELL_PIXELS;
    tft.drawRect(x + 1, y + 1, 8, 8, COLOR_RED);
    tft.drawFastHLine(x + 3, y + 4, 4, COLOR_RED);
    tft.drawFastVLine(x + 4, y + 3, 4, COLOR_RED);
}

void drawPlayer(Adafruit_GFX& tft, uint8_t playerId, uint32_t now) {
    const MazeRunner::Player& player = game.players[playerId];
    const uint8_t cellX = MazeRunner::cellX(player.x);
    const uint8_t cellY = MazeRunner::cellY(player.y);
    if (!MazeRunner::visibleToHumans(game, cellX, cellY)) return;
    const int cx = ARENA_X + player.x / MazeRunner::FIXED_ONE;
    const int cy = ARENA_Y + player.y / MazeRunner::FIXED_ONE;
    const uint16_t color = playerColor(playerId);
    if (game.settings.mode == MazeRunner::Mode::CatMouse) {
        const uint16_t aura = player.isMouse ? COLOR_YELLOW : COLOR_RED;
        tft.drawRoundRect(cx - 5, cy - 5, 10, 10, 3, aura);
        tft.drawRoundRect(cx - 4, cy - 4, 8, 8, 2, aura);
    }
    tft.fillRoundRect(cx - 4, cy - 4, 8, 8, 2, color);
    tft.fillRect(cx - 2, cy - 2, 4, 4, COLOR_WHITE);
    switch (player.direction) {
        case MazeRunner::Direction::Up:
            tft.drawFastVLine(cx, cy - 6, 3, COLOR_WHITE);
            break;
        case MazeRunner::Direction::Right:
            tft.drawFastHLine(cx + 3, cy, 3, COLOR_WHITE);
            break;
        case MazeRunner::Direction::Down:
            tft.drawFastVLine(cx, cy + 3, 3, COLOR_WHITE);
            break;
        case MazeRunner::Direction::Left:
            tft.drawFastHLine(cx - 6, cy, 3, COLOR_WHITE);
            break;
        default:
            break;
    }
    if (static_cast<int32_t>(now - player.dashUntil) < 0) {
        tft.drawCircle(cx, cy, 7, COLOR_WHITE);
    }
}

void drawHud(Adafruit_GFX& tft, uint32_t now) {
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 20, ILI9341_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(playerColor(0));
    tft.setCursor(4, 6);
    tft.print("P1 ");
    if (game.settings.mode == MazeRunner::Mode::CatMouse) {
        tft.print(game.players[0].isMouse ? "M " : "C ");
    }
    tft.print(game.players[0].score);
    tft.setTextColor(COLOR_YELLOW);
    if (game.settings.mode == MazeRunner::Mode::TreasureRace &&
        static_cast<int32_t>(now - game.players[0].abilityReadyAt) >= 0) {
        tft.fillCircle(71, 10, 3, COLOR_YELLOW);
    }

    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(124, 1);
    tft.print(game.settings.mode == MazeRunner::Mode::TreasureRace ? "RACE " : "TAG ");
    tft.print(static_cast<uint8_t>(game.players[0].wins +
                                   game.players[1].wins + 1));
    tft.setCursor(143, 10);
    if (game.settings.mode == MazeRunner::Mode::CatMouse) {
        const uint16_t seconds = MazeRunner::remainingSeconds(game, now);
        tft.print(seconds / 60);
        tft.print(":");
        if (seconds % 60 < 10) tft.print("0");
        tft.print(seconds % 60);
    } else {
        const uint32_t seconds = (now - game.startedAt) / 1000;
        tft.print(seconds / 60);
        tft.print(":");
        if (seconds % 60 < 10) tft.print("0");
        tft.print(seconds % 60);
    }

    tft.setTextColor(playerColor(1));
    tft.setCursor(246, 6);
    tft.print(playerName(1));
    if (game.settings.mode == MazeRunner::Mode::CatMouse) {
        tft.print(game.players[1].isMouse ? " M " : " C ");
    } else {
        tft.print(" ");
    }
    tft.print(game.players[1].score);
    AppPlatform::present();
}

void drawPlaying(uint32_t now) {
    Adafruit_GFX& tft = AppPlatform::display();
    drawMaze(tft);
    drawItems(tft);
    drawTreasure(tft, now);
    drawCompass(tft, now);
    drawTrap(tft);
    drawPlayer(tft, 0, now);
    drawPlayer(tft, 1, now);
    drawHud(tft, now);
}

bool seriesComplete() {
    return game.players[0].wins >= MazeRunner::SERIES_WINS ||
           game.players[1].wins >= MazeRunner::SERIES_WINS;
}

void drawResults() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 4, COLOR_CYAN);
    tft.setTextColor(COLOR_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(94, 15);
    tft.print(seriesComplete() ? "SERIES OVER" : "ROUND OVER");
    tft.setTextSize(1);
    for (uint8_t player = 0; player < MazeRunner::PLAYER_COUNT; ++player) {
        const int x = 20 + player * 144;
        const int y = 58;
        const bool winner = game.winner == static_cast<int8_t>(player);
        tft.fillRoundRect(x, y, 132, 112, 6, winner ? 0x2120 : COLOR_PANEL);
        tft.drawRoundRect(x, y, 132, 112, 6,
                          winner ? COLOR_YELLOW : playerColor(player));
        tft.setTextColor(playerColor(player));
        tft.setCursor(x + 12, y + 13);
        tft.print(playerName(player));
        tft.setTextColor(COLOR_WHITE);
        tft.setCursor(x + 12, y + 38);
        tft.print("SCORE: ");
        tft.print(game.players[player].score);
        tft.setCursor(x + 12, y + 58);
        tft.print("WINS: ");
        tft.print(game.players[player].wins);
        tft.setCursor(x + 12, y + 84);
        if (winner) {
            tft.setTextColor(COLOR_GREEN);
            tft.print("WINNER");
        } else if (game.winner < 0) {
            tft.setTextColor(COLOR_YELLOW);
            tft.print("DRAW");
        } else {
            tft.setTextColor(COLOR_RED);
            tft.print("RUNNER-UP");
        }
    }
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(28, 197);
    tft.print("START: NEXT ROUND   FIRE 1: SETUP   FIRE 2: EXIT");
    AppPlatform::present();
}

void startRound(uint32_t now, bool newSeries) {
    if (newSeries) {
        MazeRunner::beginMatch(game, setupSettings, micros() ^ now, now);
    } else {
        MazeRunner::beginNextRound(game, micros() ^ now, now);
    }
    screen = Screen::Playing;
    lastRenderAt = 0;
    playTone(680, 75);
    drawPlaying(now);
}

void playGameSounds(uint32_t now, uint8_t events) {
    if (events & MazeRunner::EventRoundEnd) {
        if (game.winner < 0) {
            playTone(360, 250);
            soundSequenceKind = 0;
            soundSequenceStep = 0;
        } else {
            playTone(660, 75);
            soundSequenceKind = 2;
            soundSequenceStep = 1;
            soundSequenceAt = now + 95;
        }
    } else if (events & MazeRunner::EventTag) {
        playTone(400, 55);
        soundSequenceKind = 1;
        soundSequenceStep = 1;
        soundSequenceAt = now + 75;
    } else if (events & MazeRunner::EventCoin) {
        playTone(1320, 50);
    } else if (events & MazeRunner::EventBoost) {
        playTone(880, 90);
    } else if (events & MazeRunner::EventCompass) {
        playTone(1040, 80);
    } else if (events & MazeRunner::EventDash) {
        playTone(1480, 60);
    } else if (events & MazeRunner::EventTrap) {
        playTone(320, 100);
    }
}

void handleSetup(uint32_t now, TankDirection direction, bool startPressed,
                 bool firePressed) {
    if (direction != TankDirection::None && now - lastMenuMoveAt >= 170) {
        if (direction == TankDirection::Up) {
            selectedSetting = static_cast<uint8_t>((selectedSetting + 4) % 5);
            drawSetupWithHelp();
        } else if (direction == TankDirection::Down) {
            selectedSetting = static_cast<uint8_t>((selectedSetting + 1) % 5);
            drawSetupWithHelp();
        } else if (direction == TankDirection::Left) {
            changeSetting(-1);
            drawSetupHelp();
        } else if (direction == TankDirection::Right) {
            changeSetting(1);
            drawSetupHelp();
        }
        lastMenuMoveAt = now;
    }
    if (startPressed || firePressed) {
        screen = Screen::Countdown;
        screenStartedAt = now;
        drawCountdown(now);
        playTone(620, 75);
    }
}

void handleGame(uint32_t now, bool fire1Pressed, bool fire2Pressed) {
    MazeRunner::Input inputs[MazeRunner::PLAYER_COUNT] = {};
    inputs[0].direction = convertDirection(AppPlatform::readDirection(0));
    inputs[0].actionPressed = fire1Pressed;
    if (game.settings.opponent == MazeRunner::Opponent::LocalPlayer) {
        inputs[1].direction = convertDirection(AppPlatform::readDirection(1));
        inputs[1].actionPressed = fire2Pressed;
    }
    MazeRunner::updateGame(game, inputs, now);
    playGameSounds(now, game.events);
    if (game.matchEnded) {
        screen = Screen::Results;
        drawResults();
    } else if (now - lastRenderAt >= RENDER_INTERVAL_MS) {
        lastRenderAt = now;
        drawPlaying(now);
    }
}

}  // namespace

void begin() {
    setupSettings = MazeRunner::Settings{};
    selectedSetting = 0;
    screen = Screen::Setup;
    exitComboStartedAt = 0;
    exitComboActive = false;
    previousStart = isPressed(AppPlatform::PIN_START);
    previousFire1 = isPressed(AppPlatform::PIN_FIRE1);
    previousFire2 = isPressed(AppPlatform::PIN_FIRE2);
    soundSequenceKind = 0;
    soundSequenceStep = 0;
    lastMenuMoveAt = millis();
    drawSetupWithHelp();
}

bool update() {
    const uint32_t now = millis();
    updateSoundSequence(now);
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
        handleSetup(now, AppPlatform::readDirection(0), startPressed,
                    fire1Pressed && !startDown);
        return false;
    }
    if (screen == Screen::Countdown) {
        if (now - screenStartedAt >= COUNTDOWN_MS) {
            startRound(now, true);
        } else if (now - lastRenderAt >= 250) {
            lastRenderAt = now;
            drawCountdown(now);
        }
        return false;
    }
    if (screen == Screen::Playing) {
        handleGame(now, fire1Pressed && !startDown && !exitComboDown,
                   fire2Pressed && !startDown && !exitComboDown);
        return false;
    }
    if (screen == Screen::Results) {
        if (fire1Pressed && !startDown) {
            setupSettings = game.settings;
            selectedSetting = 0;
            screen = Screen::Setup;
            drawSetupWithHelp();
        } else if (fire2Pressed && !startDown) {
            return true;
        } else if (startPressed) {
            if (seriesComplete()) {
                startRound(now, true);
            } else {
                startRound(now, false);
            }
        }
    }
    return false;
}

}  // namespace MazeGame