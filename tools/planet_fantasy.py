"""More buildings for the reading planet that are simply nice to have, and the
small finds that turn up while reading. Drawn like planet_landmarks.py, which
also writes the pictures."""
import math

B = -9   # foundations reach into the planet
PEACH, WHITE, SKY, RED = "#f8b382", "#ffffff", "#aec4cb", "#d83845"
GREY, GREEN, BROWN, NAVY = "#89a5ae", "#76b093", "#4d392a", "#040019"
O_PEACH, O_DARK, O_RED, O_BLUE, O_GREEN = "#916d54", "#2a1e14", "#9b1e21", "#5d7e8e", "#42745b"


def arc(x, y, r, a0, a1, n=20, ry=None):
    ry = r if ry is None else ry
    return [(x + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), y + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


def tree_house(a, n):
    a.poly([(-13, B), (13, B), (8, 20), (9, 44), (-9, 44), (-8, 20)], BROWN)
    if n == 1:
        a.oval(0, 50, 20, 16, GREEN, O_GREEN)
        return
    a.oval(-26, 66 if n > 2 else 54, 20, 18, GREEN, O_GREEN)
    a.oval(26, 66 if n > 2 else 54, 20, 18, GREEN, O_GREEN)
    a.oval(0, 90 if n > 2 else 68, 25, 22, GREEN, O_GREEN)
    if n >= 3:
        a.box(-32, 42, 32, 48, PEACH, O_DARK, 4.5)
    if n >= 4:
        a.box(-20, 48, 20, 74, PEACH, O_DARK)
        a.poly([(-27, 74), (27, 74), (0, 97)], RED, O_DARK)
        a.box(-13, 54, -4, 66, WHITE, O_DARK, 3.5)
        a.arch(9, 49, 11, 19, O_DARK)
    if n >= 5:
        for x in (20, 30):
            a.line([(x, B), (x, 42)], O_DARK, 4)
        for y in (4, 14, 24, 34):
            a.line([(20, y), (30, y)], O_DARK, 3.5)


def mushroom_house(a, n):
    s = [.55, .8, 1, 1, 1][n - 1]
    a.poly([(-22 * s, B), (22 * s, B), (17 * s, 46 * s), (-17 * s, 46 * s)], WHITE, O_DARK)
    cap = arc(0, 42 * s, 46 * s, 0, 180, 24, 50 * s)
    a.poly(cap, RED, O_DARK)
    if n >= 2:
        for x, y, r in ((-22, 60, 8), (4, 74, 9), (26, 56, 7)):
            a.oval(x * s, y * s, r * s, r * s, WHITE, O_DARK, 4)
    if n >= 3:
        a.arch(0, 0, 16, 26, O_DARK)
    if n >= 4:
        a.oval(-1, 35, 4.5, 4.5, WHITE, O_DARK, 4)
        a.box(20, 82, 30, 100, PEACH, O_DARK, 4)
    if n >= 5:
        a.box(42, B, 50, 12, WHITE, O_DARK, 4)
        a.poly(arc(46, 12, 13, 0, 180, 12, 12), RED, O_DARK, 4)


def burrow(a, n):
    w = [34, 48, 62, 62, 62][n - 1]
    h = [26, 38, 50, 50, 50][n - 1]
    a.poly([(-w, B)] + [(-x, y) for x, y in arc(0, 0, w, 0, 180, 24, h)] + [(w, B)], GREEN, O_GREEN)
    r = [9, 13, 17, 17, 17][n - 1]
    a.oval(0, r - 2, r + 3, r + 3, PEACH, O_DARK, 4)
    a.oval(0, r - 2, r - 2, r - 2, RED, O_DARK, 4)
    a.oval(0, r - 2, 1.5, 1.5, O_DARK, O_DARK, 1)
    if n >= 3:
        for x in (-38, 38):
            a.oval(x, 14, 7, 7, WHITE, O_DARK, 4)
    if n >= 4:
        a.box(24, 40, 34, 64, PEACH, O_DARK, 4)
        a.line([(-60, 3), (-24, 3)], O_DARK, 3.5)
        for x in (-56, -44, -32):
            a.line([(x, B), (x, 10)], O_DARK, 4)
    if n >= 5:
        a.line([(-24, 46), (-24, 66)], O_DARK, 5)
        a.oval(-24, 80, 15, 15, GREEN, O_GREEN)


def igloo(a, n):
    w = [30, 40, 48, 48, 48][n - 1]
    h = [24, 40, 56, 56, 56][n - 1]
    a.poly([(-w, B)] + [(-x, y) for x, y in arc(0, 0, w, 0, 180, 24, h)] + [(w, B)], WHITE, O_BLUE)
    if n >= 2:
        for y in range(14, h - 8, 15):
            x = w * math.sqrt(max(0, 1 - (y / h) ** 2)) - 2
            a.line([(-x, y), (x, y)], O_BLUE, 3.5)
            for k in (-.5, 0, .5):
                xx = x * k + (8 if (y // 15) % 2 else -4)
                a.line([(xx, y - 13), (xx, y)], O_BLUE, 3)
    if n >= 3:
        a.poly([(-20, B)] + [(-x, y) for x, y in arc(0, 6, 20, 0, 180, 16, 24)] + [(20, B)], WHITE, O_BLUE)
    a.arch(0, B, 20 if n >= 3 else 14, 30 if n >= 3 else 22, O_DARK)
    if n >= 4:
        a.line([(30, 30), (30, 86)], O_DARK, 4)
        a.poly([(31, 86), (31, 68), (52, 77)], RED, O_DARK, 4)
    if n >= 5:
        a.oval(-64, 4, 11, 11, WHITE, O_BLUE)
        a.oval(-64, 22, 8, 8, WHITE, O_BLUE)
        a.oval(-66, 23, 1, 1, O_DARK, O_DARK, 2)
        a.oval(-61, 23, 1, 1, O_DARK, O_DARK, 2)


def circus(a, n):
    if n == 1:
        a.box(-3, B, 3, 40, BROWN, O_DARK, 3)
        a.poly([(4, 40), (4, 26), (22, 33)], RED, O_DARK, 4)
        return
    w = 40 if n == 2 else 56
    top = 60 if n == 2 else 84
    side = 18 if n == 2 else 30
    a.box(-w + 5, B, w - 5, side, WHITE, O_DARK)
    k = 5 if n == 2 else 7
    step = (2 * w - 10) / k
    for i in range(0, k, 2):
        x = -w + 5 + i * step
        a.box(x, B, x + step, side, RED, O_DARK, 3)
    a.poly([(-w - 5, side), (w + 5, side), (0, top)], WHITE, O_DARK)
    if n >= 3:
        for i in (-3, -1, 1, 3):
            a.poly([(i * 15 - 7, side), (i * 15 + 7, side), (0, top)], RED, O_DARK, 3)
    a.poly([(-w - 5, side), (w + 5, side), (0, top)], None, O_DARK)
    if n >= 4:
        a.poly([(-12, B), (12, B), (0, 26)], O_DARK, O_DARK, 4)
    if n >= 5:
        a.line([(0, top), (0, top + 24)], O_DARK, 4)
        a.poly([(1, top + 24), (1, top + 10), (20, top + 17)], RED, O_DARK, 4)
        for x in (-60, 60):
            a.line([(x, 30), (x, 48)], O_DARK, 4)
            a.oval(x, 52, 5, 5, RED, O_DARK, 3.5)


def observatory(a, n):
    h = [16, 34, 34, 34, 34][n - 1]
    a.box(-36, B, 36, h, PEACH, O_PEACH)
    if n >= 3:
        a.poly([(-x, y) for x, y in arc(0, 36, 38, 0, 180, 24, 42)], SKY, O_BLUE)
        a.box(-41, 32, 41, 39, WHITE, O_BLUE, 4.5)
    if n >= 4:
        def q(u, v): return (4 + u * .7 - v * .71, 56 + u * .71 + v * .7)
        a.poly([q(-14, -7), q(40, -7), q(40, 7), q(-14, 7)], WHITE, O_DARK)
        a.poly([q(40, -10), q(47, -10), q(47, 10), q(40, 10)], NAVY, O_DARK, 4)
    a.arch(0, 0, 14, 12 if n == 1 else 22, O_DARK)
    if n >= 2:
        for x in (-23, 23):
            a.box(x - 5, 10, x + 5, 21, WHITE, O_PEACH, 4)
    if n >= 5:
        a.box(-66, B, -36, 18, PEACH, O_PEACH)
        a.poly([(-71, 19), (-34, 19), (-42, 31), (-62, 31)], RED, O_RED)
        a.box(-57, 2, -47, 12, WHITE, O_PEACH, 4)


def rocket(a, n):
    a.box(-32, B, 32, 4, GREY, O_BLUE)
    if n == 1:
        a.box(-14, 4, 14, 24, SKY, O_BLUE)
        return
    h = 60 if n == 2 else 86
    if n >= 4:
        a.poly([(-16, 14), (-34, 2), (-34, 24), (-16, 46)], RED, O_RED)
        a.poly([(16, 14), (34, 2), (34, 24), (16, 46)], RED, O_RED)
    a.box(-10, 4, 10, 14, BROWN)
    a.box(-17, 12, 17, h, WHITE, O_BLUE)
    if n >= 3:
        a.poly([(-17, 87)] + [(-17 + 17 * (i / 8) ** 1.6, 87 + 37 * i / 8) for i in range(9)] +
               [(17 - 17 * (i / 8) ** 1.6, 87 + 37 * i / 8) for i in range(8, -1, -1)], RED, O_RED)
        a.oval(0, 70, 8, 8, SKY, O_DARK, 4.5)
    if n >= 4:
        a.line([(-15, 30), (15, 30)], O_BLUE, 4)
        a.oval(0, 46, 4.5, 4.5, SKY, O_DARK, 4)
    if n >= 5:
        a.box(42, B, 50, 96, RED, O_RED, 4)
        for y in (12, 30, 48, 66, 84):
            a.line([(42, y), (50, y + 9)], O_RED, 3)
        a.line([(20, 78), (46, 78)], O_RED, 5)


def library(a, n):
    a.box(-52, B, 52, 4, WHITE, O_PEACH)
    if n >= 2:
        a.box(-46, 4, 46, 26 if n == 2 else 50, PEACH, O_PEACH)
        a.arch(0, 4, 18, 18 if n == 2 else 32, O_DARK)
    if n >= 3:
        for x in (-32, 32):
            a.arch(x, 12, 14, 28, WHITE)
            a.line([(x, 14), (x, 38)], O_PEACH, 3)
            a.line([(x - 7, 24), (x + 7, 24)], O_PEACH, 3)
    if n >= 4:
        for x in (-16, 16, -48, 48):
            a.box(x - 3.5, 4, x + 3.5, 50, WHITE, O_PEACH, 4)
        a.box(-55, 50, 55, 59, WHITE, O_PEACH)
        a.poly([(-55, 61), (55, 61), (0, 86)], PEACH, O_PEACH)
    if n >= 5:
        # Open book on the roof
        a.poly([(0, 88), (-20, 93), (-20, 109), (0, 104)], WHITE, O_DARK, 4)
        a.poly([(0, 88), (20, 93), (20, 109), (0, 104)], WHITE, O_DARK, 4)


def greenhouse(a, n):
    a.box(-46, B, 46, 6, PEACH, O_PEACH)
    if n == 1:
        return
    h = 30 if n == 2 else 38
    a.box(-46, 6, 46, h, WHITE, O_BLUE)
    if n >= 3:
        a.poly([(-46, 38)] + [(-x, y) for x, y in arc(0, 38, 46, 0, 180, 24, 36)], WHITE, O_BLUE)
        a.box(-14, 71, 14, 84, WHITE, O_BLUE, 4.5)
        a.poly([(-17, 85), (17, 85), (0, 97)], SKY, O_BLUE, 4.5)
    for x in (-23, 0, 23):
        a.line([(x, 8), (x, h - 2)], O_BLUE, 3.5)
    if n >= 3:
        for x in (-23, 23):
            a.line([(x, 38), (x * .45, 72)], O_BLUE, 3.5)
        a.line([(-44, 38), (44, 38)], O_BLUE, 4)
    if n >= 4:
        for x, h2 in ((-34, 26), (-12, 20), (34, 24)):
            a.line([(x, 8), (x, h2)], O_GREEN, 4)
            a.oval(x, h2 + 2, 7, 6, GREEN, O_GREEN, 4)
    if n >= 5:
        a.arch(11.5, 6, 15, 26, O_DARK)
        a.line([(0, 97), (0, 112)], O_DARK, 4)
        for x in (-60, 60):
            a.box(x - 7, B, x + 7, 6, RED, O_RED, 4)
            a.oval(x, 17, 11, 11, GREEN, O_GREEN)


def half_timbered(a, n):
    a.box(-30, B, 30, 26, WHITE, O_DARK)
    a.arch(-14, 0, 13, 20, O_DARK)
    a.box(8, 6, 20, 17, SKY, O_DARK, 4)
    if n == 1:
        return
    a.box(-36, 26, 36, 54, WHITE, O_DARK)
    if n >= 3:
        a.line([(-34, 28), (-18, 52)], O_DARK, 4.5)
        a.line([(34, 28), (18, 52)], O_DARK, 4.5)
        a.line([(-12, 28), (-12, 52)], O_DARK, 4.5)
        a.line([(12, 28), (12, 52)], O_DARK, 4.5)
        a.box(-7, 34, 7, 46, SKY, O_DARK, 4)
    if n >= 4 or n == 2:
        a.poly([(-43, 54), (43, 54), (0, 104 if n > 3 else 82)], RED if n > 3 else BROWN, O_DARK)
    if n >= 4:
        a.poly([(-22, 57), (22, 57), (0, 84)], WHITE, O_DARK, 4.5)
        a.line([(0, 57), (0, 82)], O_DARK, 4)
    if n == 3:
        a.poly([(-43, 54), (43, 54), (0, 92)], BROWN, O_DARK)
    if n >= 5:
        a.box(18, 82, 29, 104, PEACH, O_DARK, 4)
        a.box(4, 26, 26, 30, RED, O_RED, 3)
        for x in (-28, -20):
            a.oval(x, 27, 3, 3, RED, O_RED, 3)


def alpine_hut(a, n):
    a.box(-46, B, 46, 10, WHITE, O_BLUE)
    for x in (-28, 2, 28):
        a.line([(x, -4), (x + 8, 6)], O_BLUE, 3.5)
    if n == 1:
        return
    h = 24 if n == 2 else 42
    a.box(-40, 10, 40, h, PEACH, O_DARK)
    for y in range(18, h - 2, 8):
        a.line([(-38, y), (38, y)], O_PEACH, 3)
    a.box(-9, 10, 5, 32 if n > 2 else 24, BROWN, O_DARK, 4)
    if n >= 3:
        a.poly([(-60, 40), (60, 40), (0, 80)], BROWN, O_DARK)
        for x in (-25, 23):
            a.box(x - 7, 19, x + 7, 31, WHITE, O_DARK, 4)
    if n >= 4:
        a.poly([(-28, 44), (28, 44), (0, 64)], PEACH, O_DARK, 4)
        a.box(20, 62, 31, 86, WHITE, O_DARK, 4)
    if n >= 5:
        a.poly([(-60, 41), (-42, 53), (-30, 60), (-12, 72), (0, 80), (12, 72), (12, 80), (0, 90), (-62, 50)], WHITE, O_BLUE, 4)
        a.oval(33, 97, 6, 5, WHITE, O_BLUE, 3.5)
        a.oval(43, 107, 8, 6, WHITE, O_BLUE, 3.5)


def carousel(a, n):
    a.box(-50, B, 50, 6, RED, O_RED)
    if n == 1:
        return
    a.box(-7, 6, 7, 60, PEACH, O_PEACH)
    if n >= 3:
        for x in (-44, 44):
            a.line([(x, 6), (x, 58)], O_DARK, 4.5)
        a.box(-54, 56, 54, 66, WHITE, O_DARK)
        a.poly([(-54, 67), (54, 67), (0, 100)], WHITE, O_DARK)
    if n >= 4:
        for i in (-1, 1):
            a.poly([(i * 18, 67), (i * 36, 67), (0, 100)], RED, O_DARK, 3)
        for x in range(-45, 46, 15):
            a.oval(x, 56, 5, 5, RED, O_DARK, 3)
    if n >= 5:
        for x, y in ((-26, 25), (27, 33)):
            a.line([(x, 8), (x, 54)], O_DARK, 3)
            a.oval(x, y, 11, 6, WHITE, O_DARK, 4)
            a.poly([(x + 6, y + 2), (x + 11, y + 14), (x + 19, y + 10), (x + 12, y - 1)], WHITE, O_DARK, 3.5)
            a.line([(x - 8, y - 4), (x - 11, y - 14)], O_DARK, 3.5)
            a.line([(x + 7, y - 4), (x + 10, y - 13)], O_DARK, 3.5)
        a.line([(0, 100), (0, 118)], O_DARK, 4)
        a.poly([(1, 118), (1, 106), (18, 112)], RED, O_DARK, 4)


def pirate_ship(a, n):
    if n >= 2:
        a.line([(0, 20), (0, 60 if n == 2 else 118)], O_DARK, 6)
    if n >= 4:
        a.line([(-36, 20), (-36, 84)], O_DARK, 5)
        a.line([(36, 20), (36, 78)], O_DARK, 5)
        a.poly([(-52, 42), (-22, 42), (-25, 74), (-49, 74)], WHITE, O_DARK, 4.5)
        a.poly([(22, 42), (50, 42), (47, 70), (25, 70)], WHITE, O_DARK, 4.5)
    if n >= 3:
        a.poly([(-22, 38), (22, 38), (18, 74), (-18, 74)], WHITE, O_DARK, 4.5)
        a.poly([(-16, 80), (16, 80), (12, 102), (-12, 102)], WHITE, O_DARK, 4.5)
    if n >= 5:
        a.oval(0, 60, 7, 7, O_DARK, O_DARK, 1)
        a.box(-4, 48, 4, 54, O_DARK, O_DARK, 2)
        a.line([(-11, 45), (11, 53)], O_DARK, 3)
        a.line([(11, 45), (-11, 53)], O_DARK, 3)
        a.poly([(1, 120), (1, 108), (20, 114)], O_DARK, O_DARK, 4)
        a.line([(58, 28), (76, 40)], O_DARK, 5)
    a.poly([(-46, B), (46, B), (66, 30), (44, 24), (-40, 24), (-46, 36), (-66, 36)], BROWN)
    if n >= 2:
        for x in (-28, -8, 12, 32):
            a.box(x - 3.5, 6, x + 3.5, 13, PEACH, O_DARK, 3)


def wizard_tower(a, n):
    h = [24, 50, 74, 74, 74][n - 1]
    a.poly([(-20, B), (20, B), (14, h), (-14, h)], PEACH, O_PEACH)
    a.arch(0, 0, 14, 20, O_DARK)
    if n >= 2:
        a.arch(3, 34, 9, 14, O_DARK)
    if n >= 3:
        a.box(-23, 74, 23, 92, PEACH, O_PEACH)
        for x in (-11, 11):
            a.arch(x, 77, 9, 13, O_DARK)
    if n >= 4:
        a.poly([(-29, 93), (29, 93), (14, 110), (12, 122), (24, 134), (4, 126), (-10, 112)], NAVY, O_DARK)
    if n >= 5:
        a.box(16, 44, 38, 62, PEACH, O_PEACH, 4.5)
        a.poly([(12, 63), (42, 63), (27, 82)], NAVY, O_DARK, 4)
        a.arch(27, 47, 7, 11, O_DARK)
        for x, y in ((-36, 112), (-44, 66)):
            a.line([(x - 6, y), (x + 6, y)], O_DARK, 3.5)
            a.line([(x, y - 6), (x, y + 6)], O_DARK, 3.5)


def castle(a, n):
    def tower(x, w, h):
        a.box(x - w, B, x + w, h, GREY, O_BLUE)
        for k in (-1, 0, 1):
            a.box(x + k * (w - 2) - 3.5, h, x + k * (w - 2) + 3.5, h + 8, GREY, O_BLUE, 4)
        a.arch(x, h - 20, 6, 12, O_DARK)
    if n == 1:
        tower(0, 15, 34)
        a.arch(0, 0, 11, 12, O_DARK)
        return
    if n >= 4:
        tower(0, 17, 84)
    if n >= 2:
        a.box(-46, B, 46, 34, GREY, O_BLUE)
        for x in range(-28, 29, 14):
            a.box(x - 3.5, 34, x + 3.5, 41, GREY, O_BLUE, 4)
        a.arch(0, B, 24, 34, O_DARK)
    if n >= 3:
        tower(-48, 13, 58)
        tower(48, 13, 58)
    if n >= 5:
        for x, h in ((-48, 66), (48, 66), (0, 92)):
            a.line([(x, h), (x, h + 24)], O_DARK, 4)
            a.poly([(x + 1, h + 24), (x + 1, h + 11), (x + 19, h + 17)], RED, O_DARK, 4)
        for x in (-6, 0, 6):
            a.line([(x, B), (x, 22)], WHITE, 2.5)
        a.line([(-10, 8), (10, 8)], WHITE, 2.5)


def cafe(a, n):
    h = [26, 40, 40, 74, 74][n - 1]
    a.box(-36, B, 36, h, PEACH, O_PEACH)
    a.box(-28, 4, 4, 24, WHITE, O_DARK, 4)
    a.arch(20, B, 15, 33, O_DARK)
    if n >= 3:
        for i in range(6):
            x = -42 + i * 14
            a.poly([(x, 28), (x + 14, 28), (x + 14 - (x + 14) * .12, 42), (x - x * .12, 42)], RED if i % 2 == 0 else WHITE, O_DARK, 3.5)
    if n >= 4:
        for x in (-20, 0, 20):
            a.box(x - 6, 50, x + 6, 65, WHITE, O_PEACH, 4)
        a.box(-41, 74, 41, 82, BROWN, O_DARK, 4)
    if n >= 5:
        # Cup on the roof
        a.poly([(-15, 104), (15, 104), (10, 84), (-10, 84)], WHITE, O_DARK)
        a.line(arc(14, 95, 8, 80, -80, 10), O_DARK, 4)
        a.line([(-5, 109), (-2, 114), (-5, 119)], O_DARK, 3.5)
        a.line([(5, 109), (8, 114), (5, 119)], O_DARK, 3.5)
        a.line([(56, B), (56, 30)], O_DARK, 4)
        a.poly([(42, 28), (70, 28), (56, 40)], RED, O_DARK, 4)
        a.line([(48, 6), (64, 6)], O_DARK, 4)


def cinema(a, n):
    h = [24, 46, 62, 62, 62][n - 1]
    a.box(-46, B, 46, h, NAVY if n < 2 else BROWN)
    for x in (-24, 0, 24):
        a.arch(x, B, 15, 28, WHITE)
    if n >= 3:
        a.box(-54, 24, 54, 40, WHITE, O_DARK)
        for x in range(-42, 43, 14):
            a.oval(x, 32, 2, 2, O_DARK, O_DARK, 2)
    if n >= 4:
        a.box(-11, 40, 11, 106, RED, O_DARK)
        for y in (54, 72, 90):
            a.oval(0, y, 4, 4, WHITE, O_DARK, 3.5)
    if n >= 5:
        pts = []
        for i in range(10):
            r = 14 if i % 2 == 0 else 6
            t = math.radians(90 + i * 36)
            pts.append((r * math.cos(t), 118 + r * math.sin(t)))
        a.poly(pts, WHITE, O_DARK, 4)
        for x in (-30, 30):
            a.box(x - 9, 46, x + 9, 56, WHITE, O_DARK, 3.5)


def book_tower(a, n):
    books = [(0, 74, 22, RED, O_RED), (-4, 66, 20, SKY, O_BLUE), (5, 62, 20, PEACH, O_PEACH), (-3, 54, 18, GREEN, O_GREEN)]
    y = B
    for i, (x, w, h, fill, line) in enumerate(books[:min(n, 4)]):
        top = y + h + (4 if i == 0 else 0)
        a.box(x - w / 2, y, x + w / 2, top, fill, line)
        a.box(x + w / 2 - 12, y + 5, x + w / 2 + 1, top - 5, WHITE, line, 3.5)
        y = top
    a.arch(-8, B, 15, 23, O_DARK)
    if n >= 3:
        for x, yy in ((-20, 24), (2, 24), (-6, 44)):
            a.box(x - 5, yy - 5, x + 5, yy + 4, WHITE, O_DARK, 3.5)
    if n >= 5:
        # An open book is the roof
        a.poly([(-42, y + 4), (0, y + 28), (42, y + 4), (36, y - 2), (0, y + 16), (-36, y - 2)], WHITE, O_DARK)
        a.line([(18, y + 18), (18, y + 34)], O_DARK, 7)


def teapot(a, n):
    s = [.6, .85, 1, 1, 1][n - 1]
    if n >= 3:
        a.poly([(34, 22), (62, 50), (70, 48), (66, 62), (54, 60), (32, 42)], WHITE, O_BLUE)
        a.line(arc(-42, 34, 17, 40, 320, 20, 20), O_BLUE, 7)
    a.poly([(-38 * s, B)] + [(-x, y) for x, y in arc(0, 30 * s, 44 * s, -30, 210, 30, 36 * s)] + [(38 * s, B)], WHITE, O_BLUE)
    if n >= 4:
        a.poly([(-x, y) for x, y in arc(0, 62, 26, 0, 180, 16, 14)], RED, O_RED)
        a.oval(0, 81, 5, 5, RED, O_RED, 4)
    a.arch(0, B, 18 * s, 34 * s, O_DARK)
    if n >= 2:
        for x in (-24, 24):
            a.oval(x * s, 34 * s, 7 * s, 7 * s, SKY, O_BLUE, 4)
    if n >= 5:
        a.line([(68, 68), (72, 76), (67, 84), (71, 92)], O_BLUE, 4)
        for x in (-12, 0, 12):
            a.oval(x, 50, 2, 2, RED, O_RED, 3)


def atomium(a, n):
    pts = [(0, 10), (-38, 34), (38, 34), (0, 58), (-38, 82), (38, 82), (0, 106)]
    edges = [(0, 1), (0, 2), (0, 3), (1, 4), (2, 5), (1, 3), (2, 3), (3, 4), (3, 5), (4, 6), (5, 6), (3, 6)]
    count = [1, 3, 4, 6, 7][n - 1]
    a.box(-14, B, 14, 4, GREY, O_BLUE)
    if n >= 4:
        for x in (-38, 38):
            a.line([(x, 30), (x * 1.2, B)], O_BLUE, 4)
    for i, j in edges:
        if i < count and j < count:
            a.line([pts[i], pts[j]], O_BLUE, 5)
    for x, y in pts[:count]:
        a.oval(x, y, 12, 12, SKY, O_BLUE)
        a.line([(x - 6, y + 4), (x - 2, y + 7)], WHITE, 3)


FANTASY = [("fbh", "Baumhaus", tree_house), ("fpz", "Pilzhaus", mushroom_house), ("feh", "Erdhöhle", burrow),
           ("fig", "Iglu", igloo), ("fzk", "Zirkuszelt", circus), ("fst", "Sternwarte", observatory),
           ("fra", "Rakete", rocket), ("fbi", "Bibliothek", library), ("fgw", "Gewächshaus", greenhouse),
           ("ffw", "Fachwerkhaus", half_timbered), ("fhu", "Berghütte", alpine_hut), ("fka", "Karussell", carousel),
           ("fps", "Piratenschiff", pirate_ship), ("fzt", "Zauberturm", wizard_tower), ("fbu", "Ritterburg", castle),
           ("fca", "Café", cafe), ("fki", "Kino", cinema), ("fbt", "Bücherturm", book_tower), ("ftk", "Teekannenhaus", teapot),
           ("fat", "Atomium", atomium)]


# ---- Finds: small things, at most 46 units high, standing on the ground (y = 0)

def cat(a):
    a.line([(12, 4), (21, 9), (19, 21)], O_DARK, 5)
    a.poly([(-9, 0), (13, 0), (11, 18), (-5, 24)], O_DARK, O_DARK, 3)
    a.oval(-6, 27, 9, 8, O_DARK, O_DARK, 2)
    a.poly([(-15, 28), (-13, 41), (-6, 34)], O_DARK, O_DARK, 2)
    a.poly([(3, 28), (1, 41), (-6, 34)], O_DARK, O_DARK, 2)
    for x in (-10, -3):
        a.oval(x, 28, 1.3, 1.6, WHITE, WHITE, 1.5)


def dog(a):
    a.line([(16, 18), (23, 27)], O_PEACH, 5)
    for x in (-10, 12):
        a.line([(x, 1), (x, 12)], O_PEACH, 6)
    a.box(-13, 9, 16, 21, PEACH, O_PEACH, 4)
    a.oval(-15, 28, 9, 8, PEACH, O_PEACH, 4)
    a.poly([(-12, 36), (-4, 33), (-5, 20), (-10, 22)], O_PEACH, O_PEACH, 2)
    a.oval(-24, 27, 2, 2, O_DARK, O_DARK, 2)
    a.oval(-17, 30, 1, 1, O_DARK, O_DARK, 2)


def duck(a):
    a.poly([(-18, 14), (-2, 18), (18, 22), (14, 4), (4, 0), (-10, 0)], WHITE, O_DARK, 4)
    a.oval(-13, 25, 8, 8, WHITE, O_DARK, 4)
    a.poly([(-21, 26), (-31, 22), (-20, 20)], RED, O_DARK, 3)
    a.oval(-15, 27, 1, 1, O_DARK, O_DARK, 2)
    a.line([(-2, 11), (9, 11)], O_DARK, 3.5)


def hedgehog(a):
    pts = [(20, 2)]
    for i in range(9):
        t = math.radians(8 + i * 18)
        r = 24 if i % 2 else 18
        pts.append((r * math.cos(t) + 2, 2 + r * math.sin(t)))
    pts += [(-16, 2)]
    a.poly(pts, BROWN, O_DARK, 4)
    a.poly([(-8, 0), (-8, 21), (-31, 3), (-31, 0)], WHITE, O_DARK, 4)
    a.oval(-15, 9, 1.4, 1.4, O_DARK, O_DARK, 1.5)
    a.oval(-31, 3, 1.5, 1.5, O_DARK, O_DARK, 2)


def flowers(a):
    for x, h in ((-14, 20), (0, 30), (14, 18)):
        a.line([(x, 0), (x, h)], O_GREEN, 4)
        for t in range(0, 360, 72):
            a.oval(x + 5 * math.cos(math.radians(t + 18)), h + 5 * math.sin(math.radians(t + 18)), 3, 3, WHITE, O_DARK, 3)
        a.oval(x, h, 2, 2, O_DARK, O_DARK, 2)


def bench(a):
    for x in (-17, 17):
        a.line([(x, 0), (x, 28)], O_DARK, 4.5)
    for y in (14, 22, 30):
        a.line([(-24, y), (24, y)], O_DARK, 5 if y == 14 else 4.5)


def lamp(a):
    a.line([(0, 0), (0, 30)], O_DARK, 5)
    a.line([(-7, 0), (7, 0)], O_DARK, 5)
    a.poly([(-5, 30), (5, 30), (9, 42), (-9, 42)], WHITE, O_DARK, 4)
    a.poly([(-11, 43), (11, 43), (0, 49)], O_DARK, O_DARK, 3)


def mailbox(a):
    a.line([(0, 0), (0, 18)], O_DARK, 6)
    a.poly([(-15, 17), (17, 17), (17, 32), (13, 38), (-11, 38), (-15, 32)], RED, O_DARK, 4)
    a.line([(-9, 29), (5, 29)], O_DARK, 4)
    a.line([(17, 30), (24, 30), (24, 39)], O_DARK, 4)


def toadstool(a):
    a.poly([(-7, 0), (7, 0), (5, 18), (-5, 18)], WHITE, O_DARK, 4)
    a.poly(arc(0, 17, 21, 0, 180, 20, 21), RED, O_DARK, 4)
    for x, y in ((-10, 24), (2, 31), (11, 23)):
        a.oval(x, y, 2.5, 2.5, WHITE, WHITE, 2)


def sheep(a):
    for x in (-8, 10):
        a.line([(x, 0), (x, 10)], O_DARK, 5)
    for x, y in ((-10, 16), (0, 12), (11, 14), (16, 21), (8, 28), (-3, 29), (-11, 24)):
        a.oval(x, y, 7, 7, WHITE, O_DARK, 4)
    a.oval(2, 20, 11, 8, WHITE, WHITE, 1)
    a.oval(-20, 24, 6, 8, O_DARK, O_DARK, 2)
    a.oval(-22, 26, 1, 1, WHITE, WHITE, 1.5)


def books(a):
    a.box(-22, 0, 20, 11, RED, O_DARK, 4)
    a.box(-17, 11, 23, 21, WHITE, O_DARK, 4)
    a.box(-20, 21, 16, 32, BROWN, O_DARK, 4)
    a.line([(-9, 13), (-9, 19)], O_DARK, 3)


def snail(a):
    a.poly([(-26, 0), (22, 0), (15, 8), (-18, 8), (-20, 18), (-27, 18)], WHITE, O_DARK, 4)
    a.oval(3, 17, 13, 13, PEACH, O_DARK, 4)
    a.oval(3, 16, 5, 5, None, O_DARK, 3.5)
    a.line([(-26, 18), (-29, 27)], O_DARK, 3)
    a.line([(-21, 18), (-19, 27)], O_DARK, 3)


def fox(a):
    a.poly([(8, 2), (28, 6), (30, 26), (20, 18), (10, 14)], RED, O_DARK, 4)
    a.poly([(-10, 0), (13, 0), (10, 18), (-6, 22)], RED, O_DARK, 4)
    a.poly([(-22, 42), (-19, 26), (-8, 16), (3, 26), (6, 42), (-2, 36), (-14, 36)], RED, O_DARK, 4)
    a.poly([(-14, 23), (-8, 16), (-2, 23), (-8, 26)], WHITE, O_DARK, 2)
    for x in (-14, -2):
        a.oval(x, 30, 1.2, 1.2, O_DARK, O_DARK, 2)


def owl(a):
    a.poly([(-14, 0), (14, 0), (16, 22), (14, 42), (6, 36), (-6, 36), (-14, 42), (-16, 22)], BROWN, O_DARK, 4)
    for x in (-7, 7):
        a.oval(x, 28, 6, 6, WHITE, WHITE, 1)
        a.oval(x, 28, 1.2, 1.2, O_DARK, O_DARK, 2)
    a.poly([(-3, 21), (3, 21), (0, 14)], WHITE, WHITE, 1.5)


def penguin(a):
    a.poly([(-14, 0), (14, 0), (16, 18), (11, 36), (0, 43), (-11, 36), (-16, 18)], O_DARK, O_DARK, 3)
    a.oval(0, 14, 8, 12, WHITE, WHITE, 1)
    for x in (-5, 5):
        a.oval(x, 32, 2.6, 2.6, WHITE, WHITE, 1.5)
        a.oval(x, 32, .8, .8, O_DARK, O_DARK, 1.5)
    a.line([(-9, 0), (-3, 0)], WHITE, 3)
    a.line([(9, 0), (3, 0)], WHITE, 3)


def tent(a):
    a.poly([(-28, 0), (28, 0), (0, 38)], RED, O_DARK, 4.5)
    a.poly([(-10, 0), (10, 0), (0, 25)], WHITE, O_DARK, 4)
    a.line([(0, 38), (0, 46)], O_DARK, 4)


def campfire(a):
    a.poly([(-13, 8), (-16, 20), (-8, 28), (-2, 44), (6, 31), (10, 34), (16, 20), (12, 8)], WHITE, O_RED, 4.5)
    a.poly([(-6, 8), (-6, 17), (1, 27), (7, 16), (6, 8)], RED, O_RED, 3)
    a.line([(-20, 0), (18, 9)], O_DARK, 6)
    a.line([(20, 0), (-18, 9)], O_DARK, 6)


def well(a):
    a.line([(-15, 10), (-15, 32)], O_DARK, 5)
    a.line([(15, 10), (15, 32)], O_DARK, 5)
    a.poly([(-24, 31), (24, 31), (0, 47)], RED, O_DARK, 4)
    a.line([(0, 31), (0, 22)], O_DARK, 3)
    a.box(-20, 0, 20, 15, WHITE, O_DARK, 4.5)
    a.line([(-18, 8), (18, 8)], O_DARK, 3)
    a.line([(-6, 9), (-6, 14)], O_DARK, 3)
    a.line([(7, 1), (7, 7)], O_DARK, 3)


def snowman(a):
    a.oval(0, 11, 13, 12, WHITE, O_DARK, 4)
    a.oval(0, 30, 9, 9, WHITE, O_DARK, 4)
    a.box(-7, 39, 7, 48, O_DARK, O_DARK, 2)
    a.line([(-12, 39), (12, 39)], O_DARK, 4)
    a.poly([(1, 31), (1, 27), (14, 27)], RED, O_DARK, 2)
    a.oval(-4, 33, 1, 1, O_DARK, O_DARK, 2)
    for y in (9, 16):
        a.oval(0, y, 1, 1, O_DARK, O_DARK, 2)


def balloon(a):
    a.line([(-9, 20), (-5, 9)], O_DARK, 3)
    a.line([(9, 20), (5, 9)], O_DARK, 3)
    a.poly([(-8, 16)] + [(-x, y) for x, y in arc(0, 32, 18, -20, 200, 24, 17)] + [(8, 16)], WHITE, O_DARK, 4)
    a.poly([(-3, 16), (-7, 33), (-3, 48), (3, 48), (7, 33), (3, 16)], RED, O_DARK, 3)
    a.box(-6, 0, 6, 9, BROWN, O_DARK, 4)


def ufo(a):
    a.line([(-13, 14), (-18, 0)], O_DARK, 4)
    a.line([(13, 14), (18, 0)], O_DARK, 4)
    a.poly(arc(0, 23, 12, 0, 180, 16, 17), WHITE, O_DARK, 4)
    a.oval(0, 31, 3.5, 4.5, O_DARK, O_DARK, 1)
    a.oval(0, 19, 27, 8, GREY, O_DARK, 4)
    for x in (-15, 0, 15):
        a.oval(x, 18, 2.4, 2.4, WHITE, WHITE, 1.5)


def robot(a):
    a.line([(0, 40), (0, 48)], O_DARK, 3.5)
    a.oval(0, 48, 2, 2, O_DARK, O_DARK, 2)
    a.box(-11, 27, 11, 41, WHITE, O_DARK, 4)
    a.box(-14, 7, 14, 25, GREY, O_DARK, 4)
    for x in (-5, 5):
        a.oval(x, 34, 2, 2, O_DARK, O_DARK, 2)
        a.line([(x * 1.4, 0), (x * 1.4, 6)], O_DARK, 5)
    for x in (-20, 20):
        a.line([(x * .75, 21), (x, 11)], O_DARK, 4.5)
    a.line([(-6, 17), (6, 17)], WHITE, 3)


def dragon(a):
    a.poly([(6, 26), (30, 46), (30, 28), (22, 24), (24, 16), (10, 14)], WHITE, O_DARK, 4)
    a.poly([(-10, 0), (14, 0), (28, 3), (16, 12), (8, 24), (-6, 26), (-12, 12)], GREEN, O_DARK, 4)
    a.poly([(-28, 26), (-12, 24), (-2, 28), (-2, 38), (-8, 47), (-10, 39), (-18, 38), (-28, 33)], GREEN, O_DARK, 4)
    a.oval(-13, 33, 1.3, 1.3, O_DARK, O_DARK, 2)


def unicorn(a):
    a.line([(17, 22), (26, 10)], O_DARK, 6)
    for x in (-8, -2, 9, 15):
        a.line([(x, 0), (x, 12)], O_DARK, 4)
    a.box(-10, 11, 17, 24, WHITE, O_DARK, 4)
    a.poly([(-12, 18), (-2, 24), (-6, 40), (-15, 40), (-26, 30), (-22, 25), (-14, 28)], WHITE, O_DARK, 4)
    a.line([(-12, 41), (-19, 53)], O_DARK, 4)
    a.line([(-4, 40), (1, 26)], O_DARK, 6)
    a.oval(-15, 34, 1, 1, O_DARK, O_DARK, 2)


# Common, rare (from index 12), legendary (from index 20)
FINDS = [("Katze", cat), ("Hund", dog), ("Ente", duck), ("Igel", hedgehog), ("Blumen", flowers), ("Parkbank", bench),
         ("Laterne", lamp), ("Briefkasten", mailbox), ("Fliegenpilz", toadstool), ("Schaf", sheep),
         ("Bücherstapel", books), ("Schnecke", snail),
         ("Fuchs", fox), ("Eule", owl), ("Pinguin", penguin), ("Zelt", tent), ("Lagerfeuer", campfire), ("Brunnen", well),
         ("Schneemann", snowman), ("Heißluftballon", balloon),
         ("UFO", ufo), ("Roboter", robot), ("Drache", dragon), ("Einhorn", unicorn)]
