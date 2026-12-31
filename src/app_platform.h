#pragma once

#include <Adafruit_GFX.h>
#include <Arduino.h>

#include "game_logic.h"

namespace AppPlatform {

#ifdef BATTLECITY_PICO2
constexpr int SCREEN_WIDTH = 320;
constexpr int SCREEN_HEIGHT = 240;
constexpr int PIN_TFT_SCLK = 18;
constexpr int PIN_TFT_MOSI = 19;
constexpr int PIN_TFT_CS = 17;
constexpr int PIN_TFT_DC = 20;
constexpr int PIN_TFT_RESET = 21;
constexpr int PIN_JOYSTICK_MUX_ADC = 28;
constexpr int PIN_JOYSTICK_MUX_S0 = 2;
constexpr int PIN_JOYSTICK_MUX_S1 = 3;
constexpr int PIN_FIRE1 = 14;
constexpr int PIN_FIRE2 = 15;
constexpr int PIN_START = 16;
constexpr int PIN_BUZZER = 22;
#else
constexpr int SCREEN_WIDTH = 240;
constexpr int SCREEN_HEIGHT = 320;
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

void begin();
void resetControlsGate();
bool controlsReady();
bool isSoundEnabled();
void setSoundEnabled(bool enabled);
Adafruit_GFX& display();
void present();
int readJoystickAxis(uint8_t player, uint8_t axis);
void readJoystickVector(uint8_t player, int16_t& x, int16_t& y);
TankDirection readDirection(uint8_t player);

}  // namespace AppPlatform