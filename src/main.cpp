#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Arduino.h>

#include "app_platform.h"
#include "games/atomic_bomberman.h"
#include "games/battle_city.h"
#include "games/display_test.h"
#include "games/sound_test.h"

namespace {

enum class App : uint8_t {
    BattleCity,
    AtomicBomberman,
    DisplayTest,
    SoundTest
};

constexpr char APP_NAMES[][20] = {
    "BATTLE CITY", "ATOMIC BOMBERMAN", "DISPLAY TEST", "SOUND TEST"};
constexpr char APP_DESCRIPTIONS[][24] = {
    "ARCADE CAMPAIGN", "BOMBS / 6 PLAYERS", "LCD COLOR CHECK", "BUZZER CHECK"};
constexpr uint16_t MENU_BACKGROUND = 0x0841;
constexpr uint16_t MENU_PANEL = 0x10A2;
constexpr uint16_t MENU_SELECTED = 0x2125;
constexpr uint16_t MENU_ACCENT = 0xFFE0;
constexpr uint16_t MENU_MINT = 0x7FEF;
App selectedApp = App::BattleCity;
bool appRunning = false;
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
        tft.drawRoundRect(x, y, 20, 17, 2, color);
        tft.drawFastHLine(x + 3, y + 3, 14, color);
        tft.fillRect(x + 4, y + 6, 3, 7, ILI9341_RED);
        tft.fillRect(x + 8, y + 6, 3, 7, ILI9341_GREEN);
        tft.fillRect(x + 12, y + 6, 3, 7, ILI9341_BLUE);
    } else {
        tft.fillTriangle(x + 2, y + 6, x + 2, y + 13, x + 8, y + 13, color);
        tft.fillRect(x + 8, y + 5, 3, 10, color);
        tft.drawLine(x + 13, y + 6, x + 17, y + 3, color);
        tft.drawLine(x + 14, y + 9, x + 19, y + 9, color);
        tft.drawLine(x + 13, y + 12, x + 17, y + 15, color);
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
    const int rowHeight = landscape ? 34 : 38;
    const int rowGap = landscape ? 5 : 4;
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

    for (uint8_t index = 0; index < 4; ++index) {
        const int y = firstY + index * (rowHeight + rowGap);
        const bool selected = static_cast<uint8_t>(selectedApp) == index;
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
                             rowHeight * 4 + rowGap * 3);
    } else {
        const int panelY = firstY + 4 * (rowHeight + rowGap) - rowGap + 5;
        drawBattlefieldPanel(tft, margin, panelY,
                             AppPlatform::SCREEN_WIDTH - margin * 2, 48);
    }

    const int footerY = AppPlatform::SCREEN_HEIGHT - 20;
    tft.drawFastHLine(margin, footerY - 5, AppPlatform::SCREEN_WIDTH - margin * 2,
                      0x31A6);
    tft.setTextColor(0xBDF7);
    tft.setTextSize(1);
    tft.setCursor((AppPlatform::SCREEN_WIDTH - 174) / 2, footerY);
    tft.print("UP/DOWN MOVE  START/FIRE OPEN");
    AppPlatform::present();
}

void launchSelectedApp() {
    appRunning = true;
    switch (selectedApp) {
        case App::BattleCity: BattleCity::begin(); break;
        case App::AtomicBomberman: AtomicBombermanGame::begin(); break;
        case App::DisplayTest: DisplayTest::begin(); break;
        case App::SoundTest: SoundTest::begin(); break;
    }
}

bool updateSelectedApp() {
    switch (selectedApp) {
        case App::BattleCity: return BattleCity::update();
        case App::AtomicBomberman: return AtomicBombermanGame::update();
        case App::DisplayTest: return DisplayTest::update();
        case App::SoundTest: return SoundTest::update();
    }
    return true;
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
        const TankDirection direction = AppPlatform::readDirection(0);
        if (direction == TankDirection::None) {
            menuReady = true;
        } else if (menuReady && millis() - lastMenuMove >= 220) {
            const uint8_t current = static_cast<uint8_t>(selectedApp);
            if (direction == TankDirection::Up) {
                selectedApp = static_cast<App>((current + 3) % 4);
            } else if (direction == TankDirection::Down) {
                selectedApp = static_cast<App>((current + 1) % 4);
            }
            menuReady = false;
            lastMenuMove = millis();
            drawMenu();
        }
        if (start || fire1 || fire2) {
            launchSelectedApp();
        }
        return;
    }

    if (updateSelectedApp()) {
        appRunning = false;
        menuReady = false;
        lastMenuMove = millis();
        drawMenu();
    }
}