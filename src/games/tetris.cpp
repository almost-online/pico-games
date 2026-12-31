#include "tetris.h"

#include <Adafruit_GFX.h>
#include <Arduino.h>

#include "../app_platform.h"
#include "tetris_logic.h"

namespace TetrisGame {
namespace {

constexpr int BOARD_PIXEL_SIZE = 11;
constexpr int BOARD_ORIGIN_Y = 12;
constexpr int PLAYER_ONE_X = 8;
constexpr int PLAYER_TWO_X = 202;
constexpr int HUD_X = 118;
constexpr int HUD_WIDTH = 84;
constexpr uint32_t EXIT_COMBO_HOLD_MS = 5000;
constexpr uint32_t RENDER_INTERVAL_MS = 70;
constexpr uint16_t COLOR_BACKGROUND = 0x0008;
constexpr uint16_t COLOR_BOARD = 0x0841;
constexpr uint16_t COLOR_GRID = 0x18C3;
constexpr uint16_t COLOR_WHITE = 0xFFFF;
constexpr uint16_t COLOR_DIM = 0x9CF3;
constexpr uint16_t COLOR_CYAN = 0x07FF;
constexpr uint16_t COLOR_YELLOW = 0xFFE0;
constexpr uint16_t COLOR_PURPLE = 0xA01F;
constexpr uint16_t COLOR_GREEN = 0x07E0;
constexpr uint16_t COLOR_RED = 0xF800;
constexpr uint16_t COLOR_BLUE = 0x249F;
constexpr uint16_t COLOR_ORANGE = 0xFD20;
constexpr uint16_t COLOR_GARBAGE = 0x8410;

enum class Screen : uint8_t { Setup, Playing, Results };

Tetris::GameState game;
Tetris::Settings setupSettings;
Screen screen = Screen::Setup;
uint8_t selectedSetting = 0;
uint8_t selectedResultAction = 0;
uint32_t lastMenuMoveAt = 0;
uint32_t lastRenderAt = 0;
uint32_t exitComboStartedAt = 0;
bool exitComboActive = false;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;
uint32_t shownLines[Tetris::PLAYER_COUNT] = {};
uint32_t shownPieces[Tetris::PLAYER_COUNT] = {};
uint16_t shownGarbageReceived[Tetris::PLAYER_COUNT] = {};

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

void drawNumber(Adafruit_GFX& tft, uint32_t value) {
    tft.print(static_cast<unsigned long>(value));
}

uint16_t pieceColor(uint8_t type) {
    static const uint16_t colors[8] = {
        COLOR_CYAN, COLOR_YELLOW, COLOR_PURPLE, COLOR_GREEN,
        COLOR_RED, COLOR_BLUE, COLOR_ORANGE, COLOR_GARBAGE};
    return colors[type < 8 ? type : 0];
}

uint16_t pieceHighlight(uint8_t type) {
    static const uint16_t colors[8] = {
        0xBFFF, 0xFFFF, 0xD85F, 0xBFEF, 0xFECF, 0x9D7F, 0xFEAF, 0xBDF7};
    return colors[type < 8 ? type : 0];
}

uint16_t pieceShadow(uint8_t type) {
    static const uint16_t colors[8] = {
        0x02D0, 0xA500, 0x500F, 0x03A0, 0x8000, 0x1018, 0xA200, 0x4208};
    return colors[type < 8 ? type : 0];
}

void drawBlock(Adafruit_GFX& tft, int x, int y, uint8_t type, bool ghost) {
    if (ghost) {
        tft.drawRect(x + 1, y + 1, BOARD_PIXEL_SIZE - 2,
                     BOARD_PIXEL_SIZE - 2, pieceShadow(type));
        return;
    }
    tft.fillRect(x + 1, y + 1, BOARD_PIXEL_SIZE - 2,
                 BOARD_PIXEL_SIZE - 2, pieceColor(type));
    tft.drawFastHLine(x + 1, y + 1, BOARD_PIXEL_SIZE - 2,
                      pieceHighlight(type));
    tft.drawFastVLine(x + 1, y + 1, BOARD_PIXEL_SIZE - 2,
                      pieceHighlight(type));
    tft.drawFastHLine(x + 1, y + BOARD_PIXEL_SIZE - 2,
                      BOARD_PIXEL_SIZE - 2, pieceShadow(type));
    tft.drawFastVLine(x + BOARD_PIXEL_SIZE - 2, y + 1,
                      BOARD_PIXEL_SIZE - 2, pieceShadow(type));
}

void drawPiece(Adafruit_GFX& tft, int originX, const Tetris::Piece& piece,
               int8_t anchorY, bool ghost) {
    const uint8_t type = static_cast<uint8_t>(piece.type);
    for (uint8_t block = 0; block < 4; ++block) {
        int8_t offsetX;
        int8_t offsetY;
        Tetris::pieceCell(piece.type, piece.rotation, block, offsetX, offsetY);
        const int8_t x = static_cast<int8_t>(piece.x + offsetX);
        const int8_t y = static_cast<int8_t>(anchorY + offsetY);
        if (x >= 0 && x < Tetris::BOARD_WIDTH && y >= 0 &&
            y < Tetris::BOARD_HEIGHT) {
            drawBlock(tft, originX + x * BOARD_PIXEL_SIZE,
                      BOARD_ORIGIN_Y + y * BOARD_PIXEL_SIZE, type, ghost);
        }
    }
}

int8_t ghostY(const Tetris::PlayerState& player) {
    int8_t y = player.current.y;
    while (Tetris::canPlace(player, player.current.type,
                            player.current.rotation, player.current.x,
                            static_cast<int8_t>(y + 1))) {
        ++y;
    }
    return y;
}

void drawBoard(Adafruit_GFX& tft, uint8_t playerIndex, int originX) {
    const Tetris::PlayerState& player = game.players[playerIndex];
    tft.fillRect(originX, BOARD_ORIGIN_Y,
                 Tetris::BOARD_WIDTH * BOARD_PIXEL_SIZE,
                 Tetris::BOARD_HEIGHT * BOARD_PIXEL_SIZE, COLOR_BOARD);
    tft.drawRect(originX - 1, BOARD_ORIGIN_Y - 1,
                 Tetris::BOARD_WIDTH * BOARD_PIXEL_SIZE + 2,
                 Tetris::BOARD_HEIGHT * BOARD_PIXEL_SIZE + 2, COLOR_DIM);
    for (uint8_t x = 1; x < Tetris::BOARD_WIDTH; ++x) {
        tft.drawFastVLine(originX + x * BOARD_PIXEL_SIZE, BOARD_ORIGIN_Y,
                          Tetris::BOARD_HEIGHT * BOARD_PIXEL_SIZE, COLOR_GRID);
    }
    for (uint8_t y = 1; y < Tetris::BOARD_HEIGHT; ++y) {
        tft.drawFastHLine(originX, BOARD_ORIGIN_Y + y * BOARD_PIXEL_SIZE,
                          Tetris::BOARD_WIDTH * BOARD_PIXEL_SIZE, COLOR_GRID);
    }

    for (uint8_t y = 0; y < Tetris::BOARD_HEIGHT; ++y) {
        for (uint8_t x = 0; x < Tetris::BOARD_WIDTH; ++x) {
            const uint8_t value = player.board[Tetris::cellIndex(x, y)];
            if (value != 0) {
                drawBlock(tft, originX + x * BOARD_PIXEL_SIZE,
                          BOARD_ORIGIN_Y + y * BOARD_PIXEL_SIZE, value - 1, false);
            }
        }
    }

    if (!player.toppedOut && screen == Screen::Playing) {
        Tetris::Piece ghost = player.current;
        drawPiece(tft, originX, ghost, ghostY(player), true);
        drawPiece(tft, originX, player.current, player.current.y, false);
    }

    if (player.pendingGarbage > 0) {
        const int warningHeight = player.pendingGarbage * 3 > 48
            ? 48 : player.pendingGarbage * 3;
        const int warningX = playerIndex == 0
            ? originX + Tetris::BOARD_WIDTH * BOARD_PIXEL_SIZE - 4 : originX;
        tft.fillRect(warningX, BOARD_ORIGIN_Y +
                     Tetris::BOARD_HEIGHT * BOARD_PIXEL_SIZE - warningHeight,
                     4, warningHeight, COLOR_RED);
    }
}

void drawMiniPiece(Adafruit_GFX& tft, Tetris::PieceType type, int y) {
    for (uint8_t block = 0; block < 4; ++block) {
        int8_t offsetX;
        int8_t offsetY;
        Tetris::pieceCell(type, 0, block, offsetX, offsetY);
        drawBlock(tft, HUD_X + 31 + offsetX * 5,
                  y + offsetY * 5, static_cast<uint8_t>(type), false);
    }
}

void drawPlayerHud(Adafruit_GFX& tft, uint8_t playerIndex, int y,
                   const char* label) {
    const Tetris::PlayerState& player = game.players[playerIndex];
    tft.setTextColor(playerIndex == 0 ? COLOR_CYAN : COLOR_ORANGE);
    tft.setCursor(HUD_X + 5, y);
    tft.print(label);
    drawMiniPiece(tft, player.next, y + 10);
    tft.setTextColor(COLOR_DIM);
    tft.setCursor(HUD_X + 4, y + 34);
    tft.print("LINES ");
    drawNumber(tft, player.lines);
    tft.setCursor(HUD_X + 4, y + 45);
    tft.print("LVL ");
    drawNumber(tft, player.level);
    tft.setCursor(HUD_X + 4, y + 56);
    tft.print("SCORE");
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(HUD_X + 4, y + 67);
    drawNumber(tft, player.score);
}

void drawPlaying() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.setTextSize(1);
    drawBoard(tft, 0, PLAYER_ONE_X);
    drawBoard(tft, 1, PLAYER_TWO_X);
    tft.fillRect(HUD_X, 0, HUD_WIDTH, AppPlatform::SCREEN_HEIGHT,
                 COLOR_BACKGROUND);
    tft.drawFastVLine(HUD_X, 8, 224, 0x31A6);
    tft.drawFastVLine(HUD_X + HUD_WIDTH - 1, 8, 224, 0x31A6);
    tft.setTextColor(COLOR_YELLOW);
    tft.setTextSize(1);
    tft.setCursor(HUD_X + 4, 8);
    tft.print(game.settings.mode == Tetris::Mode::Duel ? "DUEL" : "MARATHON");
    tft.setCursor(HUD_X + 4, 19);
    tft.print("WINS ");
    drawNumber(tft, game.players[0].wins);
    tft.print("-");
    drawNumber(tft, game.players[1].wins);
    drawPlayerHud(tft, 0, 31, "P1 NEXT");
    tft.drawFastHLine(HUD_X + 5, 107, HUD_WIDTH - 10, 0x31A6);
    drawPlayerHud(tft, 1, 115,
                  game.settings.opponent == Tetris::Opponent::Cpu ? "CPU NEXT" : "P2 NEXT");
    const uint8_t pending = game.players[0].pendingGarbage >
            game.players[1].pendingGarbage
        ? game.players[0].pendingGarbage : game.players[1].pendingGarbage;
    if (pending > 0) {
        tft.setTextColor(COLOR_RED);
        tft.setCursor(HUD_X + 4, 218);
        tft.print("IN ");
        drawNumber(tft, pending);
    }
    AppPlatform::present();
}

void drawSetup() {
    Adafruit_GFX& tft = AppPlatform::display();
    static const char* labels[] = {
        "OPPONENT", "MODE", "CPU LEVEL", "START LEVEL"};
    const char* values[] = {
        setupSettings.opponent == Tetris::Opponent::Cpu ? "1P VS CPU" : "1P VS 2P",
        setupSettings.mode == Tetris::Mode::Duel ? "DUEL" : "MARATHON 2P",
        setupSettings.opponent == Tetris::Opponent::Cpu
            ? (setupSettings.difficulty == Tetris::Difficulty::Easy ? "EASY" :
               setupSettings.difficulty == Tetris::Difficulty::Normal ? "NORMAL" :
               setupSettings.difficulty == Tetris::Difficulty::Hard ? "HARD" : "INSANE")
            : "LOCAL",
        nullptr};

    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 3, COLOR_CYAN);
    tft.setTextColor(COLOR_CYAN);
    tft.setTextSize(2);
    tft.setCursor(14, 12);
    tft.print("TETRIS / HEAD-TO-HEAD");
    tft.setTextColor(COLOR_DIM);
    tft.setTextSize(1);
    tft.setCursor(16, 36);
    tft.print("STACK SMARTER. SEND GARBAGE. WIN THE SERIES.");
    tft.drawFastHLine(12, 49, 296, 0x31A6);

    for (uint8_t row = 0; row < 4; ++row) {
        const int y = 60 + row * 34;
        const bool selected = row == selectedSetting;
        tft.fillRoundRect(14, y, 292, 28, 4,
                          selected ? COLOR_CYAN : 0x10A2);
        tft.drawRoundRect(14, y, 292, 28, 4,
                          selected ? COLOR_WHITE : 0x31A6);
        tft.setTextColor(selected ? COLOR_BACKGROUND : COLOR_DIM);
        tft.setCursor(24, y + 10);
        tft.print(labels[row]);
        tft.setCursor(184, y + 10);
        if (row == 3) {
            tft.print("LEVEL ");
            tft.print(static_cast<unsigned int>(setupSettings.startLevel));
        } else {
            tft.print(values[row]);
        }
    }

    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(18, 211);
    tft.print("STICK: MOVE / DROP   FIRE: ROTATE   START: PLAY");
    AppPlatform::present();
}

void drawResults() {
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(COLOR_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 3, COLOR_YELLOW);
    tft.setTextColor(COLOR_YELLOW);
    tft.setTextSize(2);
    tft.setCursor(102, 14);
    tft.print(game.matchFinished ? "SERIES OVER" : "ROUND OVER");
    tft.setTextSize(1);
    tft.setTextColor(COLOR_DIM);
    tft.setCursor(131, 39);
    tft.print("ROUND ");
    tft.print(static_cast<unsigned int>(game.roundNumber));

    for (uint8_t playerIndex = 0; playerIndex < Tetris::PLAYER_COUNT; ++playerIndex) {
        const int x = playerIndex == 0 ? 14 : 166;
        const Tetris::PlayerState& player = game.players[playerIndex];
        const bool winner = game.roundWinner == playerIndex;
        tft.fillRoundRect(x, 58, 140, 111, 6, 0x10A2);
        tft.drawRoundRect(x, 58, 140, 111, 6,
                          winner ? COLOR_YELLOW : 0x31A6);
        tft.setTextColor(playerIndex == 0 ? COLOR_CYAN : COLOR_ORANGE);
        tft.setTextSize(2);
        tft.setCursor(x + 12, 72);
        tft.print(playerIndex == 0 ? "P1" :
                  (game.settings.opponent == Tetris::Opponent::Cpu ? "CPU" : "P2"));
        tft.setTextSize(1);
        tft.setTextColor(winner ? COLOR_GREEN :
                         (player.toppedOut ? COLOR_RED : COLOR_DIM));
        tft.setCursor(x + 12, 98);
        tft.print(winner ? "WIN" : (player.toppedOut ? "TOP OUT" : "SCORE"));
        tft.setTextColor(COLOR_WHITE);
        tft.setCursor(x + 12, 113);
        tft.print("SCORE ");
        drawNumber(tft, player.score);
        tft.setCursor(x + 12, 127);
        tft.print("LINES ");
        drawNumber(tft, player.lines);
        tft.setCursor(x + 12, 141);
        tft.print("WINS ");
        drawNumber(tft, player.wins);
    }

    const uint16_t nextColor = selectedResultAction == 0 ? COLOR_CYAN : COLOR_DIM;
    const uint16_t setupColor = selectedResultAction == 1 ? COLOR_CYAN : COLOR_DIM;
    tft.setTextColor(nextColor);
    tft.setCursor(70, 193);
    tft.print(game.matchFinished ? "PLAY AGAIN" : "NEXT ROUND");
    tft.setTextColor(setupColor);
    tft.setCursor(208, 193);
    tft.print("SETUP");
    tft.setTextColor(COLOR_WHITE);
    tft.setCursor(56, 218);
    tft.print("LEFT/RIGHT CHOOSE    START CONFIRM");
    AppPlatform::present();
}

void changeSetting(int8_t delta) {
    switch (selectedSetting) {
        case 0:
            setupSettings.opponent = setupSettings.opponent == Tetris::Opponent::Cpu
                ? Tetris::Opponent::LocalPlayer : Tetris::Opponent::Cpu;
            break;
        case 1:
            setupSettings.mode = setupSettings.mode == Tetris::Mode::Duel
                ? Tetris::Mode::Marathon : Tetris::Mode::Duel;
            break;
        case 2:
            if (setupSettings.opponent == Tetris::Opponent::Cpu) {
                const int difficulty = static_cast<int>(setupSettings.difficulty) + delta;
                setupSettings.difficulty = static_cast<Tetris::Difficulty>(
                    difficulty < 0 ? 3 : (difficulty > 3 ? 0 : difficulty));
            }
            break;
        case 3: {
            int level = static_cast<int>(setupSettings.startLevel) + delta;
            if (level < 1) level = 10;
            if (level > 10) level = 1;
            setupSettings.startLevel = static_cast<uint8_t>(level);
            break;
        }
        default:
            break;
    }
    drawSetup();
}

void startMatch(uint32_t now) {
    Tetris::beginMatch(game, setupSettings, micros() ^ (now * 0x45D9F3Bu), now);
    screen = Screen::Playing;
    selectedResultAction = 0;
    for (uint8_t player = 0; player < Tetris::PLAYER_COUNT; ++player) {
        shownLines[player] = 0;
        shownPieces[player] = 0;
        shownGarbageReceived[player] = 0;
    }
    lastRenderAt = now;
    drawPlaying();
    playTone(660, 80);
}

void startNextRound(uint32_t now) {
    Tetris::beginRound(game, now);
    screen = Screen::Playing;
    for (uint8_t player = 0; player < Tetris::PLAYER_COUNT; ++player) {
        shownLines[player] = 0;
        shownPieces[player] = 0;
        shownGarbageReceived[player] = 0;
    }
    lastRenderAt = now;
    drawPlaying();
    playTone(660, 80);
}

int8_t horizontalInput(TankDirection direction) {
    if (direction == TankDirection::Left) return -1;
    if (direction == TankDirection::Right) return 1;
    return 0;
}

Tetris::Input humanInput(uint8_t playerIndex, bool rotatePressed) {
    Tetris::Input input;
    const TankDirection direction = AppPlatform::readDirection(playerIndex);
    input.horizontal = horizontalInput(direction);
    input.softDrop = direction == TankDirection::Down;
    input.centered = direction == TankDirection::None;
    const int axisY = AppPlatform::readJoystickAxis(playerIndex, 1);
    const bool atStickEdge = axisY < 450 || axisY > 3645;
    input.hardDrop = direction == TankDirection::Up && atStickEdge;
    input.rotatePressed = rotatePressed;
    return input;
}

void updatePlaying(uint32_t now, bool rotate1, bool rotate2,
                   bool controlsBlocked) {
    Tetris::Input inputs[Tetris::PLAYER_COUNT] = {};
    if (!controlsBlocked) {
        inputs[0] = humanInput(0, rotate1);
        if (game.settings.opponent == Tetris::Opponent::LocalPlayer) {
            inputs[1] = humanInput(1, rotate2);
        } else {
            inputs[1] = Tetris::cpuInput(game, now);
        }
    } else {
        inputs[0].centered = true;
        inputs[1].centered = true;
    }

    Tetris::update(game, inputs, now);
    uint16_t clearedLines = 0;
    bool clearedTetris = false;
    bool locked = false;
    bool receivedGarbage = false;
    const bool rotated = rotate1 ||
        (game.settings.opponent == Tetris::Opponent::LocalPlayer && rotate2);
    for (uint8_t player = 0; player < Tetris::PLAYER_COUNT; ++player) {
        if (game.players[player].lines > shownLines[player]) {
            const uint16_t playerCleared = static_cast<uint16_t>(
                game.players[player].lines - shownLines[player]);
            clearedLines = static_cast<uint16_t>(clearedLines + playerCleared);
            clearedTetris = clearedTetris || playerCleared == 4;
            shownLines[player] = game.players[player].lines;
        }
        if (game.players[player].pieceNumber != shownPieces[player]) {
            shownPieces[player] = game.players[player].pieceNumber;
            locked = true;
        }
        if (game.players[player].garbageReceived > shownGarbageReceived[player]) {
            shownGarbageReceived[player] = game.players[player].garbageReceived;
            receivedGarbage = true;
        }
    }
    if (receivedGarbage) {
        playTone(320, 160);
    } else if (clearedLines > 0) {
        playTone(clearedTetris ? 1320 : 880, 120);
        delay(10);
        playTone(1100, 80);
    } else if (rotated) {
        playTone(680, 35);
    } else if (locked) {
        playTone(220, 45);
    }

    if (game.roundEnded) {
        screen = Screen::Results;
        selectedResultAction = 0;
        playTone(game.roundWinner >= 0 ? 1040 : 320, 220);
        drawResults();
    } else if (now - lastRenderAt >= RENDER_INTERVAL_MS) {
        lastRenderAt = now;
        drawPlaying();
    }
}

void updateSetup(uint32_t now, TankDirection direction, bool startPressed,
                 bool firePressed) {
    if (direction != TankDirection::None && now - lastMenuMoveAt >= 180) {
        if (direction == TankDirection::Up) {
            selectedSetting = static_cast<uint8_t>((selectedSetting + 3) % 4);
            drawSetup();
        } else if (direction == TankDirection::Down) {
            selectedSetting = static_cast<uint8_t>((selectedSetting + 1) % 4);
            drawSetup();
        } else if (direction == TankDirection::Left) {
            changeSetting(-1);
        } else if (direction == TankDirection::Right) {
            changeSetting(1);
        }
        lastMenuMoveAt = now;
    }
    if (startPressed || firePressed) startMatch(now);
}

void updateResults(uint32_t now, TankDirection direction, bool startPressed) {
    if (direction == TankDirection::Left || direction == TankDirection::Right) {
        if (now - lastMenuMoveAt >= 180) {
            selectedResultAction = selectedResultAction == 0 ? 1 : 0;
            lastMenuMoveAt = now;
            drawResults();
        }
    }
    if (!startPressed) return;
    if (selectedResultAction == 0) {
        startNextRound(now);
    } else {
        selectedSetting = 0;
        screen = Screen::Setup;
        drawSetup();
    }
}

}  // namespace

void begin() {
    setupSettings = Tetris::Settings{};
    selectedSetting = 0;
    selectedResultAction = 0;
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
    } else if (screen == Screen::Results) {
        updateResults(now, AppPlatform::readDirection(0), startPressed);
    } else {
        updatePlaying(now, fire1Pressed && !exitComboDown,
                      fire2Pressed && !exitComboDown, exitComboDown);
    }
    return false;
}

}  // namespace TetrisGame