#include <Arduino.h>

namespace {

#if defined(ARDUINO_ARCH_ESP32)
constexpr uint8_t SOUND_PIN = 18;
#else
constexpr uint8_t SOUND_PIN = 22;
#endif
constexpr uint16_t TONE_DURATION_MS = 500;
constexpr uint16_t TONE_GAP_MS = 300;

void playToneTest(uint16_t frequency) {
    Serial.print("Passive piezo tone: ");
    Serial.print(frequency);
    Serial.println(" Hz");
    tone(SOUND_PIN, frequency, TONE_DURATION_MS);
    delay(TONE_DURATION_MS + TONE_GAP_MS);
}

void playDriverOnOffTest() {
    Serial.println("Driver on/off test: 3 pulses; use a transistor/driver for active buzzers or speakers.");
    for (uint8_t pulse = 0; pulse < 3; ++pulse) {
        digitalWrite(SOUND_PIN, HIGH);
        delay(400);
        digitalWrite(SOUND_PIN, LOW);
        delay(600);
    }
}

}  // namespace

void setup() {
    pinMode(SOUND_PIN, OUTPUT);
    digitalWrite(SOUND_PIN, LOW);

    Serial.begin(115200);
    delay(500);
    Serial.print("GPIO");
    Serial.print(SOUND_PIN);
    Serial.println(" sound test started.");
    Serial.println("Direct connection: small passive piezo only, between the GPIO and GND.");
    Serial.println("Never connect a speaker or a 3-24V active buzzer directly to a GPIO.");
}

void loop() {
    playToneTest(440);
    playToneTest(660);
    playToneTest(880);
    playToneTest(1320);
    playDriverOnOffTest();
    delay(1500);
}