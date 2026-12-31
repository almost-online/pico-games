# Battle City mini-game

Arduino/PlatformIO arcade games targeting only the Raspberry Pi Pico 2 (RP2350). The build uses the working ST7789 240×320 SPI display in upright 320×240 landscape orientation. Frames are drawn to a 16-bit RAM canvas and sent in one transfer over SPI at 40 MHz; lower the SPI speed in `src/app_platform.cpp` if the display shows artifacts. The game library contains Battle City, Atomic Bomberman, Tron, Tetris, Combat / Tank Pong, Maze Runner, and Settings; display and sound diagnostics are in Settings.

## Platform support

PlatformIO provides the `rpipico2` firmware target and a `native` environment for host-side logic tests.
## Screens

### Game library

![Game library screen](art/battlecity_launcher_1280x960.png)

### Title screen

![Battle City title screen](art/battlecity_title_1280x960.png)

### Stage 6 gameplay

![Battle City Stage 6 gameplay](art/battlecity_stage6_1280x960.png)

Screen previews are rendered at 1280×960 and show the Pico 2 320×240 game layout scaled 4× without interpolation.

The game library displays four enlarged entries at a time; use Up/Down to scroll through the list, which wraps from the final entry back to the first.

<details>
<summary>Atomic Bomberman — six-player arena game</summary>

## Atomic Bomberman

### Six-player Deathmatch

![Atomic Bomberman six-player Deathmatch gameplay](art/atomic_bomberman_deathmatch_1280x960.png)

Atomic Bomberman is a six-participant arena game with two modes: **Last Bomber**, where the last survivor wins, and **Deathmatch**, where the highest kill count wins after 2:30. Choose one or two human players and fill the remaining slots with bots. The generated arena combines destructible crates, permanent pillars, bombs, chain reactions, and collectible power-ups.

- The game uses a generated 15×11 arena of 20×20 px tiles (300×220 px), placed at (10, 20) on the 320×240 landscape display. Stone walls form the perimeter and interior pillars only where both grid coordinates are even. Six spawn points are at (1,1), (13,1), (1,9), (13,9), (7,1), and (7,9); each spawn has a guaranteed clear three-cell L-shaped route inward so players can escape the first bomb's blast line. Wooden crates fill 75% of the remaining eligible cells.
- In the setup screen, choose `LAST BOMBER` or `DEATHMATCH`, one or two human players, 0–4 bots, and the P1/P2 spawn slots, then press Start. A one-human match requires at least one bot, keeping the total between two and six participants. The 115×95 px spawn map shows six numbered 18×18 slots: cyan P1, green P2, orange CPU, and outlined gray unused slots. P1 uses joystick 1 and Fire 1; P2 uses joystick 2 and Fire 2. Participants can pass through each other but not through bombs; during the match, each participant only moves and places bombs.
- `LAST BOMBER` lasts up to 2:20 and ends when one participant remains. `DEATHMATCH` lasts 2:30, has no Sudden Death/arena shrink, and chooses the unique highest-kill participant when time expires. Eliminated players and bots respawn after 2 seconds at their original spawn with one bomb, one flame, and base speed; they blink with 3 seconds of invulnerability and can move away even if a bomb occupies their spawn. Kills, deaths, and score persist across respawns; only upgrades are reset. A tie for the highest kills ends in a draw. Once the match end condition is met, bombs/flames finish first; Deathmatch goes straight to results, while Last Bomber has a 10-second, no-new-bombs reward window to move and collect remaining power-ups.
- Bombs detonate after 1.8 seconds, destroy soft blocks, stop at hard walls, and can trigger chain reactions. A chain carries the initiating bomb's owner attribution through every triggered blast. In `DEATHMATCH`, opponent kills add one kill, self-kills subtract one kill (minimum zero), and deaths are counted; one or two collected bonuses are dropped nearby on death. Every 15 seconds, if fewer than 15 wooden crates remain, up to four are regenerated away from players and spawn zones; destroyed crates retain the existing power-up drop chance. CPU bomb placement is forbidden at cells where both grid coordinates are even; CPU players move more slowly and check for a route out before planting a bomb.
- Soft blocks have a 25% chance to reveal a power-up. Bomb adds capacity, Flame adds blast range, Skate increases movement speed, Kick lets movement push bombs, Line Bomb lays up to three bombs forward with the same bomb button, Trigger shortens that player's fuse to 0.7 seconds, Skull is a curse that slows movement and reduces blast range, and Bomb Trail leaves bombs behind while moving.
- Sprites in `include/sprites.h` are 20×20, packed at four bits per pixel with the left pixel in the high nibble; palette index 0 is transparent and index 15 is replaced by the participant's suit color. The six colors are white, green, blue, magenta, red, and yellow. Power-up icons use a red 18×18 frame and cyan background, with a purple background for Skull.
- Eliminations award 100 points, destroyed wooden crates award 5 points to the initiating bomb owner, and collected power-ups award 10–80 points by type. Players entering active flames are eliminated and the kill is credited to the initiating bomb owner. The results screen shows wide participant cards. `LAST BOMBER` shows score, `WINS`, and `WIN`/`OUT`; `DEATHMATCH` shows kills, deaths, wins, score, and the winner. A round winner receives a 500-point bonus and one win; wins persist across rounds until leaving and re-entering the game. Use left/right to choose `NEXT ROUND` or `SETUP`, then press Start. `SETUP` returns to mode/player-count selection; Fire is only for planting bombs during play. Numeric score/count fields use a custom unslashed zero glyph.
- Movement starts at 380 ms per cell (half the previous speed); each Skate bonus reduces the interval by 15 ms, down to 70 ms. Maximums: six bombs per participant and blast range eight cells.
- From any Bomberman screen, hold `Start` with either action button (`Fire 1` or `Fire 2`) for 5 seconds to force-return to the main game launcher. The held combo is reserved for exiting and does not confirm a menu choice or place bombs.

</details>

## Tron / Light Cycles

Tron is a four-participant light-cycle game that uses the shared ST7789, joystick multiplexer, buttons, and piezo HAL. The 300×220 px arena is represented by a 75×55 grid of 4×4 px cells; each cycle moves continuously and leaves a solid, player-colored trail. Larger 3×3-cell cycle markers improve visibility, and four corner spawn points keep participants farther apart. Players can turn at right angles, cannot reverse directly, and crash into the arena edge, obstacles, other cycles, or any trail. A collision trail flashes briefly and is then removed.

### Four-player gameplay

![Tron / Light Cycles four-player gameplay](art/tron_gameplay_1280x960.png)

This 4× preview shows a four-cycle round in progress, with the live round HUD, neon trails, and collectible power-ups.

- The setup screen selects `CLASSIC`, symmetric `OBSTACLES`, or `SHRINK`; 1–2 human players; 0–2 bots; speed; power-ups; and a first-to-5/10 series. A one-player match requires at least one bot so every round has at least two participants. P1 steers with joystick 1 and uses GP14 for action; P2 steers with joystick 2 and uses GP15. Start begins the countdown. Hold the action button for Turbo (1.7× speed while energy remains); a short press spends a Phase charge, when available, to jump over one cell and land two cells ahead.
- Cycles are cyan (P1), orange (P2), green (Bot 1), and magenta (Bot 2). The AI scores open space with a bounded 50-cell flood fill and avoids immediate dead ends; it can boost while approaching a rival in a parallel lane.
- `OBSTACLES` places rotationally symmetric blocks over 12% of the grid while protecting spawn lanes. `SHRINK` begins moving the arena boundary inward after 20 seconds, one cell per side every 1.5 seconds. Optional energy, phase-jump, and trail-eraser bonuses appear during play.
- A round winner earns one series win; the results screen offers the next round until the selected target is reached. Hold Start with either Fire button for 5 seconds from any Tron screen to return to the game library.

## Tetris / Head-to-Head

Tetris supports a one-player match against a CPU at four difficulty levels or a local two-player duel. Each participant has a separate 10×20 well rendered with 11×11 px blocks; the center column shows both next pieces, line/level/score counters, series wins, and pending garbage warnings. Both players receive the same deterministic seven-bag piece sequence.

### Two-player duel gameplay

![Tetris two-player duel gameplay](art/tetris_gameplay_1280x960.png)

This 4× preview shows both wells during a duel, with active pieces and landing guides, next-piece previews, scores, series wins, and an incoming-garbage warning.

- The setup screen selects `1P VS CPU` or `1P VS 2P`, `DUEL` or `MARATHON 2P`, CPU difficulty (`EASY`, `NORMAL`, `HARD`, `INSANE`), and a starting level from 1 to 10. Press Start (or Fire 1) to play; first to five round wins takes the series.
- Move the joystick left/right to shift pieces (DAS 220 ms, ARR 120 ms), hold down for soft drop (45 ms per row), push up fully for a one-shot hard drop, and tap the participant's Fire button to rotate clockwise. Hard drop rearms only after the stick returns to center. In local two-player mode, P1 uses joystick 1 / GP14 and P2 uses joystick 2 / GP15.
- In `DUEL`, a Double sends 1 garbage row, a Triple sends 2, and a Tetris sends 4. Incoming rows are queued until the receiver locks the current piece; each attack packet shares one hole, and the sender's attack first cancels queued incoming rows. A topped-out player loses the round. In `MARATHON 2P`, garbage attacks are disabled and the higher score wins when a well tops out.
- The CPU searches legal x positions and rotations, simulates landing/line clears, and scores board holes, aggregate height, unevenness, and cleared rows. Its piece moves and turns in visible, difficulty-dependent steps rather than teleporting.
- The result screen offers `NEXT ROUND` or `SETUP`; hold Start with either Fire button for five seconds to return to the game library from any Tetris screen. Game sounds can be disabled from Settings.

## Combat / Tank Pong

Combat is a two-player tank duel or a one-player match against a CPU, drawn in a retro vector-pixel style. Its 300×220 px arena uses AABB obstacle rectangles, while the independent collision and projectile logic lives in `include/combat_logic.h`.

### Tank Pong gameplay

![Combat / Tank Pong gameplay](art/combat_tank_pong_1280x960.png)

This 4× preview shows the Open Arena, live score/ammunition HUD, tanks, and a shell ricocheting from a central obstacle.

- The setup screen selects `1P VS CPU` or `1P VS 2P`, one of four maps (`OPEN`, `MAZE`, `RICOCHET`, `BUNKER`), one of four rulesets (`TANK PONG`, `DIRECT HIT`, `INVISIBLE`, `BIPLANES`), `DIRECT VECTOR` or `TANK STEERING`, and guided-shell steering. Matches end at 10 points or after 2:00; a timeout tie is a draw.
- In `DIRECT VECTOR`, the joystick selects one of four cardinal headings (diagonal input chooses its stronger axis) and scales forward speed. `TANK STEERING` rotates with left/right and drives forward/back with up/down. P1 uses joystick 1 / GP14; local P2 uses joystick 2 / GP15. Tap Fire to shoot; holding Fire for more than 350 ms lets the stick bend the latest active shell when guided shots are enabled.
- Each tank can have up to three shells in flight. A shell slot reloads 0.4 seconds after its shell disappears. `TANK PONG` shells bounce from the arena and AABB walls up to four times; a hit scores +1, or +2 after a bounce. `DIRECT HIT` shells disappear at walls and travel 1.5× faster. `INVISIBLE` tanks are revealed for 0.4 seconds when firing or hitting a wall. Biplanes fly continuously, wrap around the arena, and fire three-shot bursts.
- Hits start a one-second spin/explosion and respawn the tank at a safe random location away from its rival, with 1.5 seconds of blinking invulnerability. Enemy shells destroy each other on contact. The CPU raycasts forward and at ±35° to steer around walls and nearby shots, then checks direct and one-bounce shell paths when aiming.
- The HUD shows each side's score and three ammunition indicators, plus the selected map/mode and remaining time. Hold Start with either Fire button for five seconds from any Combat screen to force-return to the game library. Audio includes movement rumble, fire, rising ricochet tones, and hit/explosion sounds; it follows the Settings sound toggle.

## Maze Runner & Tag

Maze Runner is a two-player race or cat-and-mouse chase built on the shared display, joystick, buttons, and piezo HAL. Its independent logic and procedural map generator live in `include/maze_logic.h`; the odd-sized 29×21 grid uses 10×10 px tiles across a centered 290×210 px arena at (15, 25).

- The setup screen chooses `TREASURE RACE` or `CAT & MOUSE`, `1P VS CPU` or local `1P VS 2P`, CPU difficulty (`EASY`, `NORMAL`, `HARD`), and optional `FOG OF WAR`. The DFS maze generator removes 27% of candidate partitions to form loops and mirrors the race map around the central treasure, guaranteeing equal shortest-path distances from the opposite corner spawns.
- Move with the four joystick directions. The 8×8 px players move continuously in pixel steps, collide with maze walls, and automatically slide toward corridor centers when clipping a corner. P1 uses joystick 1 / GP14; local P2 uses joystick 2 / GP15. Hold Start with either Fire button for five seconds from any Maze screen to return to the game library.
- In `TREASURE RACE`, collect coins for +10 points and speed boosts, then reach the center treasure for +100 and a round win. First to five round wins takes the series. Tap Fire for a six-cell BFS compass pulse (1.2 seconds, five-second recharge).
- In `CAT & MOUSE`, play for 1:30: the mouse earns +10 each second and can collect coins; the cat moves 8% faster. A tag swaps roles, awards +50 to the tagger, and freezes the tagged player for two seconds. Mouse Fire places a temporary sticky trap behind it; Cat Fire starts a 0.4-second dash. The winner is the higher scorer at the timer, with ties recorded as draws.
- With fog enabled, only corridors within five cells of human players are lit. CPU opponents use BFS to route to the treasure, intercept the mouse, or choose escape routes; game sounds signal pickups, abilities, tags, and round results.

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

### Display and sound diagnostics

Select the display or sound diagnostic from **Settings** in the game library. The sound test cycles through 440, 660, 880, and 1320 Hz tones, then runs three on/off pulses. For direct testing, connect only a small passive piezo between GP22 and GND. For an active buzzer, use a transistor driver and external supply; for a speaker, use an amplifier rated for that speaker's impedance and power. Never connect a speaker or active buzzer directly to GP22.

The game library contains `Battle City`, `Atomic Bomberman`, `Tron`, `Tetris`, `Combat / Tank Pong`, and `Settings`. Settings provides the game sound toggle and display/sound diagnostics; selecting a diagnostic returns to Settings. Change the pin constants in `src/app_platform.h` if your Pico 2 wiring differs.

## Firmware menu and source layout

- `src/main.cpp` owns the game-library menu and dispatches to the selected application.
- `src/app_platform.cpp` and `src/app_platform.h` initialize the shared display, joystick multiplexer, buttons, and buzzer.
- `src/games/battle_city.cpp` / `battle_city.h` contain the Battle City game.
- `src/games/atomic_bomberman.cpp` / `atomic_bomberman.h` implement the six-participant Bomberman match; `include/bomberman_logic.h` contains its map, spawn, blast, and bonus rules.
- `src/games/tron.cpp` / `tron.h` implement the Tron setup, rendering, controls, and round screens; `include/tron_logic.h` contains its independent movement, collision, obstacle, power-up, shrink, and AI rules.
- `src/games/tetris.cpp` / `tetris.h` implement the Tetris setup, rendering, input, and results; `include/tetris_logic.h` contains the independent board, piece, garbage, scoring, and CPU rules, covered by `test/test_tetris_logic/`.
- `src/games/combat.cpp` / `combat.h` implement Combat setup, rendering, controls, sound, and results; `include/combat_logic.h` contains the independent AABB arena, movement, projectile, respawn, and CPU rules, covered by `test/test_combat_logic/`.
- `src/games/display_test.cpp` and `sound_test.cpp` provide selectable display and buzzer diagnostics; Start or either fire button returns to the library.
- The `rpipico2` environment builds all applications for Pico 2; `native` runs host-side logic tests. Display and sound diagnostics are available through Settings.

## Build, test, and upload

```sh
pio run -e rpipico2
pio test -e native
pio run -e rpipico2 -t upload
pio device monitor -b 115200
```

To upload over USB, hold `BOOTSEL` while plugging in the Pico 2, then run the upload command; if `picotool` cannot find the board, copy `.pio/build/rpipico2/firmware.uf2` to the mounted `RPI-RP2` drive.

At boot, keep both sticks centered briefly; their rest positions are sampled to establish joystick centers. The game library opens with **Battle City** selected; move joystick 1 up/down to choose a game or **Settings**, then press Start or either fire button to open it. Settings contains `SOUND: ON/OFF`, `DISPLAY TEST`, and `SOUND TEST`; select the sound row and press Start/fire or move left/right to toggle it. Game audio defaults to on at boot; the diagnostic sound test plays regardless of this setting. Choose `BACK` to return to the game library. After opening an app, release all buttons and center both sticks before the new screen accepts input. A diagnostic test returns to Settings when finished. During gameplay, hold Start and Player 1 Fire together for five seconds to return to the game library. Joystick directions are inverted in software for both players (`up` moves down, `right` moves left, and vice versa). On the Battle City title screen, move joystick 1 up/down to choose one or two players. Press Start (or fire) to begin. Each joystick steers its player's tank; fire buttons shoot. Player shots intercept and destroy enemy shots on collision. Stage kill counts and scores reset on each attempt; each player's score counts only points earned during that stage. Game Over appears if the base is hit or all active players lose their lives; defeat 20 enemies to clear a normal stage.