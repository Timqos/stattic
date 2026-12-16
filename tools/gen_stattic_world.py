#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""(2026-12-16, the owner) HOME 1-3's world: a big side-scrolling pixel scene. An astronaut walks right across a
planet; the land changes as he goes (moon dust, grass, a meadow, a forest, an alien garden), a house with its
antenna passes; stars, a moon, and what the knobs call: a comet, a UFO, a new land, a planet with the antenna's
signal. The art lives here as characters, one a pixel; each character a colour of PALETTE ('.' none). Sprites may
use the remappable characters 'p' (petals), 'X' 'Y' 'Z' (a canopy's light, mid, dark): the scene gives them a
variant's colours.

  tools/gen_stattic_world.py firmware/src/stattic_scene.h        the C header
  tools/gen_stattic_world.py --preview out.png                    every sprite, 6x, to look at
"""
import sys

PALETTE = {
    'k': (24, 22, 40),     # outline
    'W': (232, 232, 240),  # suit
    'w': (176, 180, 196),  # suit, shaded
    'g': (112, 116, 134),  # suit, dark; metal
    'b': (146, 146, 164),  # backpack
    'v': (28, 38, 86),     # visor
    'c': (140, 214, 255),  # visor glint; glass
    'o': (236, 132, 52),   # the theme's orange: a patch, lights
    'r': (226, 62, 62),    # red light
    'y': (250, 214, 92),   # yellow: flower hearts, lit windows
    'G': (70, 156, 72),    # leaf
    'h': (124, 204, 96),   # leaf, light
    'd': (36, 98, 52),     # leaf, dark
    'T': (118, 80, 50),    # trunk
    't': (84, 56, 36),     # trunk, dark
    'R': (128, 128, 146),  # rock
    'q': (86, 86, 104),    # rock, dark
    'L': (196, 198, 214),  # rock / crystal light
    'C': (104, 222, 238),  # crystal
    'n': (60, 148, 200),   # crystal, dark
    'H': (206, 196, 176),  # house wall
    'u': (160, 150, 132),  # house wall, shaded
    'F': (176, 72, 60),    # roof
    'f': (128, 50, 44),    # roof, dark
    'D': (92, 62, 42),     # door
    'p': (236, 110, 170),  # petals (remapped)
    'X': (124, 204, 96),   # canopy light (remapped)
    'Y': (70, 156, 72),    # canopy (remapped)
    'Z': (36, 98, 52),     # canopy dark (remapped)
    'm': (250, 250, 210),  # UFO light, comet head
}

# the astronaut, facing right: the top (helmet, body) and three leg poses
ASTRO_TOP = [
    ".....kkkkkk...",
    "....kWWWWWWk..",
    "...kWWWWWWWWk.",
    "...kWWWWkkkkWk",
    "..kbkWWkvvvvvk",
    "..kbkWWkvcvvvk",
    "..kbkWWkvvcvvk",
    "..kbkWWWkvvvk.",
    "..kbkwWWWkkkk.",
    "..kbbkkWWWWk..",
    ".kbbbkWWoWWWk.",
    ".kbbbkWWWWwWk.",
    ".kbbbkWWWWwWk.",
    ".kbbbkWWWWwgk.",
    "..kkkkWWWWkgk.",
    "....kgwwwwgk..",
]
LEGS_FRONT = [  # the near leg forward
    "....kwWWWWk...",
    "...kwwkkWWWk..",
    "..kwwk..kWWk..",
    "..kwwk...kWWk.",
    ".kggk....kggk.",
    ".kkkk....kkkkk",
]
LEGS_MID = [    # passing
    "....kwWWWk....",
    "....kwwWWk....",
    "....kwwWWk....",
    "....kwwWWk....",
    "....kgggggk...",
    "....kkkkkkk...",
]
LEGS_BACK = [   # the far leg forward
    "....kWWWwwk...",
    "...kWWWkkwwk..",
    "..kWWk..kwwk..",
    "..kWWk...kwwk.",
    ".kggk....kggk.",
    ".kkkk....kkkkk",
]

SPRITES = {
    'ASTRO_A': ASTRO_TOP + LEGS_FRONT,
    'ASTRO_B': ASTRO_TOP + LEGS_MID,
    'ASTRO_C': ASTRO_TOP + LEGS_BACK,
    'GRASS_A': [
        ".h.h.",
        "hGhGh",
        "GdGdG",
    ],
    'GRASS_B': [
        "..h..",
        "h.G.h",
        "GhGhG",
        "dGdGd",
    ],
    'FLOWER_A': [
        ".p.p.",
        "ppypp",
        ".ppp.",
        "..G..",
        ".hG..",
        "..Gh.",
        "..G..",
    ],
    'FLOWER_B': [
        "..p..",
        ".pyp.",
        "..p..",
        "..G..",
        ".GGh.",
        "..G..",
    ],
    'BUSH': [
        "...XXX...",
        ".XXYYXX..",
        "XYYYYYYX.",
        "YYZYYYZYY",
        ".ZZZZZZZ.",
    ],
    'TREE_ROUND': [
        ".....XXXX.....",
        "...XXXYYXXX...",
        "..XXYYYYYYXX..",
        ".XYYYYYYYYYYX.",
        ".XYYYZYYYYZYY.",
        "XYYYYYYYYYYYYX",
        "YYYZYYYYYZYYYY",
        "YYYYYYYZYYYYYY",
        ".ZYYYZYYYYYZZ.",
        "..ZZZZYTYZZZ..",
        "......TTt.....",
        "......TTt.....",
        "......TTt.....",
        "......TTt.....",
        ".....TTTtt....",
        "....TT.Tt.t...",
    ],
    'TREE_TALL': [
        "....XX....",
        "...XYYX...",
        "..XYYYYX..",
        "..YYZYYY..",
        ".XYYYYYYX.",
        ".YYYYZYYY.",
        "XYYZYYYYYX",
        "YYYYYYZYYY",
        ".ZYYYYYYZ.",
        "..ZZTtZZ..",
        "....Tt....",
        "....Tt....",
        "....Tt....",
        "...TTtt...",
    ],
    'MUSHROOM_TREE': [
        "...XXXXXX...",
        ".XXYYYYYYXX.",
        "XYYYXYYYXYYX",
        "YYYYYYYYYYYY",
        "ZZZZZZZZZZZZ",
        ".....Tt.....",
        ".....Tt.....",
        "....LTt.....",
        ".....Tt.....",
        ".....TtL....",
        ".....Tt.....",
        "....TTtt....",
    ],
    'PLANT_BULB': [
        "..y..",
        ".XYX.",
        ".YYY.",
        "..G..",
        ".GG..",
        "..GG.",
        "..G..",
    ],
    'ROCK_A': [
        "..LRR.",
        ".LRRRq",
        "RRRqqq",
    ],
    'ROCK_B': [
        "...LR...",
        "..LRRRq.",
        ".LRRRRqq",
        "RRRRqqqq",
    ],
    'CRYSTAL': [
        "..L..",
        ".LC..",
        ".LCn.",
        "LCCn.",
        "LCnn.",
        "CCnnn",
    ],
    'HOUSE': [
        "...........g..........",
        "..........gWg.........",
        ".........gWWg.........",
        "..........gk..........",
        ".......FFFgFFFF.......",
        "......FFFFFFFFFF......",
        ".....FFFFFFFFFFFFf....",
        "....FFFFFFFFFFFFFFf...",
        "...FFFFFFFFFFFFFFFFf..",
        "..ffffffffffffffffff..",
        "...HHHHHHHHHHHHHHHu...",
        "...HkkkHHHHHHHkkkHu...",
        "...HkyykHHHHHkyykHu...",
        "...HkyykHHDDHkyykHu...",
        "...HkkkHHHDDHHkkkHu...",
        "...HHHHHHHDDHHHHHHu...",
        "...HHHHHHHDDHHHHHHu...",
        "...uuuuuuuDDuuuuuuu...",
    ],
    'UFO': [
        ".....cccc.....",
        "....cWccWc....",
        "..gggggggggg..",
        ".gWWWWWWWWWWg.",
        "gWoWWrWWyWWoWg",
        ".gggggggggggg.",
        "...g......g...",
    ],
}

def check():
    for name, rows in SPRITES.items():
        w = len(rows[0])
        for i, r in enumerate(rows):
            if len(r) != w:
                raise SystemExit(f"{name}: row {i} is {len(r)} wide, not {w}")
            for ch in r:
                if ch != '.' and ch not in PALETTE:
                    raise SystemExit(f"{name}: '{ch}' has no colour")

SAT = 29   # (2026-12-16, the owner: the scene looked pale) colours pushed from their grey by SAT/16, as SC_RGB does


def vivid(c):
    r, g, b = c
    y = (r * 77 + g * 150 + b * 29) >> 8
    return tuple(max(0, min(255, y + int((v - y) * SAT / 16))) for v in (r, g, b))   # (truncated as C does)


def rgb565(c):
    r, g, b = vivid(c)
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

def header():
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */",
           "/* Generated by tools/gen_stattic_world.py: HOME 1-3's world, its sprites as characters (one a pixel, '.'",
           " * none) and the colour of each character (RGB565; 'p' 'X' 'Y' 'Z' remapped by the scene) */",
           "#ifndef STATTIC_SCENE_H", "#define STATTIC_SCENE_H",
           "typedef struct { uint8_t w, h; const char *px; } st_sprite_t;"]
    pal = [0] * 128
    for ch, c in PALETTE.items():
        pal[ord(ch)] = rgb565(c)
    out.append("static const uint16_t SC_PAL[128]={" + ",".join(str(v) for v in pal) + "};")
    names = list(SPRITES)
    for n in names:
        rows = SPRITES[n]
        out.append(f"static const char SC_{n}_PX[]=" + "\n    ".join('"' + r + '"' for r in rows) + ";")
    out.append("enum { " + ", ".join("SC_" + n for n in names) + ", SC_COUNT };")
    out.append("static const st_sprite_t SC_SPRITES[SC_COUNT]={")
    for n in names:
        rows = SPRITES[n]
        out.append(f"    {{{len(rows[0])},{len(rows)},SC_{n}_PX}},")
    out.append("};")
    out.append("#endif")
    return "\n".join(out) + "\n"

def preview(path):
    from PIL import Image
    S = 6
    names = list(SPRITES)
    W = sum(len(SPRITES[n][0]) + 2 for n in names) * S
    H = max(len(SPRITES[n]) for n in names) * S
    im = Image.new('RGB', (W, H), (20, 16, 44))
    x = 0
    for n in names:
        rows = SPRITES[n]
        for j, r in enumerate(rows):
            for i, ch in enumerate(r):
                if ch != '.':
                    for dx in range(S):
                        for dy in range(S):
                            im.putpixel((x + i * S + dx, H - len(rows) * S + j * S + dy), vivid(PALETTE[ch]))
        x += (len(rows[0]) + 2) * S
    im.save(path)

if __name__ == '__main__':
    check()
    if len(sys.argv) > 2 and sys.argv[1] == '--preview':
        preview(sys.argv[2])
    else:
        open(sys.argv[1] if len(sys.argv) > 1 else 'firmware/src/stattic_scene.h', 'w').write(header())
