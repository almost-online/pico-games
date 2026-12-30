#include "display_test.h"

#include <Adafruit_ST7789.h>
#include <Arduino.h>

#include "../app_platform.h"

namespace DisplayTest {
namespace {

struct ColorTest {
    const char* name;
    uint16_t background;
    uint16_t foreground;
};

constexpr ColorTest colors[] = {
    {"RED", ST77XX_RED, ST77XX_WHITE},
    {"GREEN", ST77XX_GREEN, ST77XX_BLACK},
    {"BLUE", ST77XX_BLUE, ST77XX_WHITE},
    {"WHITE", ST77XX_WHITE, ST77XX_BLACK},
    {"BLACK", ST77XX_BLACK, ST77XX_WHITE},
    {"YELLOW", ST77XX_YELLOW, ST77XX_BLACK},
};

uint8_t colorIndex = 0;
uint32_t shownAt = 0;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;

bool pressedEdge(int pin, bool& previousState) {
    const bool down = digitalRead(pin) == LOW;
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

void showColor() {
    const ColorTest& color = colors[colorIndex];
    Adafruit_GFX& tft = AppPlatform::display();
    tft.fillScreen(color.background);
    tft.setTextColor(color.foreground);
    tft.setTextSize(3);
    tft.setCursor(AppPlatform::SCREEN_WIDTH / 2 - 60,
                  AppPlatform::SCREEN_HEIGHT / 2 - 12);
    tft.print(color.name);
    AppPlatform::present();
    Serial.print("Showing ");
    Serial.println(color.name);
    shownAt = millis();
}

}  // namespace

void begin() {
    colorIndex = 0;
    previousStart = digitalRead(AppPlatform::PIN_START) == LOW;
    previousFire1 = digitalRead(AppPlatform::PIN_FIRE1) == LOW;
    previousFire2 = digitalRead(AppPlatform::PIN_FIRE2) == LOW;
    Serial.begin(115200);
    showColor();
}

bool update() {
    const bool start = pressedEdge(AppPlatform::PIN_START, previousStart);
    const bool fire1 = pressedEdge(AppPlatform::PIN_FIRE1, previousFire1);
    const bool fire2 = pressedEdge(AppPlatform::PIN_FIRE2, previousFire2);
    if (!AppPlatform::controlsReady()) {
        return false;
    }
    const bool exit = start || fire1 || fire2;
    if (exit) {
        return true;
    }
    if (millis() - shownAt >= 1200) {
        colorIndex = (colorIndex + 1) % (sizeof(colors) / sizeof(colors[0]));
        showColor();
    }
    return false;
}

}  // namespace DisplayTest