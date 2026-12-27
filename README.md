# Battle City mini-game

Arduino/PlatformIO Battle City mini-game targeting the red Raspberry Pi Pico 2 (RP2350) by default, with an optional ESP32-S3 environment. The Pico 2 build uses the working ST7789 240×320 SPI display in upright 320×240 landscape orientation: a centered 240×240 play area with 40-pixel sidebars for lives, stage, and remaining tanks. Frames are drawn to a 16-bit RAM canvas and sent in one transfer over SPI at 40 MHz; lower the SPI speed in `src/main.cpp` if the display shows artifacts. The ESP32-S3 environment retains its ILI9341 driver. The game supports one or two analog joysticks, buttons, and a passive buzzer, plus tank movement and shooting, brick/steel obstacles, enemy tanks, lives, and a protected base.

## Campaign and compact maps

The campaign has 50 stages. Stages 1–49 spawn at most 20 enemy tanks total (no replacements beyond that limit); stage 50 spawns one super boss with 20 hit points, faster shots, and movement toward the nearest living player or the headquarters when it is not armored. On stages 10, 20, 30, and 40, the final (20th) enemy is a mini-boss. Its forms step down from sniper to heavy, scout, and standard; it keeps moving between forms, and the stage counts it defeated only after the standard form is destroyed. Heavy form takes three hits, while the other forms take one each. Grenades do not affect mini-bosses or the stage-50 super boss. Defeating the stage's full enemy allotment leaves no enemy tanks on the battlefield. Defeating the super boss clears the campaign; starting again returns to stage 1. Every stage is generated deterministically from its stage number on a 17×18 tile grid, rather than storing 50 full maps. The active map is packed into 153 bytes of RAM (two 4-bit tile IDs per byte); the stage generator and stage number replace several kilobytes of static map data. Rebuilding the same stage always produces the same layout, and each stage has a distinct generated layout. Each stage adds `stage + 1` randomly selected destructible brick tiles to currently empty cells; tank spawn zones and the headquarters are excluded, and existing terrain is never overwritten.

Map tile IDs fit in four bits (two tile IDs per byte if serialized): `0` empty, `1` brick, `2` steel, `3` sand, `4` water, `5` bush, `6` headquarters, and `7` boundary. Bricks are destroyed by shells; steel is indestructible; water blocks tanks but shells pass over it; bushes are passable. Sand cannot be destroyed or block shells, and tanks can drive over it at 70% of their normal movement speed. Enemy tanks spawn along the top at columns `3`, `HEADQUARTERS_COLUMN`, and `STAGE_MAP_COLUMNS - 3`; players spawn at `HEADQUARTERS_COLUMN ± 3` near the bottom. The headquarters and player/enemy spawn cells are protected when terrain is generated.

Enemy types have different movement, armor, and firing behavior: standard tanks are balanced, scouts move quickly, heavy tanks are slow and take three hits, and snipers aim toward the nearest living player or unarmored headquarters and fire faster shells. The final super boss uses the same nearest-target rule; an armored headquarters is ignored, and if no player is alive it targets the unarmored headquarters. Heavy tanks begin appearing on stage 5 and snipers on stage 10. Destroyed enemies have a 25% chance to drop one randomly selected bonus at a random free map tile: a heart grants one life to its collector up to five; if the collector already has five lives, it gives one to the other player if they have fewer than five. Lives carry over between stages, and a player who has zero lives when a new stage begins starts that stage with three. Every player tank blinks and is invulnerable for 5 seconds after appearing at the start of a stage or respawning. The invulnerability bonus grants 30 seconds of protection to the collector, shown as a cyan glow around the tank instead of blinking. Armor turns the five tiles around the headquarters into steel for 60 seconds and then into bricks, and a grenade destroys all currently active regular enemies but does not affect bosses; grenade kills are credited to the player who collected it. Only one bonus can be present at a time. After either clearing a stage or losing it, a separate statistics screen animates each player's kills by tank class and boss hits one category at a time, then counts each player's score for that stage. Start/fire input is ignored until every counter is finished and the completed statistics frame has been displayed. After a clear, Start/fire advances to the next level; after a loss, it opens the existing Game Over menu to return to the title, retry, or choose any stage from 1 through 50. Regular enemy kills award 100 points for standard, 200 for scout, 300 for heavy, and 400 for sniper tanks. Each hit on a mini-boss or super boss awards 1000 points; scores reset whenever a stage starts, including retries, so each score is a per-stage total.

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
| Passive buzzer | GP22 |

The pictured 16-channel analog multiplexer lets both joysticks share the Pico 2's GP28 ADC input. Connect joystick 1 `VRx`/`VRy` to `C0`/`C1`, and joystick 2 `VRx`/`VRy` to `C2`/`C3`. Connect `SIG` to GP28; `S0` and `S1` to GP2 and GP3; tie `S2`, `S3`, and active-low `EN` to GND so channels `C0`–`C3` are selected. Power the module `VCC` from 3V3 and connect `GND` to common ground with the Pico and joysticks. Leave unused channels unconnected. Keep all joystick analog signals within 0–3.3 V.

Connect display `GND` to GND and `VCC` to 3V3. On this display, `SCL` and `SDA` are SPI clock and MOSI (not I²C); MISO is unused. Buttons connect their GPIO to GND when pressed (`INPUT_PULLUP` is used). The buzzer GPIO is intended for a small passive piezo; use a transistor driver for a larger buzzer. Verify module voltage requirements before powering it.

The `esp32s3` environment and its example wiring remain available for the previous board. Change the pin constants in `src/main.cpp` if your wiring differs.

## Build, test, and upload

```sh
pio run -e rpipico2
pio test -e native
pio run -e rpipico2 -t upload
pio device monitor -b 115200
```

To upload over USB, hold `BOOTSEL` while plugging in the Pico 2, then run the upload command; if `picotool` cannot find the board, copy `.pio/build/rpipico2/firmware.uf2` to the mounted `RPI-RP2` drive.

At boot, keep both sticks centered briefly; their rest positions are sampled to establish joystick centers. Joystick directions are inverted in software for both players (`up` moves down, `right` moves left, and vice versa). On the title screen, move joystick 1 up/down to choose one or two players and press Start (or fire) to begin. Each joystick steers its player's tank; fire buttons shoot. Player shots intercept and destroy enemy shots on collision. Stage kill counts and scores reset on each attempt; each player's score counts only points earned during that stage. Game Over appears if the base is hit or all active players lose their lives; defeat 20 enemies to clear a normal stage.