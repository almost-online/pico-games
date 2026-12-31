#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino.h>

#include "app_platform.h"
#include "games/atomic_bomberman.h"
#include "games/battle_city.h"
#include "games/combat.h"
#include "games/display_test.h"
#include "games/maze_game.h"
#include "games/sound_test.h"
#include "games/tetris.h"
#include "games/tron.h"
#include "launcher_menu_logic.h"

namespace {

enum class App : uint8_t {
    BattleCity,
    AtomicBomberman,
    Tron,
    Tetris,
    Combat,
    MazeRunner,
    DisplayTest,
    SoundTest
};

constexpr uint8_t LIBRARY_ITEM_COUNT = 7;
constexpr uint8_t LIBRARY_VISIBLE_COUNT = LauncherMenu::VISIBLE_ITEM_COUNT;
constexpr uint8_t SETTINGS_ITEM_COUNT = 4;
constexpr char APP_NAMES[][20] = {
    "BATTLE CITY", "ATOMIC BOMBERMAN", "TRON", "TETRIS",
    "COMBAT / TANK PONG", "MAZE RUNNER", "SETTINGS"};
constexpr char APP_DESCRIPTIONS[][24] = {
    "ARCADE CAMPAIGN", "BOMBS / 6 PLAYERS", "LIGHT CYCLES / 4P",
    "PUZZLE / DUEL 2P", "RICOCHET / 2P", "RACE / CAT & MOUSE",
    "OPTIONS / TESTS"};
constexpr char SETTING_DESCRIPTIONS[][20] = {
    "GAME SOUND", "LCD COLOR CYCLE", "BUZZER / PIEZO", "RETURN TO GAMES"};
constexpr uint16_t MENU_BACKGROUND = 0x0841;
constexpr uint16_t MENU_PANEL = 0x10A2;
constexpr uint16_t MENU_SELECTED = 0x2125;
constexpr uint16_t MENU_ACCENT = 0xFFE0;
constexpr uint16_t MENU_MINT = 0x7FEF;
App activeApp = App::BattleCity;
uint8_t selectedLibraryItem = 0;
uint8_t firstVisibleLibraryItem = 0;
uint8_t selectedSettingItem = 0;
bool appRunning = false;
bool settingsOpen = false;
bool menuReady = true;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;
uint32_t lastMenuMove = 0;

bool pressedEdge(int pin, bool& previousState) {
    const bool down = digitalRead(pin) == LOW;
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

void drawTankIcon(Adafruit_GFX& tft, int x, int y, uint16_t color, int scale) {
    tft.fillRect(x, y, 3 * scale, 8 * scale, color);
    tft.fillRect(x + 9 * scale, y, 3 * scale, 8 * scale, color);
    tft.fillRect(x + 3 * scale, y + scale, 6 * scale, 6 * scale, color);
    tft.fillRect(x + 5 * scale, y + 3 * scale, 4 * scale, 3 * scale,
                 MENU_BACKGROUND);
    tft.fillRect(x + 7 * scale, y + 2 * scale, 2 * scale, 4 * scale,
                 MENU_ACCENT);
    tft.fillRect(x + 8 * scale, y - scale, 2 * scale, 5 * scale, color);
    tft.fillRect(x + 8 * scale, y - scale, 2 * scale, scale, MENU_ACCENT);
    tft.drawFastHLine(x + 3 * scale, y + 2 * scale, 6 * scale, MENU_BACKGROUND);
    tft.drawFastHLine(x + 3 * scale, y + 6 * scale, 6 * scale, MENU_BACKGROUND);
}

void drawAppIcon(Adafruit_GFX& tft, uint8_t index, int x, int y,
                 uint16_t color) {
    if (index == 0) {
        drawTankIcon(tft, x, y + 3, color, 1);
    } else if (index == 1) {
        tft.fillCircle(x + 8, y + 10, 6, ILI9341_BLACK);
        tft.drawCircle(x + 8, y + 10, 6, color);
        tft.drawLine(x + 10, y + 4, x + 14, y + 1, ILI9341_WHITE);
        tft.fillCircle(x + 15, y + 1, 2, ILI9341_RED);
        tft.fillTriangle(x + 2, y + 15, x + 5, y + 12, x + 6, y + 17,
                         ILI9341_ORANGE);
    } else if (index == 2) {
        tft.drawCircle(x + 9, y + 8, 7, color);
        tft.drawFastHLine(x + 4, y + 8, 10, MENU_BACKGROUND);
        tft.fillRect(x + 6, y + 6, 6, 4, color);
        tft.fillRect(x + 8, y + 7, 3, 2, ILI9341_WHITE);
        tft.drawFastHLine(x + 14, y + 8, 4, ILI9341_WHITE);
    } else if (index == 3) {
        tft.fillRect(x + 2, y + 2, 14, 4, color);
        tft.fillRect(x + 7, y + 6, 4, 9, color);
        tft.drawFastHLine(x + 3, y + 2, 12, ILI9341_WHITE);
    } else if (index == 4) {
        drawTankIcon(tft, x + 3, y + 4, color, 1);
        tft.fillCircle(x + 16, y + 3, 2, MENU_ACCENT);
    } else if (index == 5) {
        tft.drawRect(x + 1, y + 1, 16, 16, color);
        tft.drawFastVLine(x + 6, y + 2, 8, color);
        tft.drawFastHLine(x + 6, y + 9, 7, color);
        tft.drawFastVLine(x + 12, y + 4, 6, color);
        tft.fillCircle(x + 9, y + 9, 2, MENU_ACCENT);
    } else {
        tft.drawCircle(x + 9, y + 8, 6, color);
        tft.fillCircle(x + 9, y + 8, 2, MENU_BACKGROUND);
        tft.drawFastHLine(x + 1, y + 8, 4, color);
        tft.drawFastHLine(x + 13, y + 8, 4, color);
        tft.drawFastVLine(x + 9, y, 4, color);
        tft.drawFastVLine(x + 9, y + 12, 4, color);
    }
}

void drawSettingsIcon(Adafruit_GFX& tft, uint8_t index, int x, int y,
                      uint16_t color) {
    if (index == 1) {
        tft.drawRoundRect(x + 1, y + 1, 18, 15, 2, color);
        tft.drawFastHLine(x + 4, y + 4, 12, color);
        tft.fillRect(x + 4, y + 7, 3, 6, ILI9341_RED);
        tft.fillRect(x + 8, y + 7, 3, 6, ILI9341_GREEN);
        tft.fillRect(x + 12, y + 7, 3, 6, ILI9341_BLUE);
    } else if (index == 3) {
        tft.drawFastHLine(x + 3, y + 8, 14, color);
        tft.drawLine(x + 3, y + 8, x + 8, y + 3, color);
        tft.drawLine(x + 3, y + 8, x + 8, y + 13, color);
    } else {
        tft.fillRect(x + 2, y + 6, 5, 7, color);
        tft.fillTriangle(x + 7, y + 6, x + 14, y + 1, x + 14, y + 17, color);
        if (index == 2) {
            tft.drawLine(x + 15, y + 5, x + 18, y + 8, color);
            tft.drawLine(x + 15, y + 12, x + 18, y + 9, color);
        }
    }
}

void drawBattlefieldPanel(Adafruit_GFX& tft, int x, int y, int width, int height) {
    tft.fillRoundRect(x, y, width, height, 7, MENU_PANEL);
    tft.drawRoundRect(x, y, width, height, 7, 0x31A6);
    for (int brick = 0; brick < 3; ++brick) {
        const int brickX = x + 9 + brick * 18;
        const int brickY = y + height - 19;
        tft.fillRect(brickX, brickY, 14, 8, 0xA145);
        tft.drawRect(brickX, brickY, 14, 8, 0xD286);
        tft.drawFastVLine(brickX + 7, brickY, 4, 0xD286);
    }
    drawTankIcon(tft, x + width / 2 - 6, y + height / 2 - 2, MENU_MINT, 1);
    tft.fillCircle(x + width - 14, y + 16, 3, MENU_ACCENT);
}

void drawMenu() {
    Adafruit_GFX& tft = AppPlatform::display();
    const bool landscape = AppPlatform::SCREEN_WIDTH > AppPlatform::SCREEN_HEIGHT;
    const int margin = 12;
    const int rowHeight = 34;
    const int rowGap = 4;
    const uint8_t visibleCount = LIBRARY_ITEM_COUNT < LIBRARY_VISIBLE_COUNT
        ? LIBRARY_ITEM_COUNT : LIBRARY_VISIBLE_COUNT;
    const int menuX = margin;
    const int menuWidth = landscape ? AppPlatform::SCREEN_WIDTH - 114
                                    : AppPlatform::SCREEN_WIDTH - margin * 2;
    const int firstY = landscape ? 62 : 65;

    tft.fillScreen(MENU_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 3, MENU_ACCENT);
    drawTankIcon(tft, margin + 2, 19, MENU_MINT, 2);
    tft.setTextColor(MENU_ACCENT);
    tft.setTextSize(2);
    tft.setCursor(margin + 34, 15);
    tft.print("BATTLE CITY");
    tft.setTextColor(0xBDF7);
    tft.setTextSize(1);
    tft.setCursor(margin + 35, 36);
    tft.print("ARCADE  /  GAME SELECT");
    tft.drawFastHLine(margin, 54, AppPlatform::SCREEN_WIDTH - margin * 2,
                      0x31A6);

    for (uint8_t slot = 0; slot < visibleCount; ++slot) {
        const uint8_t index = LauncherMenu::visibleItemAt(
            firstVisibleLibraryItem, slot, LIBRARY_ITEM_COUNT);
        const int y = firstY + slot * (rowHeight + rowGap);
        const bool selected = selectedLibraryItem == index;
        const uint16_t border = selected ? MENU_ACCENT : 0x31A6;
        tft.fillRoundRect(menuX, y, menuWidth, rowHeight, 5,
                          selected ? MENU_SELECTED : MENU_PANEL);
        tft.drawRoundRect(menuX, y, menuWidth, rowHeight, 5, border);
        if (selected) {
            tft.fillRoundRect(menuX + 3, y + 7, 3, rowHeight - 14, 1,
                              MENU_ACCENT);
        }
        drawAppIcon(tft, index, menuX + 12, y + (rowHeight - 17) / 2,
                    selected ? MENU_ACCENT : 0xBDF7);
        tft.setTextColor(selected ? ILI9341_WHITE : 0xBDF7);
        tft.setTextSize(1);
        tft.setCursor(menuX + 40, y + 5);
        tft.print(APP_NAMES[index]);
        tft.setTextColor(selected ? MENU_MINT : 0x8410);
        tft.setTextSize(1);
        tft.setCursor(menuX + 41, y + rowHeight - 10);
        tft.print(APP_DESCRIPTIONS[index]);
    }

    if (landscape) {
        const int panelX = AppPlatform::SCREEN_WIDTH - 88;
        drawBattlefieldPanel(tft, panelX, firstY, 76,
                             rowHeight * visibleCount +
                                 rowGap * (visibleCount - 1));
    } else {
        const int panelY = firstY + visibleCount * (rowHeight + rowGap) -
                           rowGap + 5;
        drawBattlefieldPanel(tft, margin, panelY,
                             AppPlatform::SCREEN_WIDTH - margin * 2, 48);
    }

    const int footerY = AppPlatform::SCREEN_HEIGHT - 20;
    tft.drawFastHLine(margin, footerY - 5, AppPlatform::SCREEN_WIDTH - margin * 2,
                      0x31A6);
    tft.setTextColor(0xBDF7);
    tft.setTextSize(1);
    tft.setCursor((AppPlatform::SCREEN_WIDTH - 192) / 2, footerY);
    tft.print("UP/DOWN SCROLL  START/FIRE OPEN");
    AppPlatform::present();
}

void drawSettingsMenu() {
    Adafruit_GFX& tft = AppPlatform::display();
    const bool landscape = AppPlatform::SCREEN_WIDTH > AppPlatform::SCREEN_HEIGHT;
    const int margin = 12;
    const int rowHeight = landscape ? 34 : 38;
    const int rowGap = 5;
    const int firstY = landscape ? 58 : 70;
    const int menuWidth = AppPlatform::SCREEN_WIDTH - margin * 2;
    const char* settingNames[SETTINGS_ITEM_COUNT] = {
        AppPlatform::isSoundEnabled() ? "SOUND: ON" : "SOUND: OFF",
        "DISPLAY TEST", "SOUND TEST", "BACK"};

    tft.fillScreen(MENU_BACKGROUND);
    tft.fillRect(0, 0, AppPlatform::SCREEN_WIDTH, 3, MENU_ACCENT);
    tft.setTextColor(MENU_ACCENT);
    tft.setTextSize(2);
    tft.setCursor(margin + 4, 17);
    tft.print("SETTINGS");
    tft.setTextColor(0xBDF7);
    tft.setTextSize(1);
    tft.setCursor(margin + 5, 39);
    tft.print("AUDIO / DISPLAY / DIAGNOSTICS");
    tft.drawFastHLine(margin, 52, AppPlatform::SCREEN_WIDTH - margin * 2,
                      0x31A6);

    for (uint8_t index = 0; index < SETTINGS_ITEM_COUNT; ++index) {
        const int y = firstY + index * (rowHeight + rowGap);
        const bool selected = selectedSettingItem == index;
        const uint16_t border = selected ? MENU_ACCENT : 0x31A6;
        tft.fillRoundRect(margin, y, menuWidth, rowHeight, 5,
                          selected ? MENU_SELECTED : MENU_PANEL);
        tft.drawRoundRect(margin, y, menuWidth, rowHeight, 5, border);
        if (selected) {
            tft.fillRoundRect(margin + 3, y + 7, 3, rowHeight - 14, 1,
                              MENU_ACCENT);
        }
        drawSettingsIcon(tft, index, margin + 12, y + (rowHeight - 17) / 2,
                         selected ? MENU_ACCENT : 0xBDF7);
        tft.setTextColor(selected ? ILI9341_WHITE : 0xBDF7);
        tft.setTextSize(1);
        tft.setCursor(margin + 40, y + 5);
        tft.print(settingNames[index]);
        tft.setTextColor(selected ? MENU_MINT : 0x8410);
        tft.setCursor(margin + 41, y + rowHeight - 10);
        tft.print(SETTING_DESCRIPTIONS[index]);
    }

    const int footerY = AppPlatform::SCREEN_HEIGHT - 20;
    tft.setTextColor(0xBDF7);
    tft.setCursor((AppPlatform::SCREEN_WIDTH - 210) / 2, footerY);
    tft.print("UP/DOWN SELECT  START/FIRE OPEN");
    AppPlatform::present();
}

void launchApp(App app) {
    activeApp = app;
    appRunning = true;
    AppPlatform::resetControlsGate();
    switch (activeApp) {
        case App::BattleCity: BattleCity::begin(); break;
        case App::AtomicBomberman: AtomicBombermanGame::begin(); break;
        case App::Tron: TronGame::begin(); break;
        case App::Tetris: TetrisGame::begin(); break;
        case App::Combat: CombatGame::begin(); break;
        case App::MazeRunner: MazeGame::begin(); break;
        case App::DisplayTest: DisplayTest::begin(); break;
        case App::SoundTest: SoundTest::begin(); break;
    }
}

bool updateSelectedApp() {
    switch (activeApp) {
        case App::BattleCity: return BattleCity::update();
        case App::AtomicBomberman: return AtomicBombermanGame::update();
        case App::Tron: return TronGame::update();
        case App::Tetris: return TetrisGame::update();
        case App::Combat: return CombatGame::update();
        case App::MazeRunner: return MazeGame::update();
        case App::DisplayTest: return DisplayTest::update();
        case App::SoundTest: return SoundTest::update();
    }
    return true;
}

void activateSelection() {
    if (!settingsOpen) {
        if (selectedLibraryItem == 0) {
            launchApp(App::BattleCity);
        } else if (selectedLibraryItem == 1) {
            launchApp(App::AtomicBomberman);
        } else if (selectedLibraryItem == 2) {
            launchApp(App::Tron);
        } else if (selectedLibraryItem == 3) {
            launchApp(App::Tetris);
        } else if (selectedLibraryItem == 4) {
            launchApp(App::Combat);
        } else if (selectedLibraryItem == 5) {
            launchApp(App::MazeRunner);
        } else {
            settingsOpen = true;
            selectedSettingItem = 0;
            AppPlatform::resetControlsGate();
            menuReady = false;
            lastMenuMove = millis();
            drawSettingsMenu();
        }
        return;
    }

    switch (selectedSettingItem) {
        case 0:
            AppPlatform::setSoundEnabled(!AppPlatform::isSoundEnabled());
            AppPlatform::resetControlsGate();
            drawSettingsMenu();
            break;
        case 1: launchApp(App::DisplayTest); break;
        case 2: launchApp(App::SoundTest); break;
        case 3:
            settingsOpen = false;
            AppPlatform::resetControlsGate();
            menuReady = false;
            lastMenuMove = millis();
            drawMenu();
            break;
    }
}

void moveSelection(TankDirection direction) {
    if (!settingsOpen) {
        if (direction == TankDirection::Up) {
            selectedLibraryItem = LauncherMenu::advanceSelection(
                selectedLibraryItem, LIBRARY_ITEM_COUNT, false);
        } else if (direction == TankDirection::Down) {
            selectedLibraryItem = LauncherMenu::advanceSelection(
                selectedLibraryItem, LIBRARY_ITEM_COUNT, true);
        }
        if (direction == TankDirection::Up || direction == TankDirection::Down) {
            firstVisibleLibraryItem = LauncherMenu::firstVisibleForSelection(
                selectedLibraryItem, firstVisibleLibraryItem, LIBRARY_ITEM_COUNT,
                LIBRARY_VISIBLE_COUNT, direction == TankDirection::Up);
        }
        drawMenu();
        return;
    }

    if (direction == TankDirection::Up) {
        selectedSettingItem = (selectedSettingItem + SETTINGS_ITEM_COUNT - 1) %
                              SETTINGS_ITEM_COUNT;
        drawSettingsMenu();
    } else if (direction == TankDirection::Down) {
        selectedSettingItem = (selectedSettingItem + 1) % SETTINGS_ITEM_COUNT;
        drawSettingsMenu();
    } else if (selectedSettingItem == 0 &&
               (direction == TankDirection::Left || direction == TankDirection::Right)) {
        AppPlatform::setSoundEnabled(!AppPlatform::isSoundEnabled());
        AppPlatform::resetControlsGate();
        drawSettingsMenu();
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    AppPlatform::begin();
    previousStart = digitalRead(AppPlatform::PIN_START) == LOW;
    previousFire1 = digitalRead(AppPlatform::PIN_FIRE1) == LOW;
    previousFire2 = digitalRead(AppPlatform::PIN_FIRE2) == LOW;
    drawMenu();
}

void loop() {
    const bool start = pressedEdge(AppPlatform::PIN_START, previousStart);
    const bool fire1 = pressedEdge(AppPlatform::PIN_FIRE1, previousFire1);
    const bool fire2 = pressedEdge(AppPlatform::PIN_FIRE2, previousFire2);

    if (!appRunning) {
        if (!AppPlatform::controlsReady()) {
            return;
        }
        const TankDirection direction = AppPlatform::readDirection(0);
        if (direction == TankDirection::None) {
            menuReady = true;
        } else if (menuReady && millis() - lastMenuMove >= 220) {
            moveSelection(direction);
            menuReady = false;
            lastMenuMove = millis();
        }
        if (start || fire1 || fire2) {
            activateSelection();
        }
        return;
    }

    if (updateSelectedApp()) {
        appRunning = false;
        AppPlatform::resetControlsGate();
        menuReady = false;
        lastMenuMove = millis();
        if (settingsOpen) {
            drawSettingsMenu();
        } else {
            drawMenu();
        }
    }
}