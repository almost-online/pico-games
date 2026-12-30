from pathlib import Path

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
    image = Image.new("RGB", (SOURCE_W, SOURCE_H), BLACK)
    draw = ImageDraw.Draw(image)
    text(draw, SOURCE_W // 2 - 66, 24, "GAME LIBRARY", YELLOW, 2, spacing=0)

    apps = ("BATTLE CITY", "DISPLAY TEST", "SOUND TEST")
    row_height = 28
    first_y = SOURCE_H // 2 - row_height
    for index, app in enumerate(apps):
        selected = index == 0
        prefix = "> " if selected else "  "
        color = GREEN if selected else WHITE
        text(draw, SOURCE_W // 2 - 68, first_y + index * row_height,
             prefix + app, color, 2, spacing=0)

    text(draw, SOURCE_W // 2 - 74, SOURCE_H - 32, "JOYSTICK: SELECT",
         CYAN, 1, spacing=0)
    text(draw, SOURCE_W // 2 - 74, SOURCE_H - 19, "START/FIRE: OPEN",
         CYAN, 1, spacing=0)
    return image.resize((W, H), Image.Resampling.NEAREST)


def draw_title():
    image = Image.new("RGB", (SOURCE_W, SOURCE_H), BLACK)
    draw = ImageDraw.Draw(image)
    text(draw, 10, 8, "I-      00 HI- 20000", WHITE, 1, spacing=0)
    text(draw, 104, 35, "BATTLE", ILI9341_ORANGE, 3, spacing=0)
    text(draw, 122, 68, "CITY", ILI9341_ORANGE, 3, spacing=0)
    text(draw, 108, 112, "> 1 PLAYER", YELLOW, 1, spacing=0)
    text(draw, 108, 130, "  2 PLAYERS", YELLOW, 1, spacing=0)
    text(draw, 112, 148, "SOUND: ", WHITE, 1, spacing=0)
    text(draw, 112 + 7 * 6, 148, "ON", GREEN, 1, spacing=0)
    text(draw, 106, 164, "UP/DN: PLAYERS L/R: SOUND", WHITE, 1, spacing=0)
    text(draw, 126, 181, "STAGE 1 / 60", WHITE, 1, spacing=0)
    text(draw, 112, 198, "PRESS START TO PLAY", WHITE, 1, spacing=0)
    text(draw, 128, 218, "© 1985 NAMCO LTD.", WHITE, 1, spacing=0)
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
    title = draw_title()
    stage = draw_stage(6)
    stats = draw_stats(6)
    launcher.save(output_dir / "battlecity_launcher_1280x960.png")
    title.save(output_dir / "battlecity_title_1280x960.png")
    stage.save(output_dir / "battlecity_stage6_1280x960.png")
    stats.save(output_dir / "battlecity_statistics_stage6_1280x960.png")
    print(output_dir / "battlecity_launcher_1280x960.png")
    print(output_dir / "battlecity_title_1280x960.png")
    print(output_dir / "battlecity_stage6_1280x960.png")
    print(output_dir / "battlecity_statistics_stage6_1280x960.png")


if __name__ == "__main__":
    main()
