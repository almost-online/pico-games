#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <SPI.h>

namespace {

constexpr int PIN_TFT_SCLK = 18;
constexpr int PIN_TFT_MOSI = 19;
constexpr int PIN_TFT_CS = 17;
constexpr int PIN_TFT_DC = 20;
constexpr int PIN_TFT_RESET = 21;

Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RESET);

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

}  // namespace

void setup() {
    Serial.begin(115200);

    SPI.setSCK(PIN_TFT_SCLK);
    SPI.setTX(PIN_TFT_MOSI);
    SPI.begin();

    Serial.println("ST7789 color test starting");
    tft.init(240, 320);       // якщо не спрацює — спробуйте tft.init(240, 320, SPI_MODE3);
    tft.setSPISpeed(4000000); // знижує частоту команд і малювання після init()
    tft.setRotation(0);
    tft.invertDisplay(false); // розкоментуйте, якщо кольори інвертовані

    // Залиште те значення (0x80 або 0x40), яке зараз у вас у скетчі,
    // або поміняйте 0x80 <-> 0x40, щоб розвернути екран на 180° (прямо дротами вниз).
    // Біт 0x08 перемикає порядок кольорів із RGB на BGR.
    uint8_t madctl = ST77XX_MADCTL_MY | 0x08; // 0x88 (або ST77XX_MADCTL_MX | 0x08 = 0x48)
    tft.sendCommand(ST77XX_MADCTL, &madctl, 1);
    }

void loop() {
    for (const ColorTest& color : colors) {
        Serial.print("Showing ");
        Serial.println(color.name);

        tft.fillScreen(color.background);
        tft.setTextColor(color.foreground);
        tft.setTextSize(3);
        tft.setCursor(40, 145);
        tft.print(color.name);
        delay(1200);
    }
}