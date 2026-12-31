from pathlib import Path
import math
import re

from PIL import Image, ImageDraw


W, H = 1280, 960
SOURCE_W, SOURCE_H = 320, 240
SCALE = 4

BLACK = (0, 0, 0)
WHITE = (255, 255, 255)
RED = (255, 0, 0)
GREEN = (0, 255, 0)
BLUE = (0, 0, 255)
CYAN = (0, 255, 255)
MAGENTA = (255, 0, 255)
YELLOW = (255, 255, 0)
ORANGE = (255, 128, 0)
ILI9341_ORANGE = (255, 166, 0)
LIGHT_GREY = (191, 191, 191)
DARK_GREY = (64, 64, 64)

FONT_5X7 = {
    " ": ["00000", "00000", "00000", "00000", "00000", "00000", "00000"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["10010", "10010", "10010", "11111", "00010", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["01110", "10000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00001", "01110"],
    "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    ":": ["00000", "00100", "00100", "00000", "00100", "00100", "00000"],
    ".": ["00000", "00000", "00000", "00000", "00000", "00100", "00100"],
    ">": ["10000", "01000", "00100", "00010", "00100", "01000", "10000"],
    "/": ["00001", "00010", "00100", "01000", "10000", "00000", "00000"],
    "!": ["00100", "00100", "00100", "00100", "00100", "00000", "00100"],
    "©": ["01110", "10001", "10111", "10111", "10111", "10001", "01110"],
}
FONT_5X7.update({
    c: ["00000", "00000", "00000", "00000", "00000", "00000", "00000"]
    for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
})
FONT_5X7.update({
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "B": ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    "C": ["01111", "10000", "10000", "10000", "10000", "10000", "01111"],
    "D": ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "F": ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    "G": ["01111", "10000", "10000", "10111", "10001", "10001", "01111"],
    "H": ["10001", "10001", "10001", "11111", "10001", "10001", "10001"],
    "I": ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
    "J": ["00111", "00010", "00010", "00010", "10010", "10010", "01100"],
    "K": ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
    "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    "M": ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "P": ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    "Q": ["01110", "10001", "10001", "10001", "10101", "10010", "01101"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "U": ["10001", "10001", "10001", "10001", "10001", "10001", "01110"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    "W": ["10001", "10001", "10001", "10101", "10101", "10101", "01010"],
    "X": ["10001", "10001", "01010", "00100", "01010", "10001", "10001"],
    "Y": ["10001", "10001", "01010", "00100", "00100", "00100", "00100"],
    "Z": ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
})


def text(draw, x, y, value, color=WHITE, size=1, spacing=1):
    value = str(value).upper()
    cursor = x
    for char in value:
        pattern = FONT_5X7.get(char, FONT_5X7[" "])
        for row, bits in enumerate(pattern):
            for col, bit in enumerate(bits):
                if bit == "1":
                    draw.rectangle(
                        (cursor + col * size, y + row * size,
                         cursor + (col + 1) * size - 1, y + (row + 1) * size - 1),
                        fill=color,
                    )
        cursor += 6 * size + spacing


def next_map_random(state):
    state ^= (state << 13) & 0xffffffff
    state ^= state >> 17
    state ^= (state << 5) & 0xffffffff
    return state & 0xffffffff


def generate_stage(stage):
    columns, rows = 17, 18
    field = [[7 if row in (0, rows - 1) or column in (0, columns - 1) else 0
              for column in range(columns)] for row in range(rows)]
    hq_col = columns // 2
    hq_row = rows - 2
    player_left, player_right = hq_col - 3, hq_col + 3
    enemy_left, enemy_right = 3, columns - 3

    def reserved(row, column):
        if row == 1 and column in (player_left, hq_col, player_right, enemy_left, enemy_right):
            return True
        if row >= rows - 4 and column in (player_left, player_right):
            return True
        return row >= hq_row - 1 and hq_col - 1 <= column <= hq_col + 1

    state = (0x9E3779B9 ^ ((stage * 0x85EBCA6B) & 0xffffffff)) & 0xffffffff
    structure_count = (columns * rows) // 30 + stage % 5
    tiles = [1, 2, 3, 4, 5]
    for _ in range(structure_count):
        shape_roll = next_map_random(state)
        state = shape_roll
        center_col = 1 + (shape_roll % (columns - 2))
        center_row = 2 + ((shape_roll >> 8) % (rows - 5))
        shape = (shape_roll >> 16) % 4
        material = tiles[(shape_roll >> 20) % 5]
        for dy in range(4):
            for dx in range(4):
                included = (
                    (shape == 0 and dx < 2 and dy < 2)
                    or (shape == 1 and dy == 1)
                    or (shape == 2 and dx == 1)
                    or (shape == 3 and (dx == 1 or dy == 1))
                )
                row = center_row + dy - 1
                column = center_col + dx - 1
                if included and 1 < row < rows - 2 and 0 < column < columns - 1 and not reserved(row, column):
                    field[row][column] = material

    field[hq_row - 1][hq_col - 1] = 1
    field[hq_row - 1][hq_col] = 1
    field[hq_row - 1][hq_col + 1] = 1
    field[hq_row][hq_col] = 6

    candidates = []
    for row in range(1, rows - 1):
        for column in range(1, columns - 1):
            if field[row][column] == 0 and not reserved(row, column) and not (row == hq_row and column == hq_col):
                candidates.append((row, column))
    for remaining in range(len(candidates), 1, -1):
        state = next_map_random(state)
        selected = state % remaining
        candidates[remaining - 1], candidates[selected] = candidates[selected], candidates[remaining - 1]
    for row, column in candidates[:stage + 1]:
        field[row][column] = 1
    return field


def draw_tile(draw, x, y, tile, tile_size=13):
    if tile == 0:
        return
    if tile in (1,):
        draw.rectangle((x, y, x + tile_size - 1, y + tile_size - 1), fill=BLACK)
        draw.rectangle((x + 1, y + 1, x + 5, y + 5), fill=ORANGE)
        draw.rectangle((x + 7, y + 1, x + 11, y + 5), fill=ORANGE)
        draw.rectangle((x + 1, y + 7, x + 5, y + 11), fill=ORANGE)
        draw.rectangle((x + 7, y + 7, x + 11, y + 11), fill=ORANGE)
    elif tile in (2, 7):
        draw.rectangle((x, y, x + tile_size - 1, y + tile_size - 1), fill=LIGHT_GREY)
        draw.rectangle((x + 1, y + 1, x + 11, y + 11), outline=WHITE)
        draw.line((x + 2, y + 6, x + 9, y + 6), fill=DARK_GREY)
    elif tile == 3:
        draw.rectangle((x, y, x + tile_size - 1, y + tile_size - 1), fill=ORANGE)
        draw.line((x + 1, y + 4, x + 11, y + 4), fill=YELLOW)
        draw.line((x + 2, y + 8, x + 9, y + 8), fill=YELLOW)
    elif tile == 4:
        draw.rectangle((x, y, x + tile_size - 1, y + tile_size - 1), fill=BLUE)
        draw.line((x + 2, y + 4, x + 8, y + 4), fill=CYAN)
        draw.line((x + 4, y + 8, x + 9, y + 8), fill=CYAN)
    elif tile == 5:
        draw.rectangle((x, y, x + tile_size - 1, y + tile_size - 1), fill=BLACK)
        draw.ellipse((x + 1, y + 2, x + 7, y + 8), fill=GREEN)
        draw.ellipse((x + 5, y + 2, x + 11, y + 8), fill=GREEN)
        draw.ellipse((x + 3, y + 6, x + 9, y + 12), fill=GREEN)
    elif tile == 6:
        draw.rectangle((x, y, x + tile_size - 1, y + tile_size - 1), fill=BLACK)
        draw.polygon([(x + 1, y + 10), (x + 6, y + 1), (x + 10, y + 10)], fill=YELLOW)
        draw.rectangle((x + 4, y + 6, x + 7, y + 9), fill=RED)


def draw_tank(draw, x, y, color, direction="up", protected=False):
    draw.rectangle((x, y, x + 9, y + 9), fill=color)
    draw.rectangle((x + 2, y + 2, x + 7, y + 7), fill=BLACK)
    draw.rectangle((x + 4, y + 4, x + 5, y + 5), fill=color)
    if direction == "up":
        draw.rectangle((x + 4, y - 2, x + 5, y + 5), fill=color)
    elif direction == "down":
        draw.rectangle((x + 4, y + 6, x + 5, y + 12), fill=color)
    elif direction == "left":
        draw.rectangle((x - 3, y + 4, x + 5, y + 5), fill=color)
    else:
        draw.rectangle((x + 7, y + 4, x + 12, y + 5), fill=color)
    if protected:
        draw.rectangle((x - 2, y - 2, x + 11, y + 11), outline=CYAN)
        draw.rectangle((x - 4, y - 4, x + 13, y + 13), outline=CYAN)


def draw_launcher():
    menu_background = (8, 8, 8)
    menu_panel = (16, 20, 16)
    menu_selected = (33, 36, 41)
    menu_accent = (255, 255, 0)
    menu_mint = (123, 255, 123)
    muted = (189, 190, 189)
    dim = (132, 130, 132)
    border = (49, 52, 49)
    brick = (165, 32, 41)
    brick_highlight = (214, 81, 49)

    image = Image.new("RGB", (SOURCE_W, SOURCE_H), menu_background)
    draw = ImageDraw.Draw(image)
    draw.rectangle((0, 0, SOURCE_W - 1, 2), fill=menu_accent)

    def tank_icon(x, y, color, scale):
        draw.rectangle((x, y, x + 3 * scale - 1, y + 8 * scale - 1), fill=color)
        draw.rectangle((x + 9 * scale, y, x + 12 * scale - 1,
                        y + 8 * scale - 1), fill=color)
        draw.rectangle((x + 3 * scale, y + scale, x + 9 * scale - 1,
                        y + 7 * scale - 1), fill=color)
        draw.rectangle((x + 5 * scale, y + 3 * scale, x + 9 * scale - 1,
                        y + 6 * scale - 1), fill=menu_background)
        draw.rectangle((x + 7 * scale, y + 2 * scale, x + 9 * scale - 1,
                        y + 6 * scale - 1), fill=menu_accent)
        draw.rectangle((x + 8 * scale, y - scale, x + 10 * scale - 1,
                        y + 4 * scale - 1), fill=color)
        draw.rectangle((x + 8 * scale, y - scale, x + 10 * scale - 1,
                        y - 1), fill=menu_accent)
        draw.line((x + 3 * scale, y + 2 * scale, x + 8 * scale,
                   y + 2 * scale), fill=menu_background)
        draw.line((x + 3 * scale, y + 6 * scale, x + 8 * scale,
                   y + 6 * scale), fill=menu_background)

    tank_icon(14, 19, menu_mint, 2)
    text(draw, 46, 15, "BATTLE CITY", menu_accent, 2, spacing=0)
    text(draw, 47, 36, "ARCADE  /  GAME SELECT", muted, 1, spacing=0)
    draw.line((12, 54, SOURCE_W - 13, 54), fill=border)

    apps = ("BATTLE CITY", "ATOMIC BOMBERMAN", "TRON", "TETRIS",
            "COMBAT / TANK PONG", "MAZE RUNNER", "SETTINGS")
    descriptions = ("ARCADE CAMPAIGN", "BOMBS / 6 PLAYERS", "LIGHT CYCLES / 4P",
                    "PUZZLE / DUEL 2P", "RICOCHET / 2P", "RACE / CAT & MOUSE",
                    "OPTIONS / TESTS")
    row_height = 34
    row_gap = 4
    first_y = 62
    menu_x = 12
    menu_width = SOURCE_W - 114
    visible_apps = min(4, len(apps))
    for index in range(visible_apps):
        app = apps[index]
        y = first_y + index * (row_height + row_gap)
        selected = index == 0
        radius = 5
        fill = menu_selected if selected else menu_panel
        draw.rounded_rectangle((menu_x, y, menu_x + menu_width - 1,
                                y + row_height - 1), radius, fill=fill,
                               outline=menu_accent if selected else border)
        if selected:
            draw.rounded_rectangle((menu_x + 3, y + 7, menu_x + 5,
                                    y + row_height - 8), 1, fill=menu_accent)

        icon_x = menu_x + 12
        icon_y = y + (row_height - 17) // 2
        icon_color = menu_accent if selected else muted
        if index == 0:
            tank_icon(icon_x, icon_y + 3, icon_color, 1)
        elif index == 1:
            draw.ellipse((icon_x + 2, icon_y + 4, icon_x + 14, icon_y + 16),
                         outline=icon_color)
            draw.line((icon_x + 10, icon_y + 4, icon_x + 14, icon_y + 1),
                      fill=icon_color)
            draw.ellipse((icon_x + 13, icon_y - 1, icon_x + 17, icon_y + 3),
                         fill=(255, 0, 0))
            draw.polygon(((icon_x + 2, icon_y + 15), (icon_x + 5, icon_y + 12),
                          (icon_x + 6, icon_y + 17)), fill=(255, 128, 0))
        elif index == 2:
            draw.ellipse((icon_x + 2, icon_y + 1, icon_x + 16, icon_y + 15),
                         outline=icon_color)
            draw.line((icon_x + 3, icon_y + 8, icon_x + 14, icon_y + 8),
                      fill=menu_background)
            draw.rectangle((icon_x + 6, icon_y + 6, icon_x + 12, icon_y + 10),
                           fill=icon_color)
            draw.rectangle((icon_x + 8, icon_y + 7, icon_x + 10, icon_y + 8),
                           fill=WHITE)
        elif index == 3:
            draw.rectangle((icon_x + 2, icon_y + 2, icon_x + 15, icon_y + 5),
                           fill=icon_color)
            draw.rectangle((icon_x + 7, icon_y + 5, icon_x + 10, icon_y + 14),
                           fill=icon_color)
            draw.line((icon_x + 3, icon_y + 2, icon_x + 14, icon_y + 2),
                      fill=WHITE)
        elif index == 4:
            tank_icon(icon_x + 3, icon_y + 4, icon_color, 1)
            draw.ellipse((icon_x + 14, icon_y + 1, icon_x + 18, icon_y + 5),
                         fill=menu_accent)
        else:
            draw.ellipse((icon_x + 3, icon_y + 2, icon_x + 15, icon_y + 14),
                         outline=icon_color)
            draw.ellipse((icon_x + 7, icon_y + 6, icon_x + 11, icon_y + 10),
                         fill=menu_background)
            draw.line((icon_x + 1, icon_y + 8, icon_x + 5, icon_y + 8),
                      fill=icon_color)
            draw.line((icon_x + 13, icon_y + 8, icon_x + 17, icon_y + 8),
                      fill=icon_color)
            draw.line((icon_x + 9, icon_y, icon_x + 9, icon_y + 4),
                      fill=icon_color)
            draw.line((icon_x + 9, icon_y + 12, icon_x + 9, icon_y + 16),
                      fill=icon_color)

        text(draw, menu_x + 40, y + 5, app,
             (255, 255, 255) if selected else muted, 1, spacing=0)
        text(draw, menu_x + 41, y + row_height - 10, descriptions[index],
             menu_mint if selected else dim, 1, spacing=0)

    panel_x = SOURCE_W - 88
    panel_y = first_y
    panel_width = 76
    panel_height = row_height * visible_apps + row_gap * (visible_apps - 1)
    draw.rounded_rectangle((panel_x, panel_y, panel_x + panel_width - 1,
                            panel_y + panel_height - 1), 7,
                           fill=menu_panel, outline=border)
    for brick_index in range(3):
        brick_x = panel_x + 9 + brick_index * 18
        brick_y = panel_y + panel_height - 19
        draw.rectangle((brick_x, brick_y, brick_x + 13, brick_y + 7),
                       fill=brick, outline=brick_highlight)
        draw.line((brick_x + 7, brick_y, brick_x + 7, brick_y + 3),
                  fill=brick_highlight)
    tank_icon(panel_x + panel_width // 2 - 6, panel_y + panel_height // 2 - 2,
              menu_mint, 1)
    draw.ellipse((panel_x + panel_width - 17, panel_y + 13,
                  panel_x + panel_width - 11, panel_y + 19), fill=menu_accent)

    footer_y = SOURCE_H - 20
    draw.line((12, footer_y - 5, SOURCE_W - 13, footer_y - 5), fill=border)
    text(draw, (SOURCE_W - 192) // 2, footer_y,
         "UP/DOWN SCROLL  START/FIRE OPEN", muted, 1, spacing=0)
    return image.resize((W, H), Image.Resampling.NEAREST)


def rgb565(value):
    return (((value >> 11) & 0x1F) * 255 // 31,
            ((value >> 5) & 0x3F) * 255 // 63,
            (value & 0x1F) * 255 // 31)


def bomberman_sprite(name):
    header = (Path(__file__).resolve().parents[1] / "include" / "sprites.h").read_text()
    match = re.search(
        rf"static const uint8_t {name}\[200\] = \{{(.*?)\}};", header, re.DOTALL)
    if match is None:
        raise ValueError(f"Sprite {name} was not found in include/sprites.h")
    packed = [int(value, 16) for value in re.findall(r"0x([0-9A-Fa-f]{2})", match.group(1))]
    if len(packed) != 200:
        raise ValueError(f"Sprite {name} contains {len(packed)} bytes instead of 200")
    return packed


def draw_bomberman_match():
    palette = [
        0x0000, 0x0000, 0xFFFF, 0x7BEF, 0xBDF7, 0x39E7, 0xA280, 0xD462,
        0x6140, 0xF800, 0xFD20, 0xFFE0, 0x03EF, 0xFBE0, 0x8410, 0xFFFF,
    ]
    player_colors = [0xFFFF, 0x07E0, 0x04FF, 0xF81F, 0xF800, 0xFFE0]
    sprites = {
        name: bomberman_sprite(name)
        for name in ("SPR_WALL", "SPR_CRATE", "SPR_BOMB", "SPR_PLAYER")
    }

    def next_random(state):
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        return state & 0xFFFFFFFF

    width, height = 15, 11
    spawn_points = ((1, 1), (13, 1), (1, 9), (13, 9), (7, 1), (7, 9))
    field = [[0 for _ in range(width)] for _ in range(height)]
    candidates = []
    for y in range(height):
        for x in range(width):
            protected = any(
                (x, y) in ((sx, sy), (sx + dx, sy), (sx + 2 * dx, sy),
                           (sx + 2 * dx, sy + dy))
                for sx, sy in spawn_points
                for dx, dy in ((1 if sx == 1 or sx == 7 else -1,
                                1 if sy == 1 else -1),)
            )
            if x == 0 or y == 0 or x == width - 1 or y == height - 1 or (
                    x % 2 == 0 and y % 2 == 0):
                field[y][x] = 2
            elif not protected:
                candidates.append((x, y))

    state = 0xB04B3A
    crate_count = len(candidates) * 75 // 100
    for index in range(crate_count):
        state = next_random(state)
        selected = index + state % (len(candidates) - index)
        candidates[index], candidates[selected] = candidates[selected], candidates[index]
        x, y = candidates[index]
        field[y][x] = 1

    image = Image.new("RGB", (SOURCE_W, SOURCE_H), rgb565(0x0841))
    draw = ImageDraw.Draw(image)
    field_x = (SOURCE_W - width * 20) // 2
    field_y = SOURCE_H - height * 20

    def draw_sprite(x, y, sprite_name, dynamic_color=0xFFFF):
        sprite = sprites[sprite_name]
        for row in range(20):
            for column in range(20):
                packed = sprite[row * 10 + column // 2]
                color_index = packed >> 4 if column % 2 == 0 else packed & 0x0F
                if color_index:
                    color = dynamic_color if color_index == 15 else palette[color_index]
                    draw.point((x + column, y + row), fill=rgb565(color))

    for y in range(height):
        for x in range(width):
            px, py = field_x + x * 20, field_y + y * 20
            if field[y][x] == 2:
                draw_sprite(px, py, "SPR_WALL")
            elif field[y][x] == 1:
                draw_sprite(px, py, "SPR_CRATE")
            else:
                floor = 0x2104 if (x + y) & 1 else 0x18E3
                draw.rectangle((px, py, px + 19, py + 19), fill=rgb565(floor))
                draw.rectangle((px, py, px + 19, py + 19), outline=rgb565(0x2945))

    # Show a mid-match frame with six participants and several active bombs.
    for x, y in ((2, 1), (12, 1), (2, 9), (12, 9)):
        draw_sprite(field_x + x * 20, field_y + y * 20, "SPR_BOMB")
    for player, (x, y) in enumerate(spawn_points):
        draw_sprite(field_x + x * 20, field_y + y * 20, "SPR_PLAYER",
                    player_colors[player])

    text(draw, 12, 4, "P1: ", WHITE, 1, spacing=0)
    text(draw, 36, 4, "0", WHITE, 1, spacing=0)
    text(draw, 42, 4, " P2: ", WHITE, 1, spacing=0)
    text(draw, 72, 4, "0", WHITE, 1, spacing=0)
    text(draw, (SOURCE_W - 54) // 2, 4, "TIME 2:30", YELLOW, 1, spacing=0)
    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_tron_match():
    background = rgb565(0x0008)
    grid_color = rgb565(0x0842)
    cyan = rgb565(0x07FF)
    orange = rgb565(0xFD20)
    green = rgb565(0x07E0)
    magenta = rgb565(0xF81F)
    yellow = rgb565(0xFFE0)
    white = rgb565(0xFFFF)
    red = rgb565(0xF800)
    player_colors = (cyan, orange, green, magenta)

    image = Image.new("RGB", (SOURCE_W, SOURCE_H), background)
    draw = ImageDraw.Draw(image)

    def line_cells(start, end):
        x1, y1 = start
        x2, y2 = end
        step_x = 0 if x1 == x2 else (1 if x2 > x1 else -1)
        step_y = 0 if y1 == y2 else (1 if y2 > y1 else -1)
        length = max(abs(x2 - x1), abs(y2 - y1))
        return [(x1 + step_x * step, y1 + step_y * step)
                for step in range(length + 1)]

    paths = (
        (((6, 27), (28, 27), (28, 18), (32, 18)), "right"),
        (((68, 27), (49, 27), (49, 34), (45, 34)), "left"),
        (((37, 6), (37, 17), (44, 17), (44, 22), (41, 22)), "left"),
        (((37, 48), (37, 40), (43, 40), (43, 43)), "down"),
    )

    draw.rectangle((10, 20, 309, 239), fill=background)
    for x in range(10, 311, 4):
        draw.line((x, 20, x, 239), fill=grid_color)
    for y in range(20, 241, 4):
        draw.line((10, y, 309, y), fill=grid_color)
    draw.rectangle((9, 19, 310, 239), outline=cyan)

    for player_id, (waypoints, _) in enumerate(paths):
        trail = []
        for start, end in zip(waypoints, waypoints[1:]):
            segment = line_cells(start, end)
            trail.extend(segment if not trail else segment[1:])
        for x, y in trail:
            px, py = 10 + x * 4, 20 + y * 4
            draw.rectangle((px, py, px + 3, py + 3), fill=player_colors[player_id])
            draw.rectangle((px + 1, py + 1, px + 2, py + 2), fill=white)

    def draw_bike(player_id, cell_x, cell_y, direction):
        cx = 10 + cell_x * 4 + 2
        cy = 20 + cell_y * 4 + 2
        color = player_colors[player_id]
        if direction in ("up", "down"):
            x, y = cx - 3, cy - 4
            draw.rounded_rectangle((x, y, x + 5, y + 7), 2, fill=color)
            draw.rectangle((cx - 1, cy - 2, cx, cy + 1), fill=white)
            nose_y = y - 2 if direction == "up" else y + 8
            draw.line((cx, nose_y, cx, nose_y + 1), fill=white)
        else:
            x, y = cx - 4, cy - 3
            draw.rounded_rectangle((x, y, x + 7, y + 5), 2, fill=color)
            draw.rectangle((cx - 2, cy - 1, cx + 1, cy), fill=white)
            nose_x = x - 2 if direction == "left" else x + 8
            draw.line((nose_x, cy, nose_x + 1, cy), fill=white)

    for player_id, (waypoints, direction) in enumerate(paths):
        cell_x, cell_y = waypoints[-1]
        draw_bike(player_id, cell_x, cell_y, direction)

    def draw_powerup(cell_x, cell_y, kind):
        cx, cy = 10 + cell_x * 4 + 2, 20 + cell_y * 4 + 2
        if kind == "energy":
            draw.polygon(((cx, cy - 4), (cx + 4, cy), (cx, cy + 4)),
                         fill=yellow)
            draw.polygon(((cx, cy - 4), (cx - 4, cy), (cx, cy + 4)),
                         fill=yellow)
        elif kind == "phase":
            draw.polygon(((cx - 4, cy - 2), (cx + 4, cy), (cx - 4, cy + 2)),
                         fill=white)
            draw.line((cx - 4, cy - 3, cx - 4, cy + 2), fill=cyan)
        else:
            draw.line((cx - 3, cy - 3, cx + 3, cy + 3), fill=red)
            draw.line((cx + 3, cy - 3, cx - 3, cy + 3), fill=red)
            draw.point((cx, cy), fill=white)

    draw_powerup(53, 12, "energy")
    draw_powerup(22, 42, "phase")
    draw_powerup(60, 38, "eraser")

    draw.rectangle((0, 0, SOURCE_W - 1, 19), fill=rgb565(0x0000))
    text(draw, 10, 2, "P1:0", cyan, 1, spacing=0)
    draw.rectangle((34, 4, 75, 9), outline=cyan)
    draw.rectangle((35, 5, 74, 8), fill=cyan)
    text(draw, 137, 2, "ROUND 1", white, 1, spacing=0)
    text(draw, 234, 2, "P2:0", orange, 1, spacing=0)
    draw.rectangle((276, 4, 309, 9), outline=orange)
    draw.rectangle((277, 5, 308, 8), fill=orange)
    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_tetris_match():
    background = rgb565(0x0008)
    board_color = rgb565(0x0841)
    grid_color = rgb565(0x18C3)
    dim = rgb565(0x9CF3)
    cyan = rgb565(0x07FF)
    yellow = rgb565(0xFFE0)
    red = rgb565(0xF800)
    white = rgb565(0xFFFF)
    divider = rgb565(0x31A6)
    piece_colors = tuple(map(rgb565, (
        0x07FF, 0xFFE0, 0xA01F, 0x07E0, 0xF800, 0x249F, 0xFD20, 0x8410)))
    highlights = tuple(map(rgb565, (
        0xBFFF, 0xFFFF, 0xD85F, 0xBFEF, 0xFECF, 0x9D7F, 0xFEAF, 0xBDF7)))
    shadows = tuple(map(rgb565, (
        0x02D0, 0xA500, 0x500F, 0x03A0, 0x8000, 0x1018, 0xA200, 0x4208)))
    board_width, board_height, block_size = 10, 20, 11
    board_y = 12
    board_origins = (8, 202)

    image = Image.new("RGB", (SOURCE_W, SOURCE_H), background)
    draw = ImageDraw.Draw(image)
    base_x = ((0, 1, 2, 3), (1, 2, 1, 2), (1, 0, 1, 2),
              (1, 2, 0, 1), (0, 1, 1, 2), (0, 0, 1, 2), (2, 0, 1, 2))
    base_y = ((1, 1, 1, 1), (0, 0, 1, 1), (0, 1, 1, 1),
              (0, 0, 1, 1), (0, 0, 1, 1), (0, 1, 1, 1), (0, 1, 1, 1))

    def cells_for(piece_type, rotation, x, y):
        result = []
        for block in range(4):
            cx, cy = base_x[piece_type][block], base_y[piece_type][block]
            if piece_type != 1:
                for _ in range(rotation & 3):
                    cx, cy = 3 - cy, cx
            result.append((x + cx, y + cy))
        return result

    def block(x, y, piece_type, size=block_size, ghost=False):
        if ghost:
            draw.rectangle((x + 1, y + 1, x + size - 2, y + size - 2),
                           outline=shadows[piece_type])
            return
        fill = piece_colors[piece_type]
        draw.rectangle((x + 1, y + 1, x + size - 2, y + size - 2), fill=fill)
        draw.line((x + 1, y + 1, x + size - 2, y + 1),
                  fill=highlights[piece_type])
        draw.line((x + 1, y + 1, x + 1, y + size - 2),
                  fill=highlights[piece_type])
        draw.line((x + 1, y + size - 2, x + size - 2, y + size - 2),
                  fill=shadows[piece_type])
        draw.line((x + size - 2, y + 1, x + size - 2, y + size - 2),
                  fill=shadows[piece_type])

    def new_board(rows):
        board = [[0] * board_width for _ in range(board_height)]
        for y, row in rows.items():
            for x, piece_type in row.items():
                board[y][x] = piece_type + 1
        return board

    boards = (
        new_board({
            19: {0: 1, 1: 1, 2: 5, 3: 5, 5: 3, 6: 3, 7: 6, 8: 6, 9: 6},
            18: {0: 1, 1: 5, 3: 5, 4: 5, 5: 3, 6: 6, 8: 6, 9: 6},
            17: {1: 5, 2: 5, 4: 2, 5: 2, 6: 6, 7: 6, 9: 0},
            16: {0: 5, 1: 5, 5: 2, 6: 2, 8: 0, 9: 0},
            15: {0: 4, 1: 4, 7: 0, 8: 0, 9: 0},
            14: {0: 4, 9: 0},
        }),
        new_board({
            19: {0: 4, 1: 4, 2: 0, 3: 0, 4: 0, 6: 1, 7: 1, 8: 1, 9: 1},
            18: {0: 4, 1: 4, 2: 0, 4: 5, 5: 5, 6: 1, 7: 3, 8: 3, 9: 3},
            17: {0: 4, 2: 0, 3: 0, 4: 5, 5: 6, 6: 6, 7: 3, 9: 3},
            16: {0: 4, 1: 0, 2: 0, 5: 6, 6: 6, 8: 3, 9: 3},
            15: {0: 0, 1: 0, 8: 3, 9: 3},
        }),
    )
    current_pieces = ((2, 0, 3, 3), (6, 1, 3, 2))
    next_pieces = (1, 0)

    def can_place(board, piece_type, rotation, x, y):
        return all(0 <= cx < board_width and 0 <= cy < board_height and
                   board[cy][cx] == 0
                   for cx, cy in cells_for(piece_type, rotation, x, y))

    for player, origin_x in enumerate(board_origins):
        draw.rectangle((origin_x, board_y, origin_x + 109,
                        board_y + board_height * block_size - 1), fill=board_color)
        draw.rectangle((origin_x - 1, board_y - 1, origin_x + 110,
                        board_y + board_height * block_size), outline=dim)
        for x in range(1, board_width):
            px = origin_x + x * block_size
            draw.line((px, board_y, px, board_y + board_height * block_size - 1),
                      fill=grid_color)
        for y in range(1, board_height):
            py = board_y + y * block_size
            draw.line((origin_x, py, origin_x + board_width * block_size - 1, py),
                      fill=grid_color)

        board = boards[player]
        for y in range(board_height):
            for x in range(board_width):
                if board[y][x]:
                    block(origin_x + x * block_size, board_y + y * block_size,
                          board[y][x] - 1)

        piece_type, rotation, piece_x, piece_y = current_pieces[player]
        ghost_y = piece_y
        while can_place(board, piece_type, rotation, piece_x, ghost_y + 1):
            ghost_y += 1
        for x, y in cells_for(piece_type, rotation, piece_x, ghost_y):
            block(origin_x + x * block_size, board_y + y * block_size,
                  piece_type, ghost=True)
        for x, y in cells_for(piece_type, rotation, piece_x, piece_y):
            block(origin_x + x * block_size, board_y + y * block_size, piece_type)

        if player == 1:
            draw.rectangle((origin_x, board_y + 20 * block_size - 3,
                            origin_x + 3, board_y + 20 * block_size - 1), fill=red)

    hud_x, hud_width = 118, 84
    draw.rectangle((hud_x, 0, hud_x + hud_width - 1, SOURCE_H - 1), fill=background)
    draw.line((hud_x, 8, hud_x, SOURCE_H - 9), fill=divider)
    draw.line((hud_x + hud_width - 1, 8, hud_x + hud_width - 1,
               SOURCE_H - 9), fill=divider)
    text(draw, hud_x + 4, 8, "DUEL", yellow, 1, spacing=0)
    text(draw, hud_x + 4, 19, "WINS 2-1", yellow, 1, spacing=0)

    def draw_mini_piece(piece_type, y):
        for x_offset, y_offset in cells_for(piece_type, 0, 0, 0):
            block(hud_x + 31 + x_offset * 5, y + y_offset * 5,
                  piece_type, size=block_size)

    def draw_player_hud(label, y, piece_type, lines, level, score, color):
        text(draw, hud_x + 5, y, label, color, 1, spacing=0)
        draw_mini_piece(piece_type, y + 10)
        text(draw, hud_x + 4, y + 34, f"LINES {lines}", dim, 1, spacing=0)
        text(draw, hud_x + 4, y + 45, f"LVL {level}", dim, 1, spacing=0)
        text(draw, hud_x + 4, y + 56, "SCORE", dim, 1, spacing=0)
        text(draw, hud_x + 4, y + 67, str(score), white, 1, spacing=0)

    draw_player_hud("P1 NEXT", 31, next_pieces[0], 12, 2, 1840, cyan)
    draw.line((hud_x + 5, 107, hud_x + hud_width - 6, 107), fill=divider)
    draw_player_hud("P2 NEXT", 115, next_pieces[1], 9, 2, 1260, rgb565(0xFD20))
    text(draw, hud_x + 4, 218, "IN 2", red, 1, spacing=0)

    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_combat_match():
    background = rgb565(0x0008)
    arena = rgb565(0x0861)
    wall = rgb565(0x7BEF)
    wall_highlight = rgb565(0xBDF7)
    cyan = rgb565(0x07FF)
    red = rgb565(0xF800)
    green = rgb565(0x07E0)
    yellow = rgb565(0xFFE0)
    white = rgb565(0xFFFF)
    dim = rgb565(0x8410)

    image = Image.new("RGB", (SOURCE_W, SOURCE_H), background)
    draw = ImageDraw.Draw(image)
    draw.rectangle((10, 20, 309, 239), fill=wall)
    draw.rectangle((14, 24, 305, 235), fill=arena)
    draw.line((14, 24, 305, 24), fill=wall_highlight)
    obstacles = ((137, 48, 26, 42), (137, 130, 26, 42))
    for x, y, width, height in obstacles:
        px, py = 10 + x, 20 + y
        draw.rectangle((px, py, px + width - 1, py + height - 1), fill=wall)
        draw.line((px + 1, py + 1, px + width - 2, py + 1), fill=wall_highlight)
        draw.line((px + 1, py + 1, px + 1, py + height - 2), fill=wall_highlight)

    def point(cx, cy, angle, forward, side=0):
        radians = angle * math.pi / 16
        fx, fy = math.cos(radians), math.sin(radians)
        return (round(cx + fx * forward - fy * side),
                round(cy + fy * forward + fx * side))

    def tank(cx, cy, angle, color, airplane=False):
        if airplane:
            nose = point(cx, cy, angle, 10)
            wing_left = point(cx, cy, angle, -2, -11)
            wing_right = point(cx, cy, angle, -2, 11)
            draw.polygon((nose, wing_left, wing_right), fill=color)
            tail = point(cx, cy, angle, -8)
            draw.polygon((tail, point(cx, cy, angle, -4, -5),
                          point(cx, cy, angle, -4, 5)), fill=white)
            draw.line((cx, cy, nose[0], nose[1]), fill=white)
            return
        corners = (point(cx, cy, angle, 7, -5),
                   point(cx, cy, angle, 7, 5),
                   point(cx, cy, angle, -7, 5),
                   point(cx, cy, angle, -7, -5))
        draw.polygon(corners, fill=color, outline=white)
        muzzle = point(cx, cy, angle, 15)
        draw.line((cx, cy, muzzle[0], muzzle[1]), fill=yellow, width=2)
        draw.ellipse((cx - 3, cy - 3, cx + 3, cy + 3), outline=white, fill=yellow)

    tank(62, 130, 0, cyan)
    tank(270, 82, 16, green)

    # A two-bounce cyan volley with its short trail and bright wall sparks.
    draw.line((74, 130, 136, 130), fill=cyan, width=2)
    draw.line((136, 130, 136, 118), fill=dim, width=1)
    draw.rectangle((129, 128, 131, 130), fill=white)
    draw.ellipse((132, 125, 140, 133), outline=white)
    draw.line((133, 129, 139, 129), fill=yellow)
    draw.line((136, 126, 136, 132), fill=yellow)

    # An opposing shot and three small ammo-status pips per participant.
    draw.line((253, 83, 235, 83), fill=red, width=1)
    draw.rectangle((232, 81, 234, 83), fill=white)
    draw.rectangle((0, 0, SOURCE_W - 1, 19), fill=BLACK)
    text(draw, 8, 6, "P1: 04", cyan, 1, spacing=0)
    for pip in range(3):
        draw.ellipse((53 + pip * 8, 7, 57 + pip * 8, 11),
                     fill=cyan if pip < 2 else dim)
    text(draw, 127, 1, "TANK PONG", yellow, 1, spacing=0)
    text(draw, 151, 11, "1:24", white, 1, spacing=0)
    text(draw, 194, 6, "OPEN", white, 1, spacing=0)
    text(draw, 245, 6, "CPU: 03", green, 1, spacing=0)
    for pip in range(3):
        draw.ellipse((288 + pip * 7, 7, 292 + pip * 7, 11),
                     fill=green if pip == 0 else dim)
    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_title():
    image = Image.new("RGB", (SOURCE_W, SOURCE_H), BLACK)
    draw = ImageDraw.Draw(image)
    text(draw, 10, 8, "I-      00 HI- 20000", WHITE, 1, spacing=0)
    text(draw, 104, 35, "BATTLE", ILI9341_ORANGE, 3, spacing=0)
    text(draw, 122, 68, "CITY", ILI9341_ORANGE, 3, spacing=0)
    text(draw, 108, 112, "> 1 PLAYER", YELLOW, 1, spacing=0)
    text(draw, 108, 130, "  2 PLAYERS", YELLOW, 1, spacing=0)
    text(draw, 124, 148, "UP/DN: PLAYERS", WHITE, 1, spacing=0)
    text(draw, 126, 165, "STAGE 1 / 60", WHITE, 1, spacing=0)
    text(draw, 112, 182, "PRESS START TO PLAY", WHITE, 1, spacing=0)
    text(draw, 128, 202, "© 1985 NAMCO LTD.", WHITE, 1, spacing=0)
    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_stage(stage):
    image = Image.new("RGB", (SOURCE_W, SOURCE_H), BLACK)
    draw = ImageDraw.Draw(image)
    map_x = 49
    map_y = 3
    tile_size = 13
    field = generate_stage(stage)

    text(draw, 3, 28, "P1:", YELLOW, 1)
    text(draw, 3 + 3 * 6, 28, "3", WHITE, 1)
    text(draw, 3, 44, "P2:", CYAN, 1)
    text(draw, 3 + 3 * 6, 44, "3", WHITE, 1)
    text(draw, 283, 10, "STAGE", WHITE, 1)
    text(draw, 283, 28, str(stage), WHITE, 1)
    text(draw, 283, 52, "TANKS", ORANGE, 1)
    text(draw, 283, 68, "14", ORANGE, 1)
    draw.line((39, 0, 39, 239), fill=DARK_GREY)
    draw.line((279, 0, 279, 239), fill=DARK_GREY)

    for row in range(18):
        for column in range(17):
            draw_tile(draw, map_x + column * tile_size, map_y + row * tile_size, field[row][column])

    hq_col = 8
    hq_row = 16
    draw_tank(draw, map_x + (hq_col - 3) * tile_size + 1, map_y + 14 * tile_size + 1, YELLOW, "up", True)
    draw_tank(draw, map_x + (hq_col + 3) * tile_size + 1, map_y + 14 * tile_size + 1, CYAN, "up", True)
    draw_tank(draw, map_x + 3 * tile_size + 1, map_y + 1 * tile_size + 1, RED, "down")
    draw_tank(draw, map_x + 11 * tile_size + 1, map_y + 5 * tile_size + 1, ORANGE, "left")
    draw_tank(draw, map_x + 13 * tile_size + 1, map_y + 9 * tile_size + 1, LIGHT_GREY, "right")

    draw.rectangle((map_x + 7 * tile_size + 5, map_y + 10 * tile_size + 5,
                    map_x + 7 * tile_size + 8, map_y + 10 * tile_size + 8), fill=WHITE)
    draw.rectangle((map_x + 10 * tile_size + 5, map_y + 12 * tile_size + 5,
                    map_x + 10 * tile_size + 8, map_y + 12 * tile_size + 8), fill=WHITE)
    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_stats(stage):
    image = Image.new("RGB", (SOURCE_W, SOURCE_H), BLACK)
    draw = ImageDraw.Draw(image)

    text(draw, 67, 4, f"STAGE {stage} SCORE", YELLOW, 2)
    text(draw, 139, 27, "1 PLAYER", YELLOW, 1)
    text(draw, 227, 27, "2 PLAYER", CYAN, 1)

    labels = ["STANDARD", "SCOUT", "HEAVY", "SNIPER", "BOSS HITS"]
    colors = [RED, ORANGE, LIGHT_GREY, MAGENTA, GREEN]
    p1_counts = [6, 4, 3, 2, 1]
    p2_counts = [5, 3, 2, 1, 0]

    first_row_y = 43
    row_spacing = 25
    for row, (label, color) in enumerate(zip(labels, colors)):
        y = first_row_y + row * row_spacing
        draw.rectangle((8, y + 1, 19, y + 3), fill=color)
        draw.rectangle((8, y + 8, 19, y + 10), fill=color)
        draw.rectangle((10, y + 4, 18, y + 7), fill=color)
        draw.rectangle((13, y + 3, 16, y + 8), fill=color)
        draw.rectangle((16, y + 5, 22, y + 6), fill=color)
        draw.line((10, y + 2, 11, y + 2), fill=BLACK)
        draw.line((15, y + 2, 16, y + 2), fill=BLACK)
        text(draw, 28, y + 2, label, WHITE, 1)
        text(draw, 144, y + 2, str(p1_counts[row]), YELLOW, 1)
        text(draw, 232, y + 2, str(p2_counts[row]), CYAN, 1)

    score_y = first_row_y + 5 * row_spacing + 2
    text(draw, 70, score_y, "P1 SCORE: 5100", YELLOW, 1)
    text(draw, 170, score_y, "P2 SCORE: 3200", CYAN, 1)
    text(draw, 48, SOURCE_H - 14, "START: NEXT LEVEL", DARK_GREY, 1)
    return image.resize((W, H), Image.Resampling.NEAREST)


def main():
    output_dir = Path(__file__).resolve().parents[1] / "art"
    output_dir.mkdir(parents=True, exist_ok=True)
    launcher = draw_launcher()
    bomberman = draw_bomberman_match()
    tron = draw_tron_match()
    tetris = draw_tetris_match()
    combat = draw_combat_match()
    title = draw_title()
    stage = draw_stage(6)
    stats = draw_stats(6)
    launcher.save(output_dir / "battlecity_launcher_1280x960.png")
    bomberman.save(output_dir / "atomic_bomberman_deathmatch_1280x960.png")
    tron.save(output_dir / "tron_gameplay_1280x960.png")
    tetris.save(output_dir / "tetris_gameplay_1280x960.png")
    combat.save(output_dir / "combat_tank_pong_1280x960.png")
    title.save(output_dir / "battlecity_title_1280x960.png")
    stage.save(output_dir / "battlecity_stage6_1280x960.png")
    stats.save(output_dir / "battlecity_statistics_stage6_1280x960.png")
    print(output_dir / "battlecity_launcher_1280x960.png")
    print(output_dir / "atomic_bomberman_deathmatch_1280x960.png")
    print(output_dir / "tron_gameplay_1280x960.png")
    print(output_dir / "tetris_gameplay_1280x960.png")
    print(output_dir / "combat_tank_pong_1280x960.png")
    print(output_dir / "battlecity_title_1280x960.png")
    print(output_dir / "battlecity_stage6_1280x960.png")
    print(output_dir / "battlecity_statistics_stage6_1280x960.png")


if __name__ == "__main__":
    main()
