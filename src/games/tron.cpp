#include "tron.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>

#include "../app_platform.h"
#include "tron_logic.h"

namespace TronGame {
namespace {

using AppPlatform::SCREEN_HEIGHT;
using AppPlatform::SCREEN_WIDTH;

constexpr int ARENA_X = 10;
constexpr int ARENA_Y = 20;
constexpr int CELL_SIZE = 4;
constexpr uint32_t EXIT_COMBO_HOLD_MS = 5000;
constexpr uint32_t RENDER_INTERVAL_MS = 70;
constexpr uint32_t COUNTDOWN_DURATION_MS = 3700;
constexpr uint32_t CRASH_SCREEN_MS = 650;
constexpr uint32_t ACTION_TAP_MAX_MS = 180;

constexpr uint16_t COLOR_BACKGROUND = 0x0008;
constexpr uint16_t COLOR_GRID = 0x0842;
constexpr uint16_t COLOR_PANEL = 0x10A2;
constexpr uint16_t COLOR_PANEL_BORDER = 0x31A6;
constexpr uint16_t COLOR_CYAN = 0x07FF;
constexpr uint16_t COLOR_ORANGE = 0xFD20;
constexpr uint16_t COLOR_GREEN = 0x07E0;
constexpr uint16_t COLOR_MAGENTA = 0xF81F;
constexpr uint16_t COLOR_YELLOW = 0xFFE0;
constexpr uint16_t COLOR_WHITE = 0xFFFF;
constexpr uint16_t COLOR_RED = 0xF800;

enum class Screen : uint8_t {
    Setup,
    Countdown,
    Playing,
    Crash,
    Results
};

Tron::GameState game;
Tron::Settings setupSettings;
Screen screen = Screen::Setup;
uint8_t selectedSetting = 0;
uint32_t screenStartedAt = 0;
uint32_t lastRenderAt = 0;
uint32_t lastMenuMoveAt = 0;
uint32_t exitComboStartedAt = 0;
uint32_t lastEngineToneAt = 0;
uint8_t shownCountdown = 255;
int sparkX = -1;
int sparkY = 0;
uint16_t sparkColor = COLOR_CYAN;
bool wasBoosting[2] = {false, false};
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;
bool exitComboActive = false;
uint32_t actionPressedAt[2] = {0, 0};
bool actionButtonActive[2] = {false, false};

uint16_t playerColor(uint8_t playerId) {
    if (playerId == 0) {
        return COLOR_CYAN;
    }
    if (game.settings.humans == 2 && playerId == 1) {
        return COLOR_ORANGE;
    }
    return playerId == game.settings.humans ? COLOR_GREEN : COLOR_MAGENTA;
}

const char* playerName(uint8_t playerId) {
    if (playerId == 0) {
        return "P1";
    }
    if (game.settings.humans == 2 && playerId == 1) {
        return "P2";
    }
    return playerId == game.settings.humans ? "BOT 1" : "BOT 2";
}

bool pressedEdge(int pin, bool& previousState) {
    const bool down = digitalRead(pin) == LOW;
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

bool isPressed(int pin) {
    return digitalRead(pin) == LOW;
}

void playTone(uint16_t frequency, uint16_t duration) {
    if (AppPlatform::isSoundEnabled()) {
        tone(AppPlatform::PIN_BUZZER, frequency, duration);
    }
}

Tron::Direction convertDirection(TankDirection direction) {
    switch (direction) {
        case TankDirection::Up: return Tron::Direction::Up;
        case TankDirection::Right: return Tron::Direction::Right;
        case TankDirection::Down: return Tron::Direction::Down;
        case TankDirection::Left: return Tron::Direction::Left;
        case TankDirection::None: return Tron::Direction::None;
    }
    return Tron::Direction::None;
}

void drawSetup() {
    Adafruit_GFX& tft = AppPlatform::display();
    static const char* labels[] = {
        "MODE", "HUMAN PLAYERS", "BOTS", "SPEED", "POWER-UPS", "SERIES"};
    const char* values[] = {
        setupSettings.mode == Tron::Mode::Classic ? "CLASSIC" :
            (setupSettings.mode == Tron::Mode::Obstacles ? "OBSTACLES" : "SHRINK"),
        setupSettings.humans == 1 ? "1 PLAYER" : "2 PLAYERS",
        setupSettings.bots == 0 ? "0 BOTS" :
            (setupSettings.bots == 1 ? "1 BOT" : "2 BOTS"),
        setupSettings.speedLevel == 0 ? "SLOW" :
            (setupSettings.speedLevel == 1 ? "NORMAL" : "FAST"),
        setupSettings.powerUps ? "ON" : "OFF",
        setupSettings.winsToMatch == 5 ? "FIRST TO 5" : "FIRST TO 10"};

    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, SCREEN_WIDTH, 3, COLOR_CYAN);
    tft.setTextColor(COLOR_CYAN);
    tft.setTextSize(2);
    tft.setCursor(14, 8);
    tft.print("TRON / LIGHT CYCLES");
    tft.setTextColor(0xBDF7);
    tft.setTextSize(1);
    tft.setCursor(15, 31);
    tft.print("RACE THROUGH YOUR OWN NEON TRAILS");
    tft.drawFastHLine(12, 45, 296, COLOR_PANEL_BORDER);

    const int firstY = 52;
    const int rowHeight = 23;
    const int rowGap = 3;
    for (uint8_t row = 0; row < 6; ++row) {
        const int y = firstY + row * (rowHeight + rowGap);
        const bool selected = row == selectedSetting;
        const uint16_t background = selected ? COLOR_CYAN : COLOR_PANEL;
        const uint16_t foreground = selected ? 0x0000 : 0xBDF7;
        tft.fillRoundRect(14, y, 292, rowHeight, 4, background);
        tft.drawRoundRect(14, y, 292, rowHeight, 4,
                          selected ? COLOR_WHITE : COLOR_PANEL_BORDER);
        tft.setTextColor(foreground);
        tft.setTextSize(1);
        tft.setCursor(24, y + 8);
        tft.print(labels[row]);
        tft.setCursor(182, y + 8);
        tft.print(values[row]);
        if (row == 2 && setupSettings.humans == 1) {
            tft.setCursor(260, y + 8);
            tft.print("2-4 TOTAL");
        }
    }

    tft.setTextColor(COLOR_WHITE);
    tft.setTextSize(1);
    tft.setCursor(26, 226);
    tft.print("UP/DOWN SELECT   LEFT/RIGHT CHANGE   START PLAY");
    AppPlatform::present();
}

void changeSetting(int8_t delta) {
    switch (selectedSetting) {
        case 0: {
            const uint8_t mode = static_cast<uint8_t>(setupSettings.mode);
            setupSettings.mode = static_cast<Tron::Mode>((mode + 3 + delta) % 3);
            break;
        }
        case 1:
            setupSettings.humans = setupSettings.humans == 1 ? 2 : 1;
            setupSettings.bots = Tron::normalizeBotCount(
                setupSettings.humans, setupSettings.bots);
            break;
        case 2:
            setupSettings.bots = Tron::adjustBotCount(
                setupSettings.humans, setupSettings.bots, delta);
            break;
        case 3: {
            int speed = static_cast<int>(setupSettings.speedLevel) + delta;
            if (speed < 0) speed = 2;
            if (speed > 2) speed = 0;
            setupSettings.speedLevel = static_cast<uint8_t>(speed);
            break;
        }
        case 4:
            setupSettings.powerUps = !setupSettings.powerUps;
            break;
        case 5:
            setupSettings.winsToMatch = setupSettings.winsToMatch == 5 ? 10 : 5;
            break;
        default:
            break;
    }
    Tron::normalizeSettings(setupSettings);
    drawSetup();
}

void drawHud(Adafruit_GFX& tft) {
    tft.fillRect(0, 0, SCREEN_WIDTH, ARENA_Y, 0x0000);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_CYAN);
    tft.setCursor(10, 2);
    tft.print("P1:");
    tft.print(game.players[0].wins);
    tft.drawRect(34, 4, 42, 6, COLOR_CYAN);
    tft.fillRect(35, 5, game.players[0].energy * 40 / 100, 4, COLOR_CYAN);

    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(137, 2);
    tft.print("ROUND ");
    tft.print(game.roundNumber);

    tft.setTextColor(playerColor(1));
    tft.setCursor(234, 2);
    tft.print(game.settings.humans == 2 ? "P2:" : "BOT:");
    tft.print(game.players[1].wins);
    tft.drawRect(276, 4, 34, 6, playerColor(1));
    tft.fillRect(277, 5, game.players[1].energy * 32 / 100, 4, playerColor(1));
}

void drawTrailCell(Adafruit_GFX& tft, uint8_t x, uint8_t y, uint8_t cell) {
    const int px = ARENA_X + x * CELL_SIZE;
    const int py = ARENA_Y + y * CELL_SIZE;
    if (cell == Tron::CELL_OBSTACLE) {
        tft.fillRect(px, py, CELL_SIZE, CELL_SIZE, 0x2110);
        tft.fillRect(px + 1, py + 1, 2, 2, COLOR_CYAN);
        return;
    }
    const uint16_t color = playerColor(cell - 1);
    tft.fillRect(px, py, CELL_SIZE, CELL_SIZE, color);
    tft.fillRect(px + 1, py + 1, 2, 2, COLOR_WHITE);
}

void drawBike(Adafruit_GFX& tft, const Tron::Player& player, uint8_t id) {
    if (!player.alive) {
        return;
    }
    const int cx = ARENA_X + player.x * CELL_SIZE + CELL_SIZE / 2;
    const int cy = ARENA_Y + player.y * CELL_SIZE + CELL_SIZE / 2;
    const uint16_t color = playerColor(id);
    int x;
    int y;
    if (player.direction == Tron::Direction::Up ||
        player.direction == Tron::Direction::Down) {
        x = cx - 3;
        y = cy - 4;
        tft.fillRoundRect(x, y, 6, 8, 2, color);
        tft.fillRect(cx - 1, cy - 2, 2, 4, COLOR_WHITE);
        tft.drawFastVLine(cx, player.direction == Tron::Direction::Up ? y - 2 : y + 8,
                          2, COLOR_WHITE);
    } else {
        x = cx - 4;
        y = cy - 3;
        tft.fillRoundRect(x, y, 8, 6, 2, color);
        tft.fillRect(cx - 2, cy - 1, 4, 2, COLOR_WHITE);
        tft.drawFastHLine(player.direction == Tron::Direction::Left ? x - 2 : x + 8,
                          cy, 2, COLOR_WHITE);
    }
}

void drawPowerUp(Adafruit_GFX& tft, const Tron::PowerUp& powerUp) {
    if (!powerUp.active) {
        return;
    }
    const int cx = ARENA_X + powerUp.x * CELL_SIZE + 2;
    const int cy = ARENA_Y + powerUp.y * CELL_SIZE + 2;
    if (powerUp.type == Tron::PowerUpType::Energy) {
        tft.fillTriangle(cx, cy - 4, cx + 4, cy, cx, cy + 4, COLOR_YELLOW);
        tft.fillTriangle(cx, cy - 4, cx - 4, cy, cx, cy + 4, COLOR_YELLOW);
    } else if (powerUp.type == Tron::PowerUpType::Phase) {
        tft.fillTriangle(cx - 4, cy - 2, cx + 4, cy, cx - 4, cy + 2,
                         COLOR_WHITE);
        tft.drawFastVLine(cx - 4, cy - 3, 6, COLOR_CYAN);
    } else if (powerUp.type == Tron::PowerUpType::Eraser) {
        tft.drawLine(cx - 3, cy - 3, cx + 3, cy + 3, COLOR_RED);
        tft.drawLine(cx + 3, cy - 3, cx - 3, cy + 3, COLOR_RED);
        tft.drawPixel(cx, cy, COLOR_WHITE);
    }
}

void drawSparkEffect(Adafruit_GFX& tft, uint32_t now) {
    if (sparkX < 0 || now - screenStartedAt >= 500) {
        return;
    }
    static const int8_t rayX[] = {
        -1, 0, 1, 1, 1, 0, -1, -1, -2, 0, 2, 2, 2, 0, -2, -2};
    static const int8_t rayY[] = {
        -1, -1, -1, 0, 1, 1, 1, 0, -1, -2, -1, 0, 1, 2, 1, 0};
    const int distance = 1 + (now - screenStartedAt) / 75;
    for (uint8_t index = 0; index < 16; ++index) {
        const int x = sparkX + rayX[index] * distance;
        const int y = sparkY + rayY[index] * distance;
        if (x >= 0 && y >= ARENA_Y && x < SCREEN_WIDTH && y < SCREEN_HEIGHT) {
            tft.drawPixel(x, y, index & 1 ? COLOR_WHITE : sparkColor);
        }
    }
}

void drawArena(uint32_t now, bool sparks) {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    drawHud(tft);
    tft.fillRect(ARENA_X, ARENA_Y, 300, 220, COLOR_BACKGROUND);
    for (int x = ARENA_X; x <= ARENA_X + 300; x += CELL_SIZE) {
        tft.drawFastVLine(x, ARENA_Y, 220, COLOR_GRID);
    }
    for (int y = ARENA_Y; y <= ARENA_Y + 220; y += CELL_SIZE) {
        tft.drawFastHLine(ARENA_X, y, 300, COLOR_GRID);
    }
    tft.drawRect(ARENA_X - 1, ARENA_Y - 1, 302, 222, COLOR_CYAN);

    for (uint8_t y = 0; y < Tron::GRID_HEIGHT; ++y) {
        for (uint8_t x = 0; x < Tron::GRID_WIDTH; ++x) {
            const uint8_t cell = game.cells[Tron::cellIndex(x, y)];
            if (cell != 0) {
                drawTrailCell(tft, x, y, cell);
            }
        }
    }
    for (uint8_t index = 0; index < Tron::MAX_POWER_UPS; ++index) {
        drawPowerUp(tft, game.powerUps[index]);
    }
    for (uint8_t id = 0; id < game.playerCount; ++id) {
        drawBike(tft, game.players[id], id);
    }
    if (sparks) {
        drawSparkEffect(tft, now);
    }
    AppPlatform::present();
}

void drawCountdown(uint8_t count, uint32_t now) {
    drawArena(now, false);
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillRoundRect(115, 93, 90, 58, 8, 0x0000);
    tft.drawRoundRect(115, 93, 90, 58, 8, COLOR_CYAN);
    tft.setTextColor(COLOR_WHITE);
    if (count == 0) {
        tft.setTextSize(3);
        tft.setCursor(133, 111);
        tft.print("GO!");
        playTone(1250, 220);
    } else {
        tft.setTextSize(4);
        tft.setCursor(151, 103);
        tft.print(count);
        playTone(count == 1 ? 880 : (count == 2 ? 740 : 620), 150);
    }
    AppPlatform::present();
}

void startCountdown(uint32_t now) {
    screen = Screen::Countdown;
    screenStartedAt = now;
    lastRenderAt = 0;
    shownCountdown = 255;
}

uint8_t activePowerUpCount() {
    uint8_t count = 0;
    for (uint8_t index = 0; index < Tron::MAX_POWER_UPS; ++index) {
        count += game.powerUps[index].active;
    }
    return count;
}

bool updateActionButton(uint8_t playerId, bool pressed, bool down,
                        uint32_t now) {
    if (pressed) {
        actionPressedAt[playerId] = now;
        actionButtonActive[playerId] = true;
    }
    if (!down && actionButtonActive[playerId]) {
        const uint32_t heldFor = now - actionPressedAt[playerId];
        actionButtonActive[playerId] = false;
        return screen == Screen::Playing && heldFor < ACTION_TAP_MAX_MS;
    }
    return false;
}

void drawResults() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, SCREEN_WIDTH, 3, COLOR_CYAN);
    tft.setTextColor(COLOR_CYAN);
    tft.setTextSize(2);
    tft.setCursor(14, 9);
    tft.print("ROUND RESULTS");

    bool seriesOver = false;
    int8_t seriesWinner = -1;
    for (uint8_t id = 0; id < game.playerCount; ++id) {
        if (game.players[id].wins >= game.settings.winsToMatch) {
            seriesOver = true;
            seriesWinner = static_cast<int8_t>(id);
        }
    }
    tft.setTextSize(1);
    tft.setTextColor(seriesOver ? COLOR_YELLOW : COLOR_WHITE);
    tft.setCursor(15, 34);
    if (seriesOver) {
        tft.print("SERIES WINNER: ");
        tft.print(playerName(seriesWinner));
    } else if (game.roundWinner >= 0) {
        tft.print("ROUND WINNER: ");
        tft.print(playerName(game.roundWinner));
    } else {
        tft.print("ROUND DRAW");
    }

    for (uint8_t id = 0; id < game.playerCount; ++id) {
        const int column = id & 1;
        const int row = id / 2;
        const int x = 12 + column * 150;
        const int y = 55 + row * 48;
        const bool roundWinner = game.roundWinner == id;
        tft.fillRoundRect(x, y, 142, 40, 5,
                          roundWinner ? 0x2100 : COLOR_PANEL);
        tft.drawRoundRect(x, y, 142, 40, 5,
                          roundWinner ? COLOR_YELLOW : playerColor(id));
        tft.setTextColor(playerColor(id));
        tft.setTextSize(1);
        tft.setCursor(x + 9, y + 8);
        tft.print(playerName(id));
        tft.setTextColor(COLOR_WHITE);
        tft.setCursor(x + 59, y + 8);
        tft.print("WINS: ");
        tft.print(game.players[id].wins);
        if (roundWinner) {
            tft.setTextColor(COLOR_YELLOW);
            tft.setCursor(x + 9, y + 24);
            tft.print("ROUND WINNER");
        }
    }
    tft.setTextColor(COLOR_WHITE);
    tft.setTextSize(1);
    tft.setCursor(18, 220);
    if (seriesOver) {
        tft.print("START: GAME LIBRARY   FIRE 1: SETUP   FIRE 2: EXIT");
    } else {
        tft.print("START: NEXT ROUND   FIRE 1: SETUP   FIRE 2: EXIT");
    }
    AppPlatform::present();
}

void beginNewMatch(uint32_t now) {
    Tron::normalizeSettings(setupSettings);
    Tron::beginMatch(game, setupSettings, micros() ^ now, now);
    startCountdown(now);
    drawCountdown(3, now);
    shownCountdown = 0;
}

void beginNextRound(uint32_t now) {
    Tron::startRound(game, now);
    startCountdown(now);
    drawCountdown(3, now);
    shownCountdown = 0;
}

bool updateCountdown(uint32_t now) {
    const uint32_t elapsed = now - screenStartedAt;
    if (elapsed >= COUNTDOWN_DURATION_MS) {
        Tron::beginRound(game, now);
        screen = Screen::Playing;
        lastRenderAt = 0;
        playTone(1100, 100);
        return false;
    }
    const uint8_t stage = static_cast<uint8_t>(elapsed / 1000);
    if (stage != shownCountdown) {
        shownCountdown = stage;
        drawCountdown(stage < 3 ? 3 - stage : 0, now);
    }
    return false;
}

void startCrashEffect(uint8_t playerId, uint32_t now) {
    const Tron::Player& player = game.players[playerId];
    sparkX = ARENA_X + player.x * CELL_SIZE + 2;
    sparkY = ARENA_Y + player.y * CELL_SIZE + 2;
    sparkColor = playerColor(playerId);
    screenStartedAt = now;
    playTone(95, 220);
}

void handlePlaying(uint32_t now, bool fire1Short, bool fire2Short) {
    Tron::Input inputs[Tron::MAX_PLAYERS] = {};
    const uint8_t humanCount = game.settings.humans;
    if (humanCount > 0) {
        inputs[0].direction = convertDirection(AppPlatform::readDirection(0));
        inputs[0].actionDown = isPressed(AppPlatform::PIN_FIRE1) &&
                               actionButtonActive[0] &&
                               now - actionPressedAt[0] >= ACTION_TAP_MAX_MS &&
                               !isPressed(AppPlatform::PIN_START);
        inputs[0].actionPressed = fire1Short;
    }
    if (humanCount > 1) {
        inputs[1].direction = convertDirection(AppPlatform::readDirection(1));
        inputs[1].actionDown = isPressed(AppPlatform::PIN_FIRE2) &&
                               actionButtonActive[1] &&
                               now - actionPressedAt[1] >= ACTION_TAP_MAX_MS &&
                               !isPressed(AppPlatform::PIN_START);
        inputs[1].actionPressed = fire2Short;
    }

    bool boosting[2] = {inputs[0].actionDown, inputs[1].actionDown};
    for (uint8_t human = 0; human < humanCount; ++human) {
        if (boosting[human] && !wasBoosting[human]) {
            playTone(360, 60);
        }
        wasBoosting[human] = boosting[human];
    }
    if ((boosting[0] || boosting[1]) && now - lastEngineToneAt >= 400) {
        playTone(190, 75);
        lastEngineToneAt = now;
    }

    const uint8_t powerUpsBefore = activePowerUpCount();
    bool aliveBefore[Tron::MAX_PLAYERS] = {};
    for (uint8_t id = 0; id < game.playerCount; ++id) {
        aliveBefore[id] = game.players[id].alive;
    }
    Tron::updateGame(game, inputs, now);
    if (activePowerUpCount() < powerUpsBefore) {
        playTone(1150, 90);
    }
    for (uint8_t id = 0; id < game.playerCount; ++id) {
        if (aliveBefore[id] && !game.players[id].alive) {
            startCrashEffect(id, now);
            break;
        }
    }
    if (game.roundFinished) {
        screen = Screen::Crash;
        screenStartedAt = now;
        drawArena(now, true);
        return;
    }
    if (now - lastRenderAt >= RENDER_INTERVAL_MS) {
        drawArena(now, true);
        lastRenderAt = now;
    }
}

}  // namespace

void begin() {
    setupSettings = Tron::Settings{};
    selectedSetting = 0;
    screen = Screen::Setup;
    exitComboStartedAt = 0;
    exitComboActive = false;
    lastEngineToneAt = 0;
    actionButtonActive[0] = actionButtonActive[1] = false;
    wasBoosting[0] = wasBoosting[1] = false;
    previousStart = isPressed(AppPlatform::PIN_START);
    previousFire1 = isPressed(AppPlatform::PIN_FIRE1);
    previousFire2 = isPressed(AppPlatform::PIN_FIRE2);
    drawSetup();
}

bool update() {
    const uint32_t now = millis();
    const bool startPressed = pressedEdge(AppPlatform::PIN_START, previousStart);
    const bool fire1 = pressedEdge(AppPlatform::PIN_FIRE1, previousFire1);
    const bool fire2 = pressedEdge(AppPlatform::PIN_FIRE2, previousFire2);
    const bool startDown = isPressed(AppPlatform::PIN_START);
    const bool fire1Down = isPressed(AppPlatform::PIN_FIRE1);
    const bool fire2Down = isPressed(AppPlatform::PIN_FIRE2);
    const bool fire1Short = updateActionButton(0, fire1, fire1Down, now);
    const bool fire2Short = updateActionButton(1, fire2, fire2Down, now);
    if (startDown && (fire1Down || fire2Down)) {
        if (!exitComboActive) {
            exitComboStartedAt = now;
            exitComboActive = true;
        } else if (now - exitComboStartedAt >= EXIT_COMBO_HOLD_MS) {
            noTone(AppPlatform::PIN_BUZZER);
            digitalWrite(AppPlatform::PIN_BUZZER, LOW);
            return true;
        }
    } else {
        exitComboStartedAt = 0;
        exitComboActive = false;
    }
    if (!AppPlatform::controlsReady()) {
        return false;
    }

    if (screen == Screen::Setup) {
        const TankDirection direction = AppPlatform::readDirection(0);
        if (direction != TankDirection::None && now - lastMenuMoveAt >= 180) {
            if (direction == TankDirection::Up) {
                selectedSetting = (selectedSetting + 5) % 6;
                drawSetup();
            } else if (direction == TankDirection::Down) {
                selectedSetting = (selectedSetting + 1) % 6;
                drawSetup();
            } else if (direction == TankDirection::Left) {
                changeSetting(-1);
            } else if (direction == TankDirection::Right) {
                changeSetting(1);
            }
            lastMenuMoveAt = now;
        }
        if (startPressed) {
            beginNewMatch(now);
        }
        return false;
    }

    if (screen == Screen::Countdown) {
        updateCountdown(now);
        return false;
    }

    if (screen == Screen::Playing) {
        handlePlaying(now, fire1Short, fire2Short);
        return false;
    }

    if (screen == Screen::Crash) {
        Tron::Input inputs[Tron::MAX_PLAYERS] = {};
        Tron::updateGame(game, inputs, now);
        if (now - screenStartedAt >= CRASH_SCREEN_MS) {
            screen = Screen::Results;
            drawResults();
        } else if (now - lastRenderAt >= RENDER_INTERVAL_MS) {
            drawArena(now, true);
            lastRenderAt = now;
        }
        return false;
    }

    if (screen == Screen::Results) {
        if (fire1) {
            setupSettings = game.settings;
            selectedSetting = 0;
            screen = Screen::Setup;
            drawSetup();
        } else if (fire2) {
            return true;
        } else if (startPressed) {
            bool seriesOver = false;
            for (uint8_t id = 0; id < game.playerCount; ++id) {
                seriesOver = seriesOver ||
                    game.players[id].wins >= game.settings.winsToMatch;
            }
            if (seriesOver) {
                return true;
            }
            beginNextRound(now);
        }
    }
    return false;
}

}  // namespace TronGame