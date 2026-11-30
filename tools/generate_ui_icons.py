#!/usr/bin/env python3
"""
Generates the launcher/app line icons used by the portrait UI kit.

Each icon is drawn with PIL at 4x resolution, downsampled for anti-aliasing,
quantised to 16 grey levels and packed 2 pixels per byte (first pixel in the
HIGH nibble - this is the icon format's own order, independent of the
display's framebuffer nibble order; UI::icon() unpacks it pixel by pixel).

Usage:
    python3 tools/generate_ui_icons.py            # writes src/ui/ui_icons.h
    python3 tools/generate_ui_icons.py --preview  # also writes ui_icons_preview.png
"""
import argparse
import math
import os

from PIL import Image, ImageChops, ImageDraw

SIZE = 96
SS = 4  # supersampling factor
S = SIZE * SS
STROKE = 6 * SS
OUT = os.path.join(os.path.dirname(__file__), "..", "src", "ui", "ui_icons.h")


def canvas():
    img = Image.new("L", (S, S), 255)
    return img, ImageDraw.Draw(img)


def rrect(d, box, r, width=STROKE, fill=None):
    d.rounded_rectangle([v * SS for v in box], radius=r * SS, outline=0, width=width, fill=fill)


def line(d, pts, width=STROKE):
    d.line([(x * SS, y * SS) for x, y in pts], fill=0, width=width, joint="curve")
    for x, y in (pts[0], pts[-1]):
        r = width / 2
        d.ellipse((x * SS - r, y * SS - r, x * SS + r, y * SS + r), fill=0)


def icon_book():
    img, d = canvas()
    # Open book: two pages meeting at a spine.
    line(d, [(48, 26), (48, 78)])
    d.polygon([(48 * SS, 26 * SS), (14 * SS, 18 * SS), (14 * SS, 70 * SS), (48 * SS, 78 * SS)], outline=0)
    line(d, [(48, 26), (14, 18), (14, 70), (48, 78)])
    line(d, [(48, 26), (82, 18), (82, 70), (48, 78)])
    for i, y in enumerate((34, 44, 54)):
        line(d, [(22, y - 4 + i), (40, y + i)], width=3 * SS)
        line(d, [(56, y + i), (74, y - 4 + i)], width=3 * SS)
    return img


def icon_bookmark():
    img, d = canvas()
    pts = [(28, 12), (68, 12), (68, 84), (48, 66), (28, 84), (28, 12)]
    line(d, pts)
    line(d, [(38, 30), (58, 30)], width=4 * SS)
    return img


def icon_image():
    img, d = canvas()
    rrect(d, (10, 18, 86, 78), 8)
    d.ellipse((60 * SS, 28 * SS, 72 * SS, 40 * SS), fill=0)
    line(d, [(18, 70), (38, 46), (52, 60), (62, 50), (78, 70)], width=5 * SS)
    return img


def icon_folder():
    img, d = canvas()
    line(d, [(10, 26), (10, 78), (86, 78), (86, 32), (46, 32), (38, 22), (14, 22), (10, 26)])
    line(d, [(10, 40), (86, 40)], width=4 * SS)
    return img


def icon_calculator():
    img, d = canvas()
    rrect(d, (20, 10, 76, 86), 8)
    rrect(d, (28, 18, 68, 34), 3, width=4 * SS)
    for row in range(3):
        for col in range(3):
            cx = 32 + col * 16
            cy = 48 + row * 13
            d.rounded_rectangle(((cx - 5) * SS, (cy - 4) * SS, (cx + 5) * SS, (cy + 4) * SS), radius=2 * SS, fill=0)
    return img


def icon_settings():
    img, d = canvas()
    cx, cy = 48 * SS, 48 * SS
    teeth = 8
    pts = []
    for i in range(teeth * 4):
        a = 2 * math.pi * i / (teeth * 4)
        r = 38 if (i % 4) in (0, 1) else 29
        pts.append((cx + r * SS * math.cos(a), cy + r * SS * math.sin(a)))
    d.polygon(pts, fill=0)
    r = 22 * SS
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    r = 12 * SS
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=0, width=STROKE)
    return img


def icon_bluetooth():
    img, d = canvas()
    line(d, [(30, 30), (66, 64), (48, 82), (48, 14), (66, 32), (30, 66)])
    return img


def icon_sleep():
    img, d = canvas()
    # Crescent moon with two small stars.
    r = 34 * SS
    cx, cy = 44 * SS, 52 * SS
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=0)
    r2 = 30 * SS
    cx2, cy2 = 62 * SS, 38 * SS
    d.ellipse((cx2 - r2, cy2 - r2, cx2 + r2, cy2 + r2), fill=255)
    for sx, sy, sr in ((68, 30, 5), (80, 46, 3)):
        d.ellipse(((sx - sr) * SS, (sy - sr) * SS, (sx + sr) * SS, (sy + sr) * SS), fill=0)
    return img


def icon_ship():
    img, d = canvas()
    # Three-masted clipper under sail.
    hull = [(8, 70), (88, 70), (78, 84), (20, 84)]
    d.polygon([(x * SS, y * SS) for x, y in hull], fill=0)
    for mx, top in ((30, 16), (50, 8), (70, 18)):
        line(d, [(mx, top), (mx, 70)], width=4 * SS)
    sails = [
        [(18, 22), (42, 22), (40, 38), (20, 38)], [(17, 42), (43, 42), (41, 62), (19, 62)],
        [(38, 14), (62, 14), (60, 32), (40, 32)], [(37, 36), (63, 36), (61, 62), (39, 62)],
        [(60, 24), (80, 24), (78, 40), (62, 40)], [(59, 44), (81, 44), (79, 62), (61, 62)],
    ]
    for sail in sails:
        d.polygon([(x * SS, y * SS) for x, y in sail], fill=255, outline=0)
        d.line([(x * SS, y * SS) for x, y in sail + [sail[0]]], fill=0, width=3 * SS)
    line(d, [(88, 70), (94, 52)], width=3 * SS)  # bowsprit
    line(d, [(94, 52), (70, 18)], width=2 * SS)  # jib stay
    return img


def icon_lighthouse():
    img, d = canvas()
    tower = [(38, 82), (58, 82), (54, 30), (42, 30)]
    d.polygon([(x * SS, y * SS) for x, y in tower], fill=255)
    line(d, tower + [tower[0]], width=4 * SS)
    for y0 in (44, 58, 70):
        d.rectangle((40 * SS, y0 * SS, 56 * SS, (y0 + 5) * SS), fill=0)
    rrect(d, (40, 16, 56, 30), 2, width=4 * SS)
    d.polygon([(38 * SS, 16 * SS), (58 * SS, 16 * SS), (48 * SS, 6 * SS)], fill=0)
    for (x1, y1, x2, y2) in ((60, 22, 90, 12), (60, 26, 92, 28), (36, 22, 6, 12), (36, 26, 4, 28)):
        line(d, [(x1, y1), (x2, y2)], width=3 * SS)
    line(d, [(10, 86), (86, 86)], width=4 * SS)
    return img


def icon_key():
    img, d = canvas()
    r = 18 * SS
    cx, cy = 28 * SS, 48 * SS
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=0, width=STROKE)
    line(d, [(46, 48), (88, 48)])
    line(d, [(74, 48), (74, 62)])
    line(d, [(84, 48), (84, 60)])
    return img


def icon_games():
    img, d = canvas()
    # A die and a playing card.
    rrect(d, (12, 30, 52, 70), 8)
    for x, y in ((22, 40), (42, 60), (32, 50)):
        d.ellipse(((x - 4) * SS, (y - 4) * SS, (x + 4) * SS, (y + 4) * SS), fill=0)
    card = Image.new("L", (S, S), 255)
    cd = ImageDraw.Draw(card)
    cd.rounded_rectangle((56 * SS, 14 * SS, 86 * SS, 58 * SS), radius=5 * SS, outline=0, width=STROKE, fill=255)
    cd.polygon([(71 * SS, 26 * SS), (79 * SS, 36 * SS), (71 * SS, 46 * SS), (63 * SS, 36 * SS)], fill=0)
    card = card.rotate(-15, resample=Image.BICUBIC, fillcolor=255, center=(71 * SS, 36 * SS))
    img.paste(ImageChops.darker(img, card), (0, 0))
    return img


def icon_todo():
    img, d = canvas()
    # Checklist: three ticked/unticked boxes with lines.
    for i, y in enumerate((16, 40, 64)):
        rrect(d, (12, y, 30, y + 18), 3, width=4 * SS)
        line(d, [(40, y + 9), (86, y + 9)], width=5 * SS)
        if i < 2:
            line(d, [(15, y + 9), (20, y + 14), (32, y - 2)], width=4 * SS)
    return img


def icon_calendar():
    img, d = canvas()
    rrect(d, (10, 18, 86, 84), 8)
    d.rectangle((10 * SS, 18 * SS, 86 * SS, 36 * SS), fill=0)
    d.rounded_rectangle((10 * SS, 18 * SS, 86 * SS, 36 * SS), radius=8 * SS, fill=0)
    for x in (30, 66):
        line(d, [(x, 10), (x, 24)], width=5 * SS)
    for row in range(3):
        for col in range(4):
            cx = 22 + col * 17
            cy = 48 + row * 12
            d.rectangle(((cx - 4) * SS, (cy - 3) * SS, (cx + 4) * SS, (cy + 3) * SS), fill=0)
    return img


def dot(d, x, y, r, fill=0):
    d.ellipse(((x - r) * SS, (y - r) * SS, (x + r) * SS, (y + r) * SS), fill=fill)


def ring(d, x, y, r, width=STROKE, fill=None):
    d.ellipse(((x - r) * SS, (y - r) * SS, (x + r) * SS, (y + r) * SS), outline=0, width=width, fill=fill)


def poly(d, pts, fill=0):
    d.polygon([(x * SS, y * SS) for x, y in pts], fill=fill)


def icon_balloon():
    img, d = canvas()
    # Gas balloon with gores, netting lines and a boat-shaped car.
    ring(d, 48, 34, 28)
    d.arc((34 * SS, 6 * SS, 62 * SS, 62 * SS), 0, 360, fill=0, width=3 * SS)
    line(d, [(48, 6), (48, 62)], width=3 * SS)
    line(d, [(24, 48), (38, 74)], width=3 * SS)
    line(d, [(72, 48), (58, 74)], width=3 * SS)
    line(d, [(40, 60), (42, 74)], width=3 * SS)
    line(d, [(56, 60), (54, 74)], width=3 * SS)
    poly(d, [(32, 74), (64, 74), (58, 88), (38, 88)])
    return img


def icon_mountain():
    img, d = canvas()
    # A great peak with a snow cap, a lower shoulder and a summit pennant.
    line(d, [(6, 84), (36, 40), (46, 52), (60, 20), (90, 84), (6, 84)])
    poly(d, [(60, 20), (50, 43), (57, 38), (62, 46), (67, 38), (72, 46)])
    line(d, [(60, 20), (60, 6)], width=3 * SS)
    poly(d, [(60, 6), (74, 10), (60, 15)])
    line(d, [(26, 84), (40, 66), (50, 72)], width=3 * SS)
    return img


def icon_ziggurat():
    img, d = canvas()
    # Stepped temple tower with a central stair.
    for x0, x1, y0, y1 in ((8, 88, 66, 84), (22, 74, 46, 66), (36, 60, 28, 46)):
        rrect(d, (x0, y0, x1, y1), 1, width=5 * SS)
    poly(d, [(43, 84), (53, 84), (51, 28), (45, 28)])
    rrect(d, (42, 14, 54, 28), 1, width=4 * SS)
    return img


def icon_lander():
    img, d = canvas()
    # Lunar module: ascent stage, descent stage, splayed legs with footpads.
    rrect(d, (32, 12, 64, 38), 8)
    d.polygon([(42 * SS, 20 * SS), (54 * SS, 20 * SS), (48 * SS, 30 * SS)], fill=0)
    rrect(d, (24, 40, 72, 58), 2, fill=0)
    for sx in (-1, 1):
        cx = 48 + sx * 24
        line(d, [(cx, 50), (48 + sx * 38, 80)], width=5 * SS)
        line(d, [(48 + sx * 14, 58), (48 + sx * 34, 72)], width=3 * SS)
        line(d, [(48 + sx * 46, 82), (48 + sx * 30, 82)], width=5 * SS)
    poly(d, [(42, 58), (54, 58), (58, 68), (38, 68)])
    line(d, [(64, 14), (76, 6)], width=3 * SS)
    return img


def icon_cog():
    img, d = canvas()
    # Hanseatic cog: one mast, one square sail, castles fore and aft.
    poly(d, [(8, 60), (88, 60), (76, 82), (20, 82)])
    rrect(d, (8, 48, 26, 60), 1, width=4 * SS)
    rrect(d, (72, 50, 88, 60), 1, width=4 * SS)
    line(d, [(48, 6), (48, 60)], width=5 * SS)
    sail = [(26, 16), (70, 16), (66, 48), (30, 48)]
    poly(d, sail, fill=255)
    line(d, sail + [sail[0]], width=4 * SS)
    line(d, [(38, 17), (40, 47)], width=2 * SS)
    line(d, [(58, 17), (56, 47)], width=2 * SS)
    poly(d, [(48, 6), (60, 9), (48, 13)])
    return img


def icon_labyrinth():
    img, d = canvas()
    # A square maze with a way in at the bottom.
    line(d, [(42, 86), (10, 86), (10, 10), (86, 10), (86, 86), (54, 86)])
    line(d, [(54, 86), (54, 70), (70, 70), (70, 26), (26, 26), (26, 70), (40, 70)], width=5 * SS)
    line(d, [(40, 70), (40, 42), (56, 42), (56, 56)], width=5 * SS)
    return img


def icon_dig():
    img, d = canvas()
    # Steps cut down to a sealed tomb doorway, under the valley's pyramid peak.
    line(d, [(6, 40), (30, 40), (48, 10), (66, 40), (90, 40)], width=4 * SS)
    line(d, [(6, 52), (20, 52), (20, 62), (30, 62), (30, 72), (40, 72), (40, 86), (90, 86)])
    rrect(d, (54, 54, 80, 86), 2)
    line(d, [(67, 54), (67, 86)], width=3 * SS)
    dot(d, 67, 70, 5)
    return img


def icon_reversi():
    img, d = canvas()
    # Four squares of the board with two dark and two light discs.
    rrect(d, (8, 8, 88, 88), 6)
    line(d, [(48, 12), (48, 84)], width=3 * SS)
    line(d, [(12, 48), (84, 48)], width=3 * SS)
    dot(d, 28, 28, 13)
    dot(d, 68, 68, 13)
    ring(d, 68, 28, 13, width=4 * SS)
    ring(d, 28, 68, 13, width=4 * SS)
    return img


def icon_pegs():
    img, d = canvas()
    # The cross-shaped solitaire board, the centre hole empty.
    ring(d, 48, 48, 42, width=5 * SS)
    for r in range(5):
        for c in range(5):
            if (r in (0, 4) or c in (0, 4)) and not (r == 2 or c == 2):
                continue
            x, y = 22 + c * 13, 22 + r * 13
            if r == 2 and c == 2:
                ring(d, x, y, 4.5, width=2 * SS)
            else:
                dot(d, x, y, 4.5)
    return img


def icon_fifteen():
    img, d = canvas()
    # Sliding tiles in a tray, one space empty.
    rrect(d, (8, 8, 88, 88), 6)
    for r in range(3):
        for c in range(3):
            if r == 2 and c == 2:
                continue
            x, y = 16 + c * 22, 16 + r * 22
            fill = 0 if (r + c) % 2 == 0 else None
            rrect(d, (x, y, x + 20, y + 20), 3, width=3 * SS, fill=fill)
    return img


def icon_cards():
    img, d = canvas()
    # Two cards fanned: a face-down back and an ace.
    back = Image.new("L", (S, S), 255)
    bd = ImageDraw.Draw(back)
    bd.rounded_rectangle((18 * SS, 18 * SS, 54 * SS, 76 * SS), radius=5 * SS, outline=0, width=STROKE, fill=255)
    for i in range(5):
        y = (28 + i * 10) * SS
        bd.line((24 * SS, y, 48 * SS, y), fill=0, width=3 * SS)
    back = back.rotate(14, resample=Image.BICUBIC, fillcolor=255, center=(36 * SS, 76 * SS))
    img.paste(ImageChops.darker(img, back), (0, 0))
    front = Image.new("L", (S, S), 255)
    fd = ImageDraw.Draw(front)
    fd.rounded_rectangle((42 * SS, 20 * SS, 80 * SS, 80 * SS), radius=5 * SS, outline=0, width=STROKE, fill=255)
    fd.polygon([(61 * SS, 36 * SS), (72 * SS, 50 * SS), (61 * SS, 64 * SS), (50 * SS, 50 * SS)], fill=0)
    front = front.rotate(-10, resample=Image.BICUBIC, fillcolor=255, center=(61 * SS, 80 * SS))
    mask = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(mask)
    md.rounded_rectangle((42 * SS, 20 * SS, 80 * SS, 80 * SS), radius=5 * SS, fill=255)
    mask = mask.rotate(-10, resample=Image.BICUBIC, fillcolor=0, center=(61 * SS, 80 * SS))
    img.paste(front, (0, 0), mask)
    return img


def icon_dice():
    img, d = canvas()
    # Two dice showing five and two.
    rrect(d, (8, 34, 54, 80), 8)
    for x, y in ((19, 45), (43, 45), (31, 57), (19, 69), (43, 69)):
        dot(d, x, y, 4.5)
    die = Image.new("L", (S, S), 255)
    dd = ImageDraw.Draw(die)
    dd.rounded_rectangle((50 * SS, 12 * SS, 88 * SS, 50 * SS), radius=7 * SS, outline=0, width=STROKE, fill=255)
    for x, y in ((60, 22), (78, 40)):
        dd.ellipse(((x - 4.5) * SS, (y - 4.5) * SS, (x + 4.5) * SS, (y + 4.5) * SS), fill=0)
    mask = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(mask)
    md.rounded_rectangle((50 * SS, 12 * SS, 88 * SS, 50 * SS), radius=7 * SS, fill=255)
    die = die.rotate(12, resample=Image.BICUBIC, fillcolor=255, center=(69 * SS, 31 * SS))
    mask = mask.rotate(12, resample=Image.BICUBIC, fillcolor=0, center=(69 * SS, 31 * SS))
    img.paste(die, (0, 0), mask)
    return img


ICONS = [
    ("ICON_BOOK", icon_book),
    ("ICON_BOOKMARK", icon_bookmark),
    ("ICON_IMAGE", icon_image),
    ("ICON_FOLDER", icon_folder),
    ("ICON_CALCULATOR", icon_calculator),
    ("ICON_SETTINGS", icon_settings),
    ("ICON_BLUETOOTH", icon_bluetooth),
    ("ICON_SLEEP", icon_sleep),
    ("ICON_SHIP", icon_ship),
    ("ICON_LIGHTHOUSE", icon_lighthouse),
    ("ICON_KEY", icon_key),
    ("ICON_GAMES", icon_games),
    ("ICON_TODO", icon_todo),
    ("ICON_CALENDAR", icon_calendar),
    ("ICON_BALLOON", icon_balloon),
    ("ICON_MOUNTAIN", icon_mountain),
    ("ICON_ZIGGURAT", icon_ziggurat),
    ("ICON_LANDER", icon_lander),
    ("ICON_COG", icon_cog),
    ("ICON_LABYRINTH", icon_labyrinth),
    ("ICON_DIG", icon_dig),
    ("ICON_REVERSI", icon_reversi),
    ("ICON_PEGS", icon_pegs),
    ("ICON_FIFTEEN", icon_fifteen),
    ("ICON_CARDS", icon_cards),
    ("ICON_DICE", icon_dice),
]


def pack(img):
    small = img.resize((SIZE, SIZE), Image.LANCZOS)
    px = list(small.tobytes())
    out = bytearray()
    for i in range(0, len(px), 2):
        a = min(15, round(px[i] / 17))
        b = min(15, round(px[i + 1] / 17))
        out.append((a << 4) | b)
    return small, bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", action="store_true")
    args = ap.parse_args()

    blobs = []
    previews = []
    for name, fn in ICONS:
        small, data = pack(fn())
        blobs.append((name, data))
        previews.append(small)

    with open(OUT, "w") as f:
        f.write("// Generated by tools/generate_ui_icons.py - do not edit by hand.\n")
        f.write("#pragma once\n#include <stdint.h>\n\n")
        f.write("#define UI_ICON_SIZE %d\n\n" % SIZE)
        f.write("enum UIIconId {\n")
        for i, (name, _) in enumerate(blobs):
            f.write("    %s = %d,\n" % (name, i))
        f.write("    ICON_COUNT = %d\n};\n\n" % len(blobs))
        f.write("// 4-bit grey, first pixel in the high nibble, 15 = background.\n")
        f.write("extern const uint8_t g_uiIcons[%d][%d];\n\n" % (len(blobs), SIZE * SIZE // 2))
        f.write("#ifdef UI_ICONS_DEFINE_DATA\n")
        f.write("const uint8_t g_uiIcons[%d][%d] = {\n" % (len(blobs), SIZE * SIZE // 2))
        for name, data in blobs:
            f.write("  { // %s\n" % name)
            for i in range(0, len(data), 24):
                f.write("    " + ", ".join("0x%02X" % b for b in data[i:i + 24]) + ",\n")
            f.write("  },\n")
        f.write("};\n#endif\n")

    if args.preview:
        sheet = Image.new("L", (SIZE * len(previews), SIZE), 255)
        for i, p in enumerate(previews):
            sheet.paste(p, (i * SIZE, 0))
        sheet.save("ui_icons_preview.png")
    print("Wrote %s (%d icons)" % (os.path.normpath(OUT), len(blobs)))


if __name__ == "__main__":
    main()
