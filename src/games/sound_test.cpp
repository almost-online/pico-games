#include "sound_test.h"

#include <Arduino.h>

#include "../app_platform.h"

namespace SoundTest {
namespace {

constexpr uint16_t TONE_DURATION_MS = 500;
constexpr uint16_t TONE_GAP_MS = 300;
constexpr uint16_t toneFrequencies[] = {440, 660, 880, 1320};

uint8_t phase = 0;
uint8_t toneIndex = 0;
uint8_t pulseIndex = 0;
uint32_t phaseStartedAt = 0;
bool previousStart = false;
bool previousFire1 = false;
bool previousFire2 = false;

bool pressedEdge(int pin, bool& previousState) {
    const bool down = digitalRead(pin) == LOW;
    const bool pressed = down && !previousState;
    previousState = down;
    return pressed;
}

void startTone() {
    const uint16_t frequency = toneFrequencies[toneIndex];
    Serial.print("Passive piezo tone: ");
    Serial.print(frequency);
    Serial.println(" Hz");
    tone(AppPlatform::PIN_BUZZER, frequency, TONE_DURATION_MS);
    phaseStartedAt = millis();
    phase = 1;
}

void startDriverPulse() {
    if (pulseIndex == 0) {
        Serial.println("Driver on/off test: use a transistor/driver for active buzzers or speakers.");
    }
    digitalWrite(AppPlatform::PIN_BUZZER, HIGH);
    phaseStartedAt = millis();
    phase = 3;
}

}  // namespace

void begin() {
    phase = 0;
    toneIndex = 0;
    pulseIndex = 0;
    previousStart = digitalRead(AppPlatform::PIN_START) == LOW;
    previousFire1 = digitalRead(AppPlatform::PIN_FIRE1) == LOW;
    previousFire2 = digitalRead(AppPlatform::PIN_FIRE2) == LOW;
    pinMode(AppPlatform::PIN_BUZZER, OUTPUT);
    digitalWrite(AppPlatform::PIN_BUZZER, LOW);
    Serial.begin(115200);
    Serial.print("GPIO");
    Serial.print(AppPlatform::PIN_BUZZER);
    Serial.println(" sound test started.");
    Serial.println("Direct connection: small passive piezo only, between the GPIO and GND.");
    Serial.println("Never connect a speaker or a 3-24V active buzzer directly to a GPIO.");
    startTone();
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
        noTone(AppPlatform::PIN_BUZZER);
        digitalWrite(AppPlatform::PIN_BUZZER, LOW);
        return true;
    }

    const uint32_t elapsed = millis() - phaseStartedAt;
    if (phase == 1 && elapsed >= TONE_DURATION_MS) {
        noTone(AppPlatform::PIN_BUZZER);
        phase = 2;
        phaseStartedAt = millis();
    } else if (phase == 2 && elapsed >= TONE_GAP_MS) {
        ++toneIndex;
        if (toneIndex < sizeof(toneFrequencies) / sizeof(toneFrequencies[0])) {
            startTone();
        } else {
            pulseIndex = 0;
            startDriverPulse();
        }
    } else if (phase == 3 && elapsed >= 400) {
        digitalWrite(AppPlatform::PIN_BUZZER, LOW);
        phase = 4;
        phaseStartedAt = millis();
    } else if (phase == 4 && elapsed >= 600) {
        ++pulseIndex;
        if (pulseIndex < 3) {
            startDriverPulse();
        } else {
            phase = 5;
            phaseStartedAt = millis();
        }
    } else if (phase == 5 && elapsed >= 1500) {
        toneIndex = 0;
        startTone();
    }
    return false;
}

}  // namespace SoundTest