#include "app_platform.h"

#include <Adafruit_ILI9341.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

#include "input_logic.h"

namespace AppPlatform {
namespace {

constexpr int JOYSTICK_THRESHOLD = 520;

#ifdef BATTLECITY_PICO2
Adafruit_ST7789 displayDevice(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RESET);
GFXcanvas16 frameBuffer(SCREEN_WIDTH, SCREEN_HEIGHT);
#else
SPIClass displaySpi(FSPI);
Adafruit_ILI9341 displayDevice(&displaySpi, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RESET);
#endif

int centerX[2] = {2048, 2048};
int centerY[2] = {2048, 2048};
InputLogic::ReleaseGate controlsReleaseGate;
bool soundEnabled = true;

bool controlsAreNeutral() {
    return digitalRead(PIN_FIRE1) != LOW && digitalRead(PIN_FIRE2) != LOW &&
           digitalRead(PIN_START) != LOW &&
           readDirection(0) == TankDirection::None &&
           readDirection(1) == TankDirection::None;
}

}  // namespace

void resetControlsGate() {
    controlsReleaseGate.reset();
}

bool controlsReady() {
    return controlsReleaseGate.update(controlsAreNeutral(), millis());
}

bool isSoundEnabled() {
    return soundEnabled;
}

void setSoundEnabled(bool enabled) {
    soundEnabled = enabled;
}

Adafruit_GFX& display() {
#ifdef BATTLECITY_PICO2
    return frameBuffer;
#else
    return displayDevice;
#endif
}

void present() {
#ifdef BATTLECITY_PICO2
    displayDevice.startWrite();
    displayDevice.setAddrWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    displayDevice.writePixels(frameBuffer.getBuffer(),
                              static_cast<uint32_t>(SCREEN_WIDTH) * SCREEN_HEIGHT);
    displayDevice.endWrite();
#endif
}

int readJoystickAxis(uint8_t player, uint8_t axis) {
#ifdef BATTLECITY_PICO2
    const uint8_t channel = static_cast<uint8_t>(player * 2 + (axis & 0x01));
    digitalWrite(PIN_JOYSTICK_MUX_S0, (channel & 0x01) ? HIGH : LOW);
    digitalWrite(PIN_JOYSTICK_MUX_S1, (channel & 0x02) ? HIGH : LOW);
    delayMicroseconds(5);
    return analogRead(PIN_JOYSTICK_MUX_ADC);
#else
    const int pins[2][2] = {{PIN_JOY1_X, PIN_JOY1_Y}, {PIN_JOY2_X, PIN_JOY2_Y}};
    return analogRead(pins[player < 2 ? player : 0][axis & 0x01]);
#endif
}

void readJoystickVector(uint8_t player, int16_t& x, int16_t& y) {
    if (player >= 2) {
        x = 0;
        y = 0;
        return;
    }
    const int rawX = readJoystickAxis(player, 0);
    const int rawY = readJoystickAxis(player, 1);
    int calibratedX = centerX[player] - rawX;
    int calibratedY = rawY - centerY[player];
    if (calibratedX < -2048) calibratedX = -2048;
    if (calibratedX > 2047) calibratedX = 2047;
    if (calibratedY < -2048) calibratedY = -2048;
    if (calibratedY > 2047) calibratedY = 2047;
    x = static_cast<int16_t>(calibratedX);
    y = static_cast<int16_t>(calibratedY);
}

TankDirection readDirection(uint8_t player) {
    if (player >= 2) {
        return TankDirection::None;
    }
    return oppositeDirection(directionFromAnalog(
        readJoystickAxis(player, 0), readJoystickAxis(player, 1), centerX[player],
        centerY[player], JOYSTICK_THRESHOLD));
}

void begin() {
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
    displayDevice.init(240, 320);
    displayDevice.setSPISpeed(40000000);
    displayDevice.setRotation(1);
    displayDevice.invertDisplay(false);
    uint8_t madctl = ST77XX_MADCTL_MV | 0x08;
    displayDevice.sendCommand(ST77XX_MADCTL, &madctl, 1);
#else
    displaySpi.begin(PIN_TFT_SCLK, -1, PIN_TFT_MOSI, PIN_TFT_CS);
    displayDevice.begin();
    displayDevice.setRotation(0);
#endif
    display().fillScreen(ILI9341_BLACK);

    delay(250);
    uint32_t totalsX[2] = {0, 0};
    uint32_t totalsY[2] = {0, 0};
    for (int sample = 0; sample < 24; ++sample) {
        for (uint8_t player = 0; player < 2; ++player) {
            totalsX[player] += readJoystickAxis(player, 0);
            totalsY[player] += readJoystickAxis(player, 1);
        }
        delay(4);
    }
    for (uint8_t player = 0; player < 2; ++player) {
        centerX[player] = totalsX[player] / 24;
        centerY[player] = totalsY[player] / 24;
    }
    randomSeed(readJoystickAxis(0, 0) ^ micros());
}

}  // namespace AppPlatform