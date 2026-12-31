#!/usr/bin/env python3
"""Draw mac/AppIcon.png, the icon of the Mac app, from the pictures of feedbackplanet.

Usage: git submodule update --init && python3 tools/mac_icon.py
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "feedbackplanet", "assets", "planet_assets")
SIZE, SS = 1024, 2
SCALE = 2.1               # source px -> icon px
CENTRE = (512, 588)
# picture and its angle on the planet, from back to front
LAYERS = [("trees_front/tree/pi1", -31), ("trees_front/tree/ma4", 33), ("trees_front/tree/ei4", 72), ("trees_front/tree/pi2", -74),
          ("buildings/rhr5", 0), ("planets/magr", 0),
          ("trees_front/bush/ro1", -14)]


def crisp(path):
    """Enlarged with sharp edges: every pixel takes the closest colour of the picture."""
    img = Image.open(path).convert("RGBA")
    if img.width != 500:
        img = img.resize((500, 500), Image.LANCZOS)
    a = np.array(img)
    colors, count = np.unique(a[a[:, :, 3] > 250][:, :3], axis=0, return_counts=True)
    colors = colors[np.argsort(-count)][:200]
    palette = []
    for c in colors.astype(int):          # leaves out the shades along the edges
        if len(palette) < 9 and all(abs(c - p).sum() > 36 for p in palette):
            palette.append(c)
    big = np.array(img.resize((round(500 * SCALE * SS),) * 2, Image.BICUBIC)).astype(int)
    out = np.zeros(big.shape, "uint8")
    dist = [np.abs(big[:, :, :3] - p).sum(-1) for p in palette]
    out[:, :, :3] = np.array(palette)[np.argmin(dist, 0)]
    out[:, :, 3] = np.where(big[:, :, 3] > 127, 255, 0)
    return Image.fromarray(out)


def main():
    full = SIZE * SS
    y = np.linspace(0, 1, full)[:, None, None]
    sky = (np.array([[[150, 205, 226]]]) * (1 - y) + np.array([[[232, 243, 236]]]) * y).repeat(full, 1)
    icon = Image.fromarray(sky.astype("uint8")).convert("RGBA")
    d = ImageDraw.Draw(icon)
    for x, sy, r in ((225, 255, 26), (805, 240, 34), (818, 800, 22)):
        d.polygon([(SS * (x + dx * r), SS * (sy + dy * r)) for dx, dy in
                   ((0, -1), (.24, -.24), (1, 0), (.24, .24), (0, 1), (-.24, .24), (-1, 0), (-.24, -.24))], fill="#ffd15e")
    planet = Image.new("RGBA", icon.size)
    for name, angle in LAYERS:
        pic = crisp(os.path.join(ART, name + ".png")).rotate(-angle, Image.BICUBIC)
        planet.paste(pic, tuple(SS * c - pic.width // 2 for c in CENTRE), pic)
    icon.alpha_composite(planet)
    # The shape of macOS icons: 824 px, centred
    mask = Image.new("L", icon.size)
    ImageDraw.Draw(mask).rounded_rectangle([100 * SS, 100 * SS, 924 * SS, 924 * SS], 186 * SS, fill=255)
    out = Image.new("RGBA", icon.size)
    shadow = Image.new("RGBA", icon.size, (0, 0, 0, 70))
    out.paste(shadow, (0, 10 * SS), mask)
    out = out.filter(ImageFilter.GaussianBlur(10 * SS))
    out.paste(icon, (0, 0), mask)
    out.resize((SIZE, SIZE), Image.LANCZOS).save(os.path.join(HERE, "..", "mac", "AppIcon.png"), optimize=True)


if __name__ == "__main__":
    main()
