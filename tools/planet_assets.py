#!/usr/bin/env python3
"""Convert the feedbackplanet artwork to 1-bit e-paper sprites.

Usage: git submodule update --init && python3 tools/planet_assets.py
Reads the submodule tools/feedbackplanet, or the path given as an argument.
Writes HeltecV1_2_Pala_One_Screensaver_Solid/include/pala_planet_assets.h.
Needs Pillow and numpy.

The source images are 500x500 px with the object placed above a planet in the
centre. Every sprite is scaled, moved to the radius of the (larger) horizon on
the Pala and rotated here, because rotating 1-bit images on the device looks bad.
"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

from planet_fantasy import FANTASY, FINDS
from planet_landmarks import LANDMARKS

RADIUS = 190          # planet radius on the device
SCALE = 0.47          # source px -> device px
STEP = 26             # angle between two building sites
GLOBE_RADIUS = 30     # whole planet with all sites
GLOBE_SCALE = 0.24
FIND_SCALES = [0.34, SCALE, 0.94]   # finds on the planet, in the album, just found
SOURCE_RADIUS = 107   # planet surface in the source images

BUILDINGS = [("etp", "Eiffelturm"), ("ekf", "Ev. Kirche"), ("bbt", "Brandenburger Tor"),
             ("bft", "Fernsehturm"), ("csr", "Kolosseum"), ("rhr", "Wohnhaus"),
             ("stf", "Schwabentor"), ("ssh", "Wolkenkratzer"), ("mtf", "Martinstor"),
             ("kkf", "Kath. Kirche"), ("ghb", "Groß Haus Berg"), ("brr", "Burgerladen"),
             ("hhr", "Hochhaus"), ("dhr", "Designerhaus"), ("aba", "a-Bau"), ("bre", "Brendturm"),
             ("iba", "i-Bau"), ("scf", "Stadion"), ("scr", "Reihenhaus"), ("ssr", "Büroturm")]
TREES = [("pi1", "Tanne"), ("ma1", "Ahorn"), ("ei1", "Pappel"), ("pa1", "Palme"), ("pi2", "Fichte"),
         ("ei4", "Eiche"), ("ma4", "Kugelbaum")]
TREE_ANGLES = [-39, -35, -17, -13, -9, 0, 9, 13, 17, 35, 39]   # 0: menu
BUSHES = [("bu1", "Busch"), ("ro1", "Buchskugel"), ("gr1", "Gras")]
BUSH_ANGLES = [-STEP - 5, -5, STEP - 5]
DISCS = ["mano", "mono", "neno", "sano", "veno"]
# name, sheet, centre in the sheet, half size, rotation
SKY = [("cloud1", "day1", (405, 185), 27, -67), ("cloud2", "day2", (128, 136), 27, 47),
       ("plane", "day2", (98, 98), 36, 52), ("moon", "dar1", (355, 384), 26, 0),
       ("satellite", "dar1", (244, 60), 28, 60)]
FINE_SKY = {"cloud1", "cloud2", "moon"}   # simple shapes, their outline would look heavy

# Flat source colours -> ink level: 0 black, 1 dark (50 %), 2 medium (25 %), 3 light (12 %), 4 white
LEVELS = {
    0: "916d54 2a1e14 9b1e21 040019 5d7e8e 42745b 654c37 120e27 37281c 000002 b22830 5e422e "
       "544d4a 910000 648899 9c2b2d 423123 9a0c12 140d3c 7b5c46 487e63 1c150e 85654f 5c9277 9d765b b28362",
    1: "4d392a 433e68",
    2: "d83845 c9323d 89a5ae 76b093 6ca488 96b0b8",
    3: "f8b382 e19c6a aec4cb e26f78 998f8b f3a872 d19870 e4a579 a5bcc4 c38f6a",
    4: "ffffff c6e3f0"}
# Images whose outline colour is a fill colour elsewhere
OVERRIDES = {"ssh": "89a5ae a5bcc4", "ekf": "e19c6a d19870 c38f6a", "bft": "89a5ae 96b0b8",
             "dar": "89a5ae",
             "aba": "89a5ae aec4cb a5bcc4 96b0b8", "scf": "89a5ae aec4cb a5bcc4 96b0b8", "ssr": "89a5ae aec4cb a5bcc4 96b0b8"}

COLORS = [c for level in LEVELS.values() for c in level.split()]
RGB = np.array([[int(c[i:i + 2], 16) for i in (0, 2, 4)] for c in COLORS])
LEVEL = np.array([k for k, level in LEVELS.items() for _ in level.split()])


def load(path):
    img = np.array(Image.open(path).convert("RGBA")).astype(int)
    level = LEVEL.copy()
    for c in OVERRIDES.get(os.path.basename(path)[:3], "").split():
        level[COLORS.index(c)] = 0
    # Look up every colour once instead of every pixel
    code = img[:, :, 0] << 16 | img[:, :, 1] << 8 | img[:, :, 2]
    colors, where = np.unique(code, return_inverse=True)
    rgb = np.stack([colors >> 16, colors >> 8 & 255, colors & 255], 1)
    dist = ((rgb[:, None] - RGB[None]) ** 2).sum(-1)
    return level[dist.argmin(-1)][where].reshape(code.shape), img[:, :, 3] > 128


def to_ink(levels, alpha, scale, angle, outline=2):
    """Scale + rotate (clockwise, around the centre) and reduce to ink and mask."""
    size = int(levels.shape[0] * scale) // 2 * 2
    ss = 4

    def tf(m):
        img = Image.fromarray((m * 255).astype("uint8")).resize((size * ss, size * ss), Image.BICUBIC)
        return np.array(img.rotate(-angle, Image.BICUBIC).resize((size, size), Image.BOX)) / 255

    cover = tf(alpha)
    mask = cover > 0.5
    cover = np.maximum(cover, 0.01)
    yy, xx = np.mgrid[0:size, 0:size]
    ink = tf(alpha & (levels == 0)) / cover > 0.4
    ink |= (tf(alpha & (levels == 1)) / cover > 0.5) & ((xx + yy) % 2 == 0)
    if outline < 2:
        levels = np.where((levels == 2) | (levels == 3), 4, levels)   # too small for dots
    ink |= (tf(alpha & (levels == 2)) / cover > 0.6) & (xx % 2 == 0) & (yy % 2 == 0)
    ink |= (tf(alpha & (levels == 3)) / cover > 0.6) & ((xx + 2 * yy) % 4 == 0) & (yy % 2 == 0)
    # Every silhouette gets a solid 2 px outline, light ones would vanish otherwise
    inner = mask
    for _ in range(outline):
        p = np.pad(inner, 1)
        inner = inner & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
    ink |= ~inner
    ink &= mask
    ys, xs = np.where(mask)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return ink[y0:y1, x0:x1], mask[y0:y1, x0:x1], int(x0) - size // 2, int(y0) - size // 2


def shifted(m, dy, dx):
    return np.pad(m, 1)[1 + dy:1 + dy + m.shape[0], 1 + dx:1 + dx + m.shape[1]]


def around(m, diagonal=False):
    """The four (or eight) neighbours of every pixel, clockwise."""
    steps = [(-1, 0), (-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1)]
    return [shifted(m, *s) for s in (steps if diagonal else steps[::2])]


def middle_line(m):
    """Thin every line to a width of one pixel (Zhang-Suen)."""
    m = m.copy()
    changed = True
    while changed:
        changed = False
        for step in (0, 1):
            p = around(m, True)
            count = sum(k.astype(int) for k in p)
            turns = sum((~p[k] & p[(k + 1) % 8]).astype(int) for k in range(8))
            up, right, down, left = p[::2]
            edge = ~(up & right & down) & ~(right & down & left) if step == 0 else ~(up & right & left) & ~(up & down & left)
            gone = m & (count >= 2) & (count <= 6) & (turns == 1) & edge
            if gone.any():
                m &= ~gone
                changed = True
    return m


def on_horizon(path, angles):
    levels, alpha = load(path)
    out = []
    for angle in angles:
        ink, mask, dx, dy = to_ink(levels, alpha, SCALE, angle)
        shift = RADIUS - SOURCE_RADIUS * SCALE
        a = math.radians(angle)
        out.append((ink, mask, dx + round(shift * math.sin(a)), dy - round(shift * math.cos(a))))
    return out


def on_globe(path):
    """Small and turned by 0, 30 and 60 degrees; the device adds quarter turns."""
    levels, alpha = load(path)
    out = []
    for angle in (0, 30, 60):
        ink, mask, dx, dy = to_ink(levels, alpha, GLOBE_SCALE, angle, 1)
        shift = GLOBE_RADIUS - SOURCE_RADIUS * GLOBE_SCALE
        a = math.radians(angle)
        out.append((ink, mask, dx + round(shift * math.sin(a)), dy - round(shift * math.cos(a))))
    return out


def disc(path):
    """The planet seen from afar. Its lines are redrawn, all with the same width."""
    levels, alpha = load(path)
    size = 2 * GLOBE_RADIUS + 2
    yy, xx = np.mgrid[0:size, 0:size] + .5 - size / 2
    dist = np.hypot(yy, xx)
    mask = dist < GLOBE_RADIUS
    ss = 4
    ys, xs = np.where(alpha)
    y0, x0, wide = ys.min(), xs.min(), np.ptp(xs) + 1
    at = (np.arange(size * ss) + .5 - size * ss / 2) * wide / (2 * GLOBE_RADIUS * ss) + wide / 2
    at = np.clip(at.astype(int), 0, wide - 1)
    lines = (alpha & (levels == 0))[y0:y0 + wide, x0:x0 + wide][np.ix_(at, at)]
    lines = middle_line(lines)
    fine = np.hypot(*(np.mgrid[0:size * ss, 0:size * ss] + .5 - size * ss / 2)) / ss
    lines &= fine < GLOBE_RADIUS - 2.5                   # the rim is a circle
    # Longest line first; a shorter one stops before it would touch another
    strokes, left = [], set(zip(*(k.tolist() for k in np.where(lines))))
    while left:
        todo, stroke = [left.pop()], []
        while todo:
            y, x = todo.pop()
            stroke.append((y, x))
            near = {(y + a, x + b) for a in (-1, 0, 1) for b in (-1, 0, 1)} & left
            left -= near
            todo += near
        strokes.append(sorted(stroke))
    ink = np.zeros((size, size), bool)
    for stroke in sorted(strokes, key=lambda s: (-len(s), s)):
        others = ink.copy()
        for y, x in sorted({(round(y / ss) - 1, round(x / ss) - 1) for y, x in stroke}):
            if not others[max(0, y - 1):y + 3, max(0, x - 1):x + 3].any():
                ink[y:y + 2, x:x + 2] = True
    thick = np.logical_and.reduce(around(ink, True) + [ink])
    crowd = sum(k.astype(int) for k in around(thick, True) + [thick])
    ink &= ~(thick & (crowd > 4))                        # open up where lines still meet
    ink |= dist >= GLOBE_RADIUS - 2
    return ink & mask, mask, -size // 2, -size // 2


def find(path, scale):
    """Upright, relative to the ground below it, with a white rim."""
    levels, alpha = load(path)
    ink, mask, dx, dy = to_ink(levels, alpha, scale, 0, 1 if scale < .4 else 2)
    ink, m = np.pad(ink, 1), np.pad(mask, 2)
    mask = m[1:-1, 1:-1] | m[:-2, 1:-1] | m[2:, 1:-1] | m[1:-1, :-2] | m[1:-1, 2:]
    return ink, mask, dx - 1, dy - 1 + round(SOURCE_RADIUS * scale)


def sky(path, centre, half, angle, fine):
    levels, alpha = load(path)
    x, y = centre
    box = np.s_[y - half:y + half, x - half:x + half]
    # keep only the object itself, not stray stars around it
    levels, alpha = levels[box], alpha[box]
    if fine:
        # Without the wide outline of the picture only the 2 px one remains,
        # as wide as the horizon and the lines of the buildings
        inner = alpha
        for _ in range(9):
            inner = np.logical_and.reduce(around(inner) + [inner])
        levels = np.where(alpha & ~inner & (levels < 2), 4, levels)
    return to_ink(levels, alpha, 0.62, angle)


def pack(bits):
    return np.packbits(bits, axis=1).tobytes()


def main():
    base = os.path.join(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "feedbackplanet"),
                        "assets", "planet_assets")
    side = [-STEP, 0, STEP]
    jobs = []
    own = os.path.join(os.path.dirname(os.path.abspath(__file__)), "planet_landmarks")
    # Saved planets refer to buildings by index: only append new ones
    buildings = [(code, name, f"{base}/buildings") for code, name in BUILDINGS] + \
                [(code, name, own) for code, name, _ in LANDMARKS + FANTASY]
    for code, _, folder in buildings:
        for stage in range(1, 6):
            jobs.append((on_horizon, f"{folder}/{code}{stage}.png", side))
    for t, _ in TREES:
        jobs.append((on_horizon, f"{base}/trees_front/tree/{t}.png", TREE_ANGLES))
    for b, _ in BUSHES:
        jobs.append((on_horizon, f"{base}/trees_front/bush/{b}.png", BUSH_ANGLES))
    for name, sheet, centre, half, angle in SKY:
        jobs.append((sky, f"{base}/sky/{sheet}.png", centre, half, angle, name in FINE_SKY))
    for code, _, folder in buildings:
        for stage in range(1, 6):
            jobs.append((on_globe, f"{folder}/{code}{stage}.png"))
    for t, _ in TREES:
        jobs.append((on_globe, f"{base}/trees_front/tree/{t}.png"))
    for d in DISCS:
        jobs.append((disc, f"{base}/planets/{d}_2.png"))
    for scale in FIND_SCALES:
        for i in range(len(FINDS)):
            jobs.append((find, f"{own}/find_{i:02}{'l' if scale > .5 else ''}.png", scale))
    with ProcessPoolExecutor() as pool:
        results = [f.result() for f in [pool.submit(*j) for j in jobs]]

    sprites, data = [], bytearray()
    for res in results:
        for ink, mask, dx, dy in (res if isinstance(res, list) else [res]):
            sprites.append((len(data), dx, dy, ink.shape[1], ink.shape[0]))
            data += pack(ink) + pack(mask)

    def c_bytes(name, blob):
        lines = [",".join(str(b) for b in blob[i:i + 40]) for i in range(0, len(blob), 40)]
        return f"static const uint8_t {name}[] PROGMEM = {{\n" + ",\n".join(lines) + "\n};\n"

    trees0 = len(buildings) * 5 * 3
    bush0 = trees0 + len(TREES) * len(TREE_ANGLES)
    sky0 = bush0 + len(BUSHES) * 3
    globe0 = sky0 + len(SKY)
    globe_trees0 = globe0 + len(buildings) * 5 * 3
    disc0 = globe_trees0 + len(TREES) * 3
    find0 = disc0 + len(DISCS)

    def names(items):
        return ", ".join(f'"{n}"' for _, n in items)

    out = f"""// Generated by tools/planet_assets.py from https://github.com/philippheldt/feedbackplanet
// Do not edit by hand.
#pragma once
#include <Arduino.h>

struct PlanetSprite {{
  uint32_t offset;   // ink bits, followed by mask bits; rows padded to bytes
  int16_t dx, dy;    // relative to the planet centre (sky: to the object centre)
  uint8_t w, h;
}};

static const int PLANET_RADIUS = {RADIUS};
static const int PLANET_STEP = {STEP};
static const int PLANET_BUILDINGS = {len(buildings)};   // sprites: building * 15 + stage * 3 + side
static const int PLANET_TREES = {len(TREES)};
static const int PLANET_TREES_AT = {trees0};
static const int PLANET_TREE_ANGLE_COUNT = {len(TREE_ANGLES)};
static const int8_t PLANET_TREE_ANGLES[] = {{{", ".join(map(str, TREE_ANGLES))}}};
static const int PLANET_BUSHES = {len(BUSHES)};
static const int PLANET_BUSHES_AT = {bush0};   // bush * 3 + side
static const int PLANET_SKY_AT = {sky0};   // {", ".join(s[0] for s in SKY)}
static const int PLANET_GLOBE_AT = {globe0};   // like the buildings; side = turned by 0, 30, 60 degrees
static const int PLANET_GLOBE_TREES_AT = {globe_trees0};   // tree * 3 + turn
static const int PLANET_DISCS_AT = {disc0};   // {", ".join(DISCS)}
static const int PLANET_FINDS = {len(FINDS)};
static const int PLANET_FINDS_AT = {find0};   // small, medium, large
static const char* const PLANET_FIND_NAMES[] = {{{names([(0, f[0]) for f in FINDS])}}};
static const int PLANET_BUSH_SHIFT = {round(RADIUS * math.sin(math.radians(5)))};   // bushes stand left of the centre
static const char* const PLANET_BUILDING_NAMES[] = {{{names([b[:2] for b in buildings])}}};
static const char* const PLANET_TREE_NAMES[] = {{{names(TREES)}}};
static const char* const PLANET_BUSH_NAMES[] = {{{names(BUSHES)}}};

static const PlanetSprite planetSprites[] PROGMEM = {{
""" + ",\n".join("  {%d, %d, %d, %d, %d}" % s for s in sprites) + "\n};\n\n" + \
        c_bytes("planetSpriteData", bytes(data))
    target = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                          "HeltecV1_2_Pala_One_Screensaver_Solid", "include", "pala_planet_assets.h")
    with open(target, "w", encoding="utf-8") as f:
        f.write(out)
    print(f"{len(sprites)} sprites, {len(data)} bytes")


if __name__ == "__main__":
    main()
