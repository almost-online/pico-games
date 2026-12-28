# Battle City mini-game

Arduino/PlatformIO Battle City mini-game targeting the red Raspberry Pi Pico 2 (RP2350) by default, with an optional ESP32-S3 environment. The Pico 2 build uses the working ST7789 240×320 SPI display in upright 320×240 landscape orientation: a centered 240×240 play area with 40-pixel sidebars for lives, stage, and remaining tanks. Frames are drawn to a 16-bit RAM canvas and sent in one transfer over SPI at 40 MHz; lower the SPI speed in `src/main.cpp` if the display shows artifacts. The ESP32-S3 environment retains its ILI9341 driver. The game supports one or two analog joysticks, buttons, and a passive buzzer, plus tank movement and shooting, brick/steel obstacles, enemy tanks, lives, and a protected base.

## Screens

### Title screen

![Battle City title screen](art/battlecity_title_1280x960.png)

### Stage 6 gameplay

![Battle City Stage 6 gameplay](art/battlecity_stage6_1280x960.png)

Both previews are rendered at 1280×960 and show the Pico 2 320×240 game layout scaled 4× without interpolation.

## Campaign and compact maps

### Campaign structure

| Stage | Goal | Boss behavior |
| --- | --- | --- |
| 1–49 | Defeat up to 20 enemy tanks; no replacements are spawned | Stages 10, 20, 30, and 40 end with a mini-boss |
| 50–59 | Continue through the regular campaign stages | Up to 20 enemy tanks per stage |
| 60 | Defeat the super boss | 20 hit points, faster shots, and movement toward the nearest target |

Clearing a normal stage opens the statistics screen. Defeating the super boss clears the campaign and restarts from stage 1.

![Deterministically generated Stage 6 map](art/battlecity_stage6_1280x960.png)

### Map generation

Every stage is calculated from its stage number rather than stored as a full map:

- **Grid:** 17 columns × 18 rows
- **Tile storage:** 153 bytes, with two 4-bit tile IDs per byte
- **Boundaries:** Gray boundary tiles surround the field
- **Spawn areas:** Enemy tanks enter from the top; players spawn near the bottom
- **Base protection:** Headquarters and the surrounding generated area remain protected
- **Brick placement:** Each stage adds `stage + 1` randomly selected bricks to empty cells
- **Determinism:** The same stage number always rebuilds the same layout

| ID | Tile | Visual | Effect |
| --- | --- | --- | --- |
| 0 | Empty | ⬛ | Passable |
| 1 | Brick | 🟧 | Shells destroy bricks |
| 2 | Steel | ⬜ | Indestructible |
| 3 | Sand | 🟨 | Slows tanks to 70% speed; shells pass |
| 4 | Water | 🟦 | Blocks tanks; shells pass |
| 5 | Bush | 🟩 | Passable |
| 6 | Headquarters | 🟥 Eagle | Destroying the base ends the game |
| 7 | Boundary | ⬜ | Blocks tanks and shells |

Tank and enemy spawn zones, the headquarters, and the immediately protected base area are never overwritten during terrain generation.

### Enemy types

| Tank | Color | Hit points | Behavior |
| --- | --- | ---: | --- |
| Standard | 🔴 Red | 1 | Balanced movement and firing |
| Scout | 🟠 Orange | 1 | Fast movement |
| Heavy | ⬜ Light gray | 3 | Slow movement and high armor |
| Sniper | 🟣 Magenta | 1 | Targets the nearest player or unarmored headquarters |
| Mini-boss | 🟢 Green outline | 1–3 | Changes Sniper → Heavy → Scout → Standard |
| Super boss | 🟢 Green | 20 | Stage 60 final target |

- Heavy tanks first appear on stage 5.
- Snipers first appear on stage 10.
- Mini-bosses appear as the final enemy on stages 10, 20, 30, and 40.
- The stage counts a mini-boss as defeated only after its Standard form is destroyed.
- Grenades do not affect mini-bosses or the super boss.

### Bonuses

Destroyed enemies have a 25% chance to drop one randomly placed bonus:

| Bonus | Effect |
| --- | --- |
| ❤️ Heart | Adds one life, up to five |
| 🛡️ Armor | Makes the headquarters steel for 60 seconds, then restores bricks |
| 💣 Grenade | Destroys active regular enemies; bosses are unaffected |
| 🔵 Invulnerability | Protects the collecting player for 30 seconds |

Only one bonus can exist on the field at a time. Grenade kills are credited to the player who collected the grenade.

- Lives carry over between stages.
- A player at zero lives receives three lives at the next stage.
- New and respawning tanks blink and are invulnerable for 5 seconds.
- The invulnerability bonus replaces blinking with a cyan glow around the tank.

### Statistics and scoring

After every clear or defeat, a separate statistics screen animates the results:

![Battle City Stage 6 statistics screen](art/battlecity_statistics_stage6_1280x960.png)

1. Player columns start blank.
2. Standard, Scout, Heavy, Sniper, and Boss Hits rows count up one category at a time.
3. Both player scores animate together.
4. A short buzzer tick accompanies each count step.
5. Start/fire input remains blocked until the animation is complete.

| Kill | Points |
| --- | ---: |
| Standard tank | 100 |
| Scout tank | 200 |
| Heavy tank | 300 |
| Sniper tank | 400 |
| Mini-boss or super-boss hit | 1,000 |

Scores reset whenever a stage starts, including retries. A completed clear advances to the next stage; after defeat, the Game Over menu allows a return to the title, retry, or stage selection.

## Pico 2 wiring

Pico 2 GPIO assignments used by the default `rpipico2` build:

| Module signal | Pico 2 GPIO |
| --- | ---: |
| Display SCL (SPI clock) | GP18 |
| Display SDA (SPI MOSI) | GP19 |
| Display CS | GP17 |
| Display DC | GP20 |
| Display RES | GP21 |
| Display BLK | 3V3 (always on) |
| Joystick 1 X / Y (`VRx` / `VRy`) | Multiplexer C0 / C1 |
| Joystick 2 X / Y (`VRx` / `VRy`) | Multiplexer C2 / C3 |
| Multiplexer `SIG` | GP28 (ADC) |
| Multiplexer `S0` / `S1` | GP2 / GP3 |
| Multiplexer `S2` / `S3` / `EN` | GND |
| Multiplexer `VCC` / `GND` | 3V3 / GND |
| Player 1 fire button | GP14 |
| Player 2 fire button | GP15 |
| Start button | GP16 |
| Passive piezo (direct test) | GP22 |

The pictured 16-channel analog multiplexer lets both joysticks share the Pico 2's GP28 ADC input. Connect joystick 1 `VRx`/`VRy` to `C0`/`C1`, and joystick 2 `VRx`/`VRy` to `C2`/`C3`. Connect `SIG` to GP28; `S0` and `S1` to GP2 and GP3; tie `S2`, `S3`, and active-low `EN` to GND so channels `C0`–`C3` are selected. Power the module `VCC` from 3V3 and connect `GND` to common ground with the Pico and joysticks. Leave unused channels unconnected. Keep all joystick analog signals within 0–3.3 V.

Connect display `GND` to GND and `VCC` to 3V3. On this display, `SCL` and `SDA` are SPI clock and MOSI (not I²C); MISO is unused. Buttons connect their GPIO to GND when pressed (`INPUT_PULLUP` is used). `GP22` can directly drive a small passive piezo only; add a 100–220 Ω series resistor if available. Do not connect a speaker, an active 3–24 V buzzer, or a low-impedance load directly to the GPIO. Use an appropriately rated amplifier or transistor driver and a separate supply where required, with a common ground; check the component's voltage and current requirements first.

### Test sound on GP22

The standalone sound test plays 440, 660, 880, and 1320 Hz tones, then runs three on/off pulses. Connect only a small passive piezo between GP22 and GND for direct testing. For an active buzzer, connect it through a transistor driver and external supply; for a speaker, use an amplifier rated for that speaker's impedance and power. In particular, never connect the previously mentioned 1 Ω speaker directly to GP22.

Build/upload the test instead of the game with:

```sh
pio run -e rpipico2-sound-test -t upload
pio device monitor -b 115200
```

The test prints the current tone and the safety reminder over Serial. To restore the game, upload the normal `rpipico2` environment.

The `esp32s3` environment and its example wiring remain available for the previous board. Change the pin constants in `src/main.cpp` if your wiring differs.

### Test sound on a classic ESP32 (ESP-WROOM-32)

For a typical ESP32 development board with an ESP-WROOM-32 module, the standalone test uses the PlatformIO `esp32dev` profile and `GPIO18`. Connect only a small passive piezo between the pin labeled `18`/`GPIO18` and `GND` for direct testing. Do not connect a speaker or an active 3–24 V buzzer directly to the GPIO; use a suitable amplifier or transistor driver as described above. The separate `esp32s3-sound-test` environment remains available for ESP32-S3 boards.

Build/upload the sound test instead of the game with:

```sh
pio run -e esp32-sound-test -t upload
pio device monitor -b 115200
```

The test plays 440, 660, 880, and 1320 Hz tones followed by three on/off pulses and prints status over Serial. To restore the game, upload the normal `esp32s3` environment.

## Build, test, and upload

```sh
pio run -e rpipico2
pio test -e native
pio run -e rpipico2 -t upload
pio device monitor -b 115200
```

To upload over USB, hold `BOOTSEL` while plugging in the Pico 2, then run the upload command; if `picotool` cannot find the board, copy `.pio/build/rpipico2/firmware.uf2` to the mounted `RPI-RP2` drive.

At boot, keep both sticks centered briefly; their rest positions are sampled to establish joystick centers. Joystick directions are inverted in software for both players (`up` moves down, `right` moves left, and vice versa). On the title screen, move joystick 1 up/down to choose one or two players, or left/right to toggle `SOUND: ON/OFF`; return the stick to neutral between sound toggles. Sound is on by default after each reboot, and the menu setting remains in effect throughout the game. Press Start (or fire) to begin. Each joystick steers its player's tank; fire buttons shoot. Player shots intercept and destroy enemy shots on collision. Stage kill counts and scores reset on each attempt; each player's score counts only points earned during that stage. Game Over appears if the base is hit or all active players lose their lives; defeat 20 enemies to clear a normal stage.