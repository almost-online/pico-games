# Battle City mini-game

Arduino/PlatformIO arcade games targeting the red Raspberry Pi Pico 2 (RP2350) by default, with an optional ESP32-S3 environment. The Pico 2 build uses the working ST7789 240×320 SPI display in upright 320×240 landscape orientation. Frames are drawn to a 16-bit RAM canvas and sent in one transfer over SPI at 40 MHz; lower the SPI speed in `src/app_platform.cpp` if the display shows artifacts. The ESP32-S3 environment retains its ILI9341 driver. The game library contains Battle City, Atomic Bomberman, Display Test, and Sound Test.

## ESP board selection and memory

- **Recommended and configured:** ESP32-S3 DevKitC-1 with the N16R8 module (16 MB flash, 8 MB PSRAM), built with `pio run -e esp32s3`. This is the ESP board profile already present in `platformio.ini`.
- The Pico 2 report (`8,464 B RAM`, `39,344 B flash`) is not a direct ESP requirement or a full measure of runtime RAM. The Pico firmware allocates a 320×240 RGB565 canvas dynamically (`153,600 B`); PlatformIO's static RAM summary does not include that heap allocation.
- The current ESP32-S3 path draws directly through the ILI9341 driver and does not allocate the Pico framebuffer, so PSRAM is not needed by this renderer. A compatible ESP32-S3 board with at least 4 MB flash and sufficient free GPIO can be suitable, but non-N16R8 modules need a matching PlatformIO board/flash configuration and verified pin mapping.
- A classic ESP32-WROOM-32 / ESP32 DevKit has enough on-chip memory in principle for the direct-to-display game, but the full game is **not configured or verified** for it. The current example pin map uses GPIO9–11 for the display and GPIO6–7 for joystick axes; those pins are reserved for flash on classic ESP32 modules. Remap both the display and controls to available GPIO/ADC pins before using that board. The `esp32dev` target currently builds only the standalone sound test.
- This project currently guarantees a full-game build target only for Pico 2 and the configured ESP32-S3 profile. Confirm the exact board and its pinout before buying or wiring another ESP variant.

## Screens

### Game library

![Game library screen](art/battlecity_launcher_1280x960.png)

### Title screen

![Battle City title screen](art/battlecity_title_1280x960.png)

### Stage 6 gameplay

![Battle City Stage 6 gameplay](art/battlecity_stage6_1280x960.png)

Both previews are rendered at 1280×960 and show the Pico 2 320×240 game layout scaled 4× without interpolation.

## Atomic Bomberman

- The game uses a generated 11×11 arena with six selectable starts: four near the corners, one centered at the top, and one centered at the bottom. The spawn tile and its four cardinal neighbors are always empty, so every participant has an immediate escape route.
- In the lobby, choose one or two human players, select P1/P2 spawn slots, then press Start or Fire. All remaining spawn slots are filled by CPU opponents. P1 uses joystick 1 and Fire 1; P2 uses joystick 2 and Fire 2. During the match, each participant only moves and places bombs.
- Matches last up to 2:20; the last surviving bomber wins. Bombs detonate after 1.8 seconds, destroy soft blocks, stop at hard walls, and can trigger chain reactions. CPU bomb placement is forbidden at cells where both grid coordinates are even; CPU players move more slowly and check for a route out before planting a bomb.
- Soft blocks have a 25% chance to reveal one of four bonuses: extra bomb capacity, increased blast range, faster movement, or a bomb trail that leaves bombs behind while moving. Bonuses and eliminations add to the participant's score; the results screen lists P1/P2 and every CPU score.
- Maximums: six bombs per participant, blast range eight cells, and 70 ms per movement step after speed upgrades.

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

The regular firmware opens a game library with `Battle City`, `Atomic Bomberman`, `Display Test`, and `Sound Test`. The display and sound tests are also available as standalone PlatformIO upload targets. The `esp32s3` environment and its example wiring remain available for the previous board. Change the pin constants in `src/app_platform.h` if your wiring differs.

### Test sound on a classic ESP32 (ESP-WROOM-32)

For a typical ESP32 development board with an ESP-WROOM-32 module, the standalone test uses the PlatformIO `esp32dev` profile and `GPIO18`. Connect only a small passive piezo between the pin labeled `18`/`GPIO18` and `GND` for direct testing. Do not connect a speaker or an active 3–24 V buzzer directly to the GPIO; use a suitable amplifier or transistor driver as described above. The separate `esp32s3-sound-test` environment remains available for ESP32-S3 boards.

Build/upload the sound test instead of the game with:

```sh
pio run -e esp32-sound-test -t upload
pio device monitor -b 115200
```

The test plays 440, 660, 880, and 1320 Hz tones followed by three on/off pulses and prints status over Serial. To restore the game library, upload the normal `esp32s3` environment.

## Firmware menu and source layout

- `src/main.cpp` owns the game-library menu and dispatches to the selected application.
- `src/app_platform.cpp` and `src/app_platform.h` initialize the shared display, joystick multiplexer, buttons, and buzzer.
- `src/games/battle_city.cpp` / `battle_city.h` contain the Battle City game.
- `src/games/atomic_bomberman.cpp` / `atomic_bomberman.h` implement the six-participant Bomberman match; `include/bomberman_logic.h` contains its map, spawn, blast, and bonus rules.
- `src/games/display_test.cpp` and `sound_test.cpp` provide selectable display and buzzer diagnostics; Start or either fire button returns to the library.
- Each normal board build includes all three applications. Standalone test-upload environments remain available for direct hardware diagnostics.

## Build, test, and upload

```sh
pio run -e rpipico2
pio test -e native
pio run -e rpipico2 -t upload
pio device monitor -b 115200
```

To upload over USB, hold `BOOTSEL` while plugging in the Pico 2, then run the upload command; if `picotool` cannot find the board, copy `.pio/build/rpipico2/firmware.uf2` to the mounted `RPI-RP2` drive.

At boot, keep both sticks centered briefly; their rest positions are sampled to establish joystick centers. The game library opens with **Battle City** selected; move joystick 1 up/down to choose **Battle City**, **Display Test**, or **Sound Test**, then press Start or either fire button to open the selection. Press Start or either fire button during either test to return to the library. During gameplay, hold Start and Player 1 Fire together for just under a second to return to the game library. Joystick directions are inverted in software for both players (`up` moves down, `right` moves left, and vice versa). On the Battle City title screen, move joystick 1 up/down to choose one or two players, or left/right to toggle `SOUND: ON/OFF`; return the stick to neutral between sound toggles. Sound is on by default after each reboot, and the menu setting remains in effect throughout the game. Press Start (or fire) to begin. Each joystick steers its player's tank; fire buttons shoot. Player shots intercept and destroy enemy shots on collision. Stage kill counts and scores reset on each attempt; each player's score counts only points earned during that stage. Game Over appears if the base is hit or all active players lose their lives; defeat 20 enemies to clear a normal stage.