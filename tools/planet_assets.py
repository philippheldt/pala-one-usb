#!/usr/bin/env python3
"""Convert the feedbackplanet artwork to 1-bit e-paper sprites.

Usage: python3 tools/planet_assets.py <path to feedbackplanet repo>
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

from planet_landmarks import LANDMARKS

RADIUS = 190          # planet radius on the device
SCALE = 0.47          # source px -> device px
STEP = 26             # angle between two building sites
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
# name, sheet, centre in the sheet, half size, rotation
SKY = [("cloud1", "day1", (405, 185), 27, -67), ("cloud2", "day2", (128, 136), 27, 47),
       ("plane", "day2", (98, 98), 36, 52), ("moon", "dar1", (355, 384), 26, 0),
       ("satellite", "dar1", (244, 60), 28, 60)]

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
    dist = ((img[:, :, None, :3] - RGB[None, None]) ** 2).sum(-1)
    return level[dist.argmin(-1)], img[:, :, 3] > 128


def to_ink(levels, alpha, scale, angle):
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
    ink |= (tf(alpha & (levels == 2)) / cover > 0.6) & (xx % 2 == 0) & (yy % 2 == 0)
    ink |= (tf(alpha & (levels == 3)) / cover > 0.6) & ((xx + 2 * yy) % 4 == 0) & (yy % 2 == 0)
    # Every silhouette gets a solid 2 px outline, light ones would vanish otherwise
    inner = mask
    for _ in range(2):
        p = np.pad(inner, 1)
        inner = inner & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
    ink |= ~inner
    ink &= mask
    ys, xs = np.where(mask)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return ink[y0:y1, x0:x1], mask[y0:y1, x0:x1], int(x0) - size // 2, int(y0) - size // 2


def on_horizon(path, angles):
    levels, alpha = load(path)
    out = []
    for angle in angles:
        ink, mask, dx, dy = to_ink(levels, alpha, SCALE, angle)
        shift = RADIUS - SOURCE_RADIUS * SCALE
        a = math.radians(angle)
        out.append((ink, mask, dx + round(shift * math.sin(a)), dy - round(shift * math.cos(a))))
    return out


def sky(path, centre, half, angle):
    levels, alpha = load(path)
    x, y = centre
    box = np.s_[y - half:y + half, x - half:x + half]
    # keep only the object itself, not stray stars around it
    return to_ink(levels[box], alpha[box], 0.62, angle)


def pack(bits):
    return np.packbits(bits, axis=1).tobytes()


def main():
    base = os.path.join(sys.argv[1], "assets", "planet_assets")
    side = [-STEP, 0, STEP]
    jobs = []
    own = os.path.join(os.path.dirname(os.path.abspath(__file__)), "planet_landmarks")
    # Saved planets refer to buildings by index: only append new ones
    buildings = [(code, name, f"{base}/buildings") for code, name in BUILDINGS] + \
                [(code, name, own) for code, name, _ in LANDMARKS]
    for code, _, folder in buildings:
        for stage in range(1, 6):
            jobs.append((on_horizon, f"{folder}/{code}{stage}.png", side))
    for t, _ in TREES:
        jobs.append((on_horizon, f"{base}/trees_front/tree/{t}.png", TREE_ANGLES))
    for b, _ in BUSHES:
        jobs.append((on_horizon, f"{base}/trees_front/bush/{b}.png", BUSH_ANGLES))
    for _, sheet, centre, half, angle in SKY:
        jobs.append((sky, f"{base}/sky/{sheet}.png", centre, half, angle))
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
