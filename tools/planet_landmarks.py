#!/usr/bin/env python3
"""Draw extra landmarks for the reading planet in the style of feedbackplanet.

Usage: python3 tools/planet_landmarks.py
Writes tools/planet_landmarks/<code><1-5>.png: 500x500 px, transparent, with the
same position, palette and five building stages as feedbackplanet's own
buildings, so they can be used there as well. planet_assets.py turns them into
e-paper sprites.

Coordinates: x from the centre of the building, y upwards from the ground.
"""
import math
import os

from PIL import Image, ImageDraw

SS = 6                       # supersampling
W, H, GROUND = 200, 170, 143  # drawing area; ground line in the 500 px image

PEACH, WHITE, SKY, RED = "#f8b382", "#ffffff", "#aec4cb", "#d83845"
GREY, GREEN, BROWN, NAVY = "#89a5ae", "#76b093", "#4d392a", "#040019"
O_PEACH, O_DARK, O_RED, O_BLUE, O_GREEN = "#916d54", "#2a1e14", "#9b1e21", "#5d7e8e", "#42745b"


class Art:
    def __init__(self):
        self.img = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.img)

    def p(self, x, y):
        return ((x + W / 2) * SS, (GROUND - y) * SS)

    def poly(self, pts, fill, line=O_DARK, w=5):
        q = [self.p(*a) for a in pts]
        if fill:
            self.d.polygon(q, fill=fill)
        if w:
            self.line(pts + [pts[0], pts[1]], line, w)

    def line(self, pts, color=O_DARK, w=4):
        q = [self.p(*a) for a in pts]
        self.d.line(q, fill=color, width=int(w * SS), joint="curve")
        r = w * SS / 2
        for x, y in (q[0], q[-1]):
            self.d.ellipse((x - r, y - r, x + r, y + r), fill=color)

    def box(self, x0, y0, x1, y1, fill, line=O_DARK, w=5):
        self.poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], fill, line, w)

    def oval(self, x, y, rx, ry, fill, line=O_DARK, w=5):
        a, b = self.p(x - rx, y + ry), self.p(x + rx, y - ry)
        e = w * SS / 2
        self.d.ellipse((a[0] - e, a[1] - e, b[0] + e, b[1] + e), fill=line)
        if fill:
            self.d.ellipse((a[0] + e, a[1] + e, b[0] - e, b[1] - e), fill=fill)

    def arch(self, x, y, w, h, fill):
        """Door or window: rectangle with a round top."""
        self.poly([(x - w / 2, y), (x + w / 2, y), (x + w / 2, y + h - w / 2), (x - w / 2, y + h - w / 2)], fill, w=0)
        a, b = self.p(x - w / 2, y + h), self.p(x + w / 2, y + h - w)
        self.d.ellipse((*a, *b), fill=fill)

    def onion(self, x, y, r, h, fill, line=O_DARK, w=5):
        """Onion dome with its foot at y."""
        pts = []
        for i in range(41):
            t = i / 40
            rr = r * (0.75 + 0.55 * math.sin(math.pi * min(1, t * 1.6))) if t < .625 else r * .75 * ((1 - t) / .375) ** 1.5
            pts.append((rr, t * h))
        self.poly([(x + a, y + b) for a, b in pts] + [(x - a, y + b) for a, b in reversed(pts)], fill, line, w)


B = -9   # foundations reach into the planet


def big_ben(a):
    a.box(-13, B, 13, 84, PEACH, O_PEACH)
    for x in (-5, 5):
        a.line([(x, 6), (x, 70)], O_PEACH, 3.5)
    a.box(-17, 74, 17, 104, PEACH, O_DARK)
    a.oval(0, 89, 9, 9, WHITE, O_DARK, 4)
    a.line([(0, 95), (0, 89), (4, 89)], O_DARK, 3)
    a.poly([(-17, 106), (17, 106), (5, 124), (-5, 124)], BROWN)
    a.line([(0, 124), (0, 134)], O_DARK, 4)


def liberty(a):
    a.poly([(-24, B), (24, B), (18, 26), (-18, 26)], PEACH, O_PEACH)
    a.box(-14, 26, 14, 40, PEACH, O_PEACH)
    a.poly([(-13, 41), (14, 41), (9, 84), (-7, 84)], GREEN, O_GREEN)
    a.line([(-3, 48), (2, 76)], O_GREEN, 3.5)
    a.line([(6, 46), (5, 62)], O_GREEN, 3.5)
    a.line([(-6, 80), (-19, 108)], O_GREEN, 8)
    a.box(-23, 108, -15, 114, WHITE, O_GREEN, 4)
    a.poly([(-24, 118), (-14, 118), (-19, 131)], RED, O_RED, 4)
    a.box(8, 62, 18, 78, WHITE, O_GREEN, 4)
    a.oval(1, 92, 7, 8, WHITE, O_GREEN, 4.5)
    for i in range(5):
        t = math.radians(30 + i * 30)
        a.line([(1 + 9 * math.cos(t), 95 + 9 * math.sin(t)), (1 + 18 * math.cos(t), 95 + 18 * math.sin(t))], O_GREEN, 3.5)


def pisa(a):
    k = .13
    def q(x, y): return (x + y * k - 6, y - x * k)
    a.poly([q(-19, B), q(19, B), q(19, 18), q(-19, 18)], WHITE, O_BLUE)
    a.poly([q(-17, 18), q(17, 18), q(17, 90), q(-17, 90)], WHITE, O_BLUE)
    a.poly([q(-11, 90), q(11, 90), q(11, 108), q(-11, 108)], SKY, O_BLUE)
    for y in (18, 36, 54, 72, 90):
        a.line([q(-20, y), q(20, y)], O_BLUE, 4.5)
    for y in (18, 36, 54, 72):
        for x in (-9, 0, 9):
            a.line([q(x, y + 2), q(x, y + 11)], O_BLUE, 3.5)
    a.line([q(0, -4), q(0, 8)], O_DARK, 7)
    a.line([q(0, 108), q(0, 118)], O_DARK, 3.5)


def pyramid(a):
    a.poly([(14, B), (74, B), (42, 50)], PEACH, O_PEACH)
    a.poly([(-72, B), (38, B), (-17, 82)], PEACH, O_PEACH)
    a.poly([(-17, 82), (38, B), (4, B)], BROWN, O_PEACH)
    for y, x0, x1 in ((58, -31, -14), (40, -42, -26), (40, -16, -8), (22, -54, -34), (22, -24, -6), (6, -50, -22)):
        a.line([(x0, y), (x1, y)], O_PEACH, 3.5)


def taj_mahal(a):
    for x in (-62, 62):
        a.box(x - 5, B, x + 5, 66, WHITE, O_BLUE, 4.5)
        a.line([(x - 8, 40), (x + 8, 40)], O_BLUE, 4)
        a.onion(x, 68, 6, 16, SKY, O_BLUE, 4)
    a.box(-44, B, 44, 42, WHITE, O_BLUE)
    for x in (-24, 24):
        a.onion(x, 45, 8, 20, SKY, O_BLUE, 4.5)
    a.box(-17, B, 17, 52, WHITE, O_BLUE)
    a.box(-15, 52, 15, 60, SKY, O_BLUE, 4.5)
    a.onion(0, 61, 19, 48, WHITE, O_BLUE)
    a.arch(0, 0, 19, 38, O_BLUE)
    for x in (-31, 31):
        a.arch(x, 4, 10, 22, O_BLUE)
    a.line([(0, 108), (0, 118)], O_DARK, 4)


def windmill(a):
    a.poly([(-26, B), (26, B), (15, 72), (-15, 72)], RED, O_RED)
    a.poly([(-19, 73), (19, 73), (10, 92), (-10, 92)], BROWN)
    a.arch(0, 0, 14, 22, NAVY)
    a.box(-5, 38, 5, 48, WHITE, O_RED, 4)
    for t in (35, 125, 215, 305):
        c, s = math.cos(math.radians(t)), math.sin(math.radians(t))
        def q(u, v): return (u * c - v * s, 78 + u * s + v * c)
        a.poly([q(16, 1), q(56, 1), q(56, 15), q(16, 15)], WHITE, O_DARK, 4)
        for u in (29, 42):
            a.line([q(u, 1), q(u, 15)], O_DARK, 3)
        a.line([q(0, 0), q(56, 0)], O_DARK, 5)
    a.oval(0, 78, 5, 5, WHITE, O_DARK, 4)


def lighthouse(a):
    a.box(16, B, 48, 24, PEACH, O_PEACH)
    a.poly([(11, 25), (53, 25), (32, 42)], BROWN)
    a.box(27, 4, 37, 14, WHITE, O_PEACH, 4)
    def half(y): return 19 - y * .09
    a.poly([(-half(B) - 8, B), (half(B) - 8, B), (half(88) - 8, 88), (-half(88) - 8, 88)], WHITE, O_DARK)
    for y in (4, 38, 72):
        a.poly([(-half(y) - 8, y), (half(y) - 8, y), (half(y + 16) - 8, y + 16), (-half(y + 16) - 8, y + 16)], O_RED, O_DARK, 3)
    a.line([(-25, 90), (9, 90)], O_DARK, 6)
    a.box(-16, 92, 0, 108, WHITE, O_DARK, 4.5)
    a.line([(-8, 92), (-8, 108)], O_DARK, 3.5)
    a.poly([(-20, 110), (4, 110), (-8, 124)], O_RED, O_DARK, 4)


def sydney(a):
    a.box(-72, B, 72, 9, PEACH, O_PEACH)
    def shell(x, w, h, d):
        # Sail with a round back; d = 1 leans to the right
        n = 14
        back = [(x + d * w * (1 - math.cos(math.pi / 2 * i / n)), 10 + h * math.sin(math.pi / 2 * i / n) ** .9) for i in range(n + 1)]
        front = [(x + d * w * (1 - .3 * math.sin(math.pi * .5 * i / n)), 10 + h * (1 - i / n)) for i in range(1, n + 1)]
        a.poly(back + front, WHITE, O_BLUE, 5)
        a.line([(x + d * w * .42, 12), (x + d * w * .95, 10 + h * .9)], O_BLUE, 3.5)
    shell(70, 30, 34, -1)
    shell(52, 36, 54, -1)
    shell(-70, 34, 36, 1)
    shell(-50, 42, 58, 1)
    shell(-24, 48, 82, 1)
    a.line([(-68, 11), (68, 11)], O_BLUE, 5)


def cologne(a):
    a.box(-18, B, 18, 46, BROWN)
    a.poly([(-18, 46), (18, 46), (0, 68)], BROWN)
    a.oval(0, 40, 8, 8, WHITE, O_DARK, 4)
    a.arch(0, 0, 14, 22, WHITE)
    for x in (-27, 27):
        a.box(x - 12, B, x + 12, 66, BROWN)
        a.arch(x, 6, 9, 22, WHITE)
        a.arch(x, 36, 9, 24, WHITE)
        a.poly([(x - 12, 68), (x + 12, 68), (x, 124)], BROWN)
        for s in (-12, 12):
            a.line([(x + s, 66), (x + s, 80)], O_DARK, 4)
        a.line([(x, 120), (x, 130)], O_DARK, 4)


def neuschwanstein(a):
    def tower(x, w, h, roof):
        a.box(x - w, B, x + w, h, WHITE, O_BLUE)
        a.poly([(x - w - 4, h + 1), (x + w + 4, h + 1), (x, h + roof)], NAVY, O_DARK, 4)
        a.arch(x, h - 17, 6, 11, O_DARK)
    tower(30, 8, 94, 34)
    a.box(-34, B, 40, 46, WHITE, O_BLUE)
    a.poly([(-36, 48), (24, 48), (14, 70), (-26, 70)], NAVY, O_DARK, 4)
    tower(-12, 9, 74, 26)
    tower(-44, 10, 50, 28)
    tower(52, 9, 40, 24)
    for x in (-24, 4, 20):
        a.arch(x, 24, 7, 13, O_DARK)
    a.arch(6, 0, 13, 17, O_DARK)


def tower_bridge(a):
    a.line([(-72, 34), (-54, 22), (-36, 60)], O_BLUE, 4.5)
    a.line([(72, 34), (54, 22), (36, 60)], O_BLUE, 4.5)
    for x in (-60, -48, 48, 60):
        a.line([(x, 10), (x, 25)], O_BLUE, 3.5)
    a.box(-36, 56, 36, 67, SKY, O_BLUE, 4.5)
    a.box(-74, 2, 74, 11, SKY, O_BLUE, 4.5)
    for x in (-28, 28):
        a.box(x - 12, B, x + 12, 78, PEACH, O_PEACH)
        a.arch(x, 13, 11, 22, O_DARK)
        a.box(x - 4, 46, x + 4, 58, WHITE, O_PEACH, 3.5)
        for s in (-12, 12):
            a.line([(x + s, 78), (x + s, 92)], O_DARK, 5)
        a.poly([(x - 10, 80), (x + 10, 80), (x, 108)], NAVY, O_DARK, 4)


def pagoda(a):
    levels = [(0, 29), (25, 24), (48, 19), (71, 14)]
    for y, w in levels:
        a.box(-w + 7, y + (B if y == 0 else -2), w - 7, y + 14, PEACH, O_DARK)
        a.poly([(-w - 12, y + 12), (-w - 2, y + 15), (w + 2, y + 15), (w + 12, y + 12), (w - 6, y + 25), (-w + 6, y + 25)],
               RED, O_DARK, 4)
    a.arch(0, 0, 13, 13, O_DARK)
    for y, w in levels[1:]:
        a.line([(0, y), (0, y + 10)], O_DARK, 4)
    a.line([(0, 96), (0, 122)], O_DARK, 4.5)
    for y in (104, 112):
        a.line([(-5, y), (5, y)], O_DARK, 4)


def arc_triomphe(a):
    a.box(-44, B, 44, 78, PEACH, O_PEACH)
    a.box(-48, 70, 48, 92, PEACH, O_PEACH)
    a.box(-48, 56, 48, 64, WHITE, O_PEACH, 4)
    a.arch(0, B, 34, 59, O_DARK)
    a.arch(0, B - 6, 25, 60, WHITE)
    for x in (-31, 31):
        a.box(x - 6, 20, x + 6, 44, WHITE, O_PEACH, 4)
    for x in range(-36, 37, 12):
        a.line([(x, 77), (x, 85)], O_PEACH, 3.5)


def burj(a):
    a.line([(0, 112), (0, 136)], O_DARK, 4)
    for x0, x1, h in ((-30, 30, 14), (-23, 26, 34), (-20, 17, 56), (-12, 14, 78), (-9, 8, 98), (-4, 4, 118)):
        a.box(x0, B, x1, h, SKY, O_BLUE, 5)
    a.box(-9, B, 8, 97, SKY, O_BLUE, 4)
    for y in (12, 26, 40, 54, 68, 82):
        a.line([(-8, y), (8, y)], O_BLUE, 3)
    for y in (4, 24, 44):
        a.line([(-17, y), (-14, y)], O_BLUE, 3)
        a.line([(14, y), (18, y)], O_BLUE, 3)


def empire_state(a):
    a.line([(0, 110), (0, 134)], O_DARK, 5)
    a.box(-33, B, 33, 20, PEACH, O_DARK)
    a.box(-25, B, 25, 46, PEACH, O_DARK)
    a.box(-18, B, 18, 90, PEACH, O_DARK)
    a.box(-11, 90, 11, 102, PEACH, O_DARK)
    a.box(-5, 102, 5, 114, NAVY, O_DARK, 4)
    for x in (-9, 0, 9):
        a.line([(x, 8), (x, 82)], O_DARK, 4)
    for x in (-26, 26):
        a.line([(x, 2), (x, 12)], O_DARK, 4)


def acropolis(a):
    a.box(-62, B, 62, 4, WHITE, O_PEACH)
    a.box(-55, 4, 55, 12, WHITE, O_PEACH, 4)
    a.box(-46, 12, 46, 52, O_DARK, O_DARK, 0)
    for i in range(6):
        x = -45 + i * 18
        a.box(x - 5, 12, x + 5, 52, WHITE, O_PEACH, 4)
    a.box(-56, 52, 56, 62, WHITE, O_PEACH)
    a.poly([(-60, 64), (60, 64), (0, 88)], PEACH, O_PEACH)
    a.oval(0, 72, 5, 5, O_PEACH, O_PEACH, 0)


def ferris_wheel(a):
    a.line([(0, 66), (-26, B)], O_DARK, 6)
    a.line([(0, 66), (26, B)], O_DARK, 6)
    a.line([(-19, 16), (19, 16)], O_DARK, 4)
    a.oval(0, 66, 47, 47, None, O_BLUE, 5)
    a.d.ellipse((*a.p(-44, 110), *a.p(44, 22)), fill=(0, 0, 0, 0))
    a.line([(-15, 22), (-26, B)], O_DARK, 6)
    a.line([(15, 22), (26, B)], O_DARK, 6)
    for i in range(8):
        t = math.radians(22.5 + i * 45)
        a.line([(0, 66), (45 * math.cos(t), 66 + 45 * math.sin(t))], O_BLUE, 3)
    a.line([(0, 66), (-17, 18)], O_DARK, 5.5)
    a.line([(0, 66), (17, 18)], O_DARK, 5.5)
    for i in range(8):
        t = math.radians(22.5 + i * 45)
        a.oval(47 * math.cos(t), 66 + 47 * math.sin(t), 8, 8, RED if i % 2 else WHITE, O_DARK, 4)
    a.oval(0, 66, 6, 6, WHITE, O_DARK, 4.5)


def christ(a):
    a.poly([(-34, B), (36, B), (16, 24), (-14, 24)], GREEN, O_GREEN)
    a.box(-11, 24, 11, 42, PEACH, O_PEACH)
    a.poly([(-11, 43), (11, 43), (9, 84), (52, 88), (53, 98), (9, 102), (-9, 102), (-53, 98), (-52, 88), (-9, 84)],
           WHITE, O_BLUE)
    a.line([(-3, 48), (-1, 80)], O_BLUE, 3.5)
    a.line([(5, 48), (4, 72)], O_BLUE, 3.5)
    for x in (-30, 30):
        a.line([(x, 86), (x * 1.1, 93)], O_BLUE, 3.5)
    a.oval(0, 112, 7, 9, WHITE, O_BLUE, 4.5)


def basil(a):
    def tower(x, w, h, r, dome, fill, stripes):
        a.box(x - w, B, x + w, h, PEACH, O_RED)
        a.onion(x, h + 2, r, dome, fill, O_DARK, 4.5)
        if stripes:
            for s in (-r * .45, r * .45):
                a.line([(x + s, h + 5), (x + s * .8, h + dome * .5)], O_DARK, 3)
        a.line([(x, h + dome), (x, h + dome + 9)], O_DARK, 3.5)
        a.arch(x, h - 18, 6, 12, O_DARK)
    a.box(-9, B, 9, 72, PEACH, O_RED)
    a.poly([(-13, 73), (13, 73), (5, 100), (-5, 100)], RED, O_RED)
    a.onion(0, 101, 6, 18, WHITE, O_DARK, 4)
    a.line([(0, 118), (0, 128)], O_DARK, 3.5)
    tower(-24, 9, 54, 11, 30, WHITE, True)
    tower(24, 9, 54, 11, 30, GREEN, False)
    tower(-46, 9, 32, 11, 28, GREEN, False)
    tower(46, 9, 32, 11, 28, WHITE, True)
    a.box(-32, B, 32, 30, RED, O_RED)
    a.poly([(-16, 30), (16, 30), (0, 48)], WHITE, O_RED)
    for x in (-20, 0, 20):
        a.arch(x, 0, 11, 20, O_DARK)


def space_needle(a):
    a.poly([(-26, B), (-15, B), (-5, 50), (-9, 90), (-15, 90), (-11, 50)], WHITE, O_BLUE, 4.5)
    a.poly([(26, B), (15, B), (5, 50), (9, 90), (15, 90), (11, 50)], WHITE, O_BLUE, 4.5)
    a.box(-4, B, 4, 90, SKY, O_BLUE, 4)
    a.line([(-15, 28), (15, 28)], O_BLUE, 4)
    a.poly([(-17, 86), (17, 86), (40, 97), (-40, 97)], RED, O_DARK, 4.5)
    a.poly([(-40, 98), (40, 98), (16, 111), (-16, 111)], WHITE, O_DARK, 4.5)
    a.line([(0, 111), (0, 134)], O_DARK, 5)


LANDMARKS = [("bbn", "Big Ben", big_ben), ("lib", "Freiheitsstatue", liberty), ("pis", "Turm von Pisa", pisa),
             ("pyr", "Pyramiden", pyramid), ("taj", "Taj Mahal", taj_mahal), ("wmu", "Windmühle", windmill),
             ("lht", "Leuchtturm", lighthouse), ("syd", "Oper Sydney", sydney), ("dom", "Kölner Dom", cologne),
             ("nsw", "Neuschwanstein", neuschwanstein), ("tbr", "Tower Bridge", tower_bridge), ("pag", "Pagode", pagoda),
             ("arc", "Triumphbogen", arc_triomphe), ("brj", "Burj Khalifa", burj), ("esb", "Empire State", empire_state),
             ("akr", "Akropolis", acropolis), ("rrd", "Riesenrad", ferris_wheel), ("chr", "Cristo Redentor", christ),
             ("bas", "Basilius-Kathedrale", basil), ("spn", "Space Needle", space_needle)]
STAGES = [.2, .42, .62, .82, 1]


def stage_of(img, share):
    """Unfinished building: cut off with an open top edge and scaffolding."""
    if share >= 1:
        return img
    alpha = img.getchannel("A")
    top = alpha.getbbox()[1]
    ground = GROUND * SS
    cut = int(ground - (ground - top) * share)
    out = img.copy()
    out.paste((0, 0, 0, 0), (0, 0, img.width, cut))
    band = Image.new("RGBA", (img.width, int(5 * SS)), O_DARK)
    out.paste(band, (0, cut), alpha.crop((0, cut, img.width, cut + band.height)))
    if share > .3:
        x0, _, x1, _ = out.getbbox()
        d = ImageDraw.Draw(out)
        w = 4 * SS
        lo, hi = max(0, x0 - 5 * SS), min(img.width - w, x1 + 1 * SS)
        for x in (lo, hi):
            d.rectangle((x, cut - 12 * SS, x + w, ground + 7 * SS), fill=O_DARK)
        d.rectangle((lo, cut - 9 * SS, hi + w, cut - 9 * SS + 3.5 * SS), fill=O_DARK)
    return out


def main():
    target = os.path.join(os.path.dirname(os.path.abspath(__file__)), "planet_landmarks")
    os.makedirs(target, exist_ok=True)
    for code, _, draw in LANDMARKS:
        art = Art()
        draw(art)
        for i, share in enumerate(STAGES):
            small = stage_of(art.img, share).resize((W, H), Image.LANCZOS)
            full = Image.new("RGBA", (500, 500), (0, 0, 0, 0))
            full.paste(small, (250 - W // 2, 0))
            full.save(os.path.join(target, f"{code}{i + 1}.png"), optimize=True)


if __name__ == "__main__":
    main()
