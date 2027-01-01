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
        # Open slit of the dome
        a.poly([(4, 40), (18, 40), (16, 64), (8, 75), (4, 76)], NAVY, O_DARK, 4)
    a.arch(0, 0, 14, 12 if n == 1 else 22, O_DARK)
    if n >= 2:
        for x in (-23, 23):
            a.box(x - 5, 10, x + 5, 21, WHITE, O_PEACH, 4)
    if n >= 5:
        a.box(-66, B, -36, 18, PEACH, O_PEACH)
        a.poly([(-71, 19), (-34, 19), (-42, 31), (-62, 31)], RED, O_RED)
        a.box(-57, 2, -47, 12, WHITE, O_PEACH, 4)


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
        a.oval(0, 70, 5, 5, WHITE, O_PEACH, 4)
        for x in (-64, 64):
            a.line([(x, B), (x, 26)], O_DARK, 4)
            a.oval(x, 31, 5, 5, WHITE, O_DARK, 4)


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
    TIMBER = a.tone(O_DARK, "#5b4131")   # on the Mac the walls are framed in the colour of the beams
    a.box(-30, B, 30, 26, WHITE, TIMBER)
    a.arch(-14, 0, 13, 20, O_DARK)
    a.box(8, 6, 20, 17, SKY, TIMBER, 4)
    if n == 1:
        return
    a.box(-36, 26, 36, 54, WHITE, TIMBER)
    if n >= 3:
        a.line([(-34, 28), (-18, 52)], TIMBER, 4.5)
        a.line([(34, 28), (18, 52)], TIMBER, 4.5)
        a.line([(-12, 28), (-12, 52)], TIMBER, 4.5)
        a.line([(12, 28), (12, 52)], TIMBER, 4.5)
        a.box(-7, 34, 7, 46, SKY, TIMBER, 4)
    if n >= 4 or n == 2:
        a.poly([(-43, 54), (43, 54), (0, 104 if n > 3 else 82)], RED if n > 3 else BROWN, O_DARK)
    if n >= 4:
        a.poly([(-22, 57), (22, 57), (0, 84)], WHITE, TIMBER, 4.5)
        a.line([(0, 57), (0, 82)], TIMBER, 4)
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
        a.box(18, 82, 28, 98, PEACH, O_DARK, 4)
        a.line([(56, B), (56, 30)], O_DARK, 4)
        a.poly([(42, 28), (70, 28), (56, 40)], RED, O_DARK, 4)
        a.line([(48, 6), (64, 6)], O_DARK, 4)


def cinema(a, n):
    h = [24, 46, 62, 62, 62][n - 1]
    a.box(-46, B, 46, h, BROWN)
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


def black_forest_house(a, n):
    a.box(-44, B, 44, 14, WHITE, O_DARK)
    if n >= 2:
        a.box(-44, 14, 44, 38, BROWN, O_DARK)
        for x in (-28, -10, 10, 28):
            a.box(x - 6, 20, x + 6, 31, WHITE, O_DARK, 4)
    if n >= 3:
        # Deep hipped roof
        a.poly([(-66, 34), (66, 34), (30, 84), (-30, 84)], BROWN if n < 4 else RED, O_DARK)
    if n >= 4:
        a.poly([(-30, 36), (30, 36), (18, 62), (-18, 62)], BROWN, O_DARK, 4)
        for x in (-10, 10):
            a.box(x - 5, 42, x + 5, 52, WHITE, O_DARK, 4)
    a.arch(0, B, 15, 21, O_DARK)
    if n >= 5:
        a.box(30, 74, 41, 98, WHITE, O_DARK, 4)
        for x in (-27, 27):
            a.box(x - 6, -2, x + 6, 7, SKY, O_DARK, 4)


def canal_houses(a, n):
    def house(x, h, fill, line, kind):
        a.box(x - 17, B, x + 17, h, fill, line)
        for y in range(28, h - 8, 20):
            for d in (-7, 7):
                a.box(x + d - 4, y, x + d + 4, y + 11, WHITE, line, 3.5)
        if kind == 0:     # steps
            a.poly([(x - 17, h), (x - 17, h + 8), (x - 10, h + 8), (x - 10, h + 17), (x - 4, h + 17), (x - 4, h + 25),
                    (x + 4, h + 25), (x + 4, h + 17), (x + 10, h + 17), (x + 10, h + 8), (x + 17, h + 8), (x + 17, h)], fill, line)
        elif kind == 1:   # pointed
            a.poly([(x - 19, h), (x + 19, h), (x, h + 28)], fill, line)
        a.arch(x, B, 12, 29, O_DARK)
    if n == 1:
        house(0, 28, PEACH, O_PEACH, 2)
        return
    if n == 2:
        house(0, 68, PEACH, O_PEACH, 2)
        return
    house(0, 68, PEACH, O_PEACH, 0)
    if n >= 4:
        house(-35, 60, WHITE, O_DARK, 1)
    if n >= 5:
        house(35, 60, GREY, O_BLUE, 1)


def beach_house(a, n):
    for x in (-36, -12, 12, 36):
        a.line([(x, B), (x, 18)], O_DARK, 5)
    a.box(-48, 16, 48, 23, WHITE, O_DARK)
    if n >= 2:
        a.box(-32, 23, 32, 52, WHITE, O_BLUE)
        a.box(-24, 32, -10, 44, SKY, O_BLUE, 4)
        a.arch(14, 23, 14, 23, O_DARK)
    if n >= 3:
        a.poly([(-46, 52), (46, 52), (0, 84)], SKY, O_BLUE)
    if n >= 4:
        a.oval(0, 64, 5, 5, WHITE, O_BLUE, 4)
        a.line([(-47, 36), (-34, 36)], O_DARK, 4)
        a.line([(34, 36), (47, 36)], O_DARK, 4)
        for x in (-46, 46):
            a.line([(x, 23), (x, 36)], O_DARK, 4)
    if n >= 5:
        a.line([(50, 20), (70, B)], O_DARK, 5)
        a.line([(47, 36), (72, 5)], O_DARK, 4)
        a.line([(72, 5), (72, B)], O_DARK, 4)


def water_mill(a, n):
    a.box(-44, B, 24, 20, WHITE, O_DARK)
    if n >= 2:
        a.box(-44, 20, 24, 46, PEACH, O_DARK)
        for x in (-28, -10, 8):
            a.box(x - 5, 28, x + 5, 38, WHITE, O_DARK, 4)
    if n >= 3:
        a.poly([(-52, 46), (32, 46), (18, 78), (-38, 78)], RED, O_DARK)
    a.arch(-26, B, 15, 24, O_DARK)
    if n >= 4:
        a.oval(38, 16, 24, 24, WHITE, O_DARK)
        for t in range(0, 180, 45):
            c, s = 23 * math.cos(math.radians(t)), 23 * math.sin(math.radians(t))
            a.line([(38 - c, 16 - s), (38 + c, 16 + s)], O_DARK, 4)
        a.oval(38, 16, 4, 4, WHITE, O_DARK, 4)
    if n >= 5:
        a.box(-30, 72, -19, 94, WHITE, O_DARK, 4)
        a.poly([(-14, 52), (6, 52), (6, 62), (-4, 70), (-14, 62)], WHITE, O_DARK, 4)


def farm(a, n):
    a.box(-34, B, 34, 14 if n == 1 else 36, RED, O_DARK)
    if n >= 3:
        a.poly([(-40, 34), (40, 34), (28, 60), (0, 78), (-28, 60)], RED, O_DARK)
    if n >= 2:
        a.box(-16, B, 16, 24, WHITE, O_DARK)
    if n >= 4:
        a.line([(-15, B + 2), (15, 23)], O_DARK, 4)
        a.line([(15, B + 2), (-15, 23)], O_DARK, 4)
        a.box(-8, 42, 8, 56, WHITE, O_DARK, 4)
    if n >= 5:
        a.poly([(42, B)] + [(56 - x, 70 + y) for x, y in arc(0, 0, 14, 0, 180, 14)] + [(70, B)], WHITE, O_DARK)
        for y in (14, 34, 54):
            a.line([(43, y), (69, y)], O_DARK, 4)


def station(a, n):
    a.box(-64 if n >= 3 else -24, B, 64 if n >= 3 else 24, 2, WHITE, O_DARK)
    if n >= 3:
        a.box(-58, 2, 58, 34, PEACH, O_PEACH)
        a.poly([(-63, 34), (63, 34), (56, 48), (-56, 48)], RED, O_RED)
        for x in (-46, -31, 31, 46):
            a.arch(x, 6, 9, 20, O_DARK)
    a.box(-20, 2, 20, 26 if n == 1 else 58, PEACH, O_PEACH)
    a.arch(0, 2, 20, 22 if n < 2 else 28, O_DARK)
    if n >= 4:
        a.poly([(-26, 58), (26, 58), (0, 82)], RED, O_RED)
    if n >= 2:
        a.oval(0, 45, 8, 8, WHITE, O_DARK, 4)
        a.line([(0, 51), (0, 45), (4, 45)], O_DARK, 3.5)
    if n >= 5:
        a.box(-5, 80, 5, 92, WHITE, O_DARK, 4)
        a.poly([(-9, 93), (9, 93), (0, 106)], RED, O_RED, 4)


def town_hall(a, n):
    a.box(-44, B, 44, 20, PEACH, O_PEACH)
    for x in (-28, 0, 28):
        a.arch(x, B, 17, 25, O_DARK)
    if n >= 2:
        a.box(-44, 20, 44, 50, PEACH, O_PEACH)
        for x in (-30, -10, 10, 30):
            a.box(x - 5, 28, x + 5, 42, WHITE, O_PEACH, 4)
    if n >= 3:
        a.poly([(-50, 50), (50, 50), (40, 72), (-40, 72)], RED, O_RED)
    if n >= 4:
        a.box(-12, 50, 12, 92, PEACH, O_PEACH)
        a.oval(0, 78, 7, 7, WHITE, O_DARK, 4)
        a.arch(0, 54, 9, 14, O_DARK)
    if n >= 5:
        a.poly([(-16, 92), (16, 92), (0, 120)], RED, O_RED)
        for x in (-29, 29):
            a.poly([(x - 8, 53), (x + 8, 53), (x + 8, 60), (x, 68), (x - 8, 60)], WHITE, O_RED, 4)


def villa(a, n):
    a.box(-38, B, 38, 24, WHITE, O_DARK)
    for x in (-25, 25):
        a.box(x - 6, 5, x + 6, 18, SKY, O_DARK, 4)
    if n >= 2:
        a.box(-38, 24, 38, 54, WHITE, O_DARK)
        for x in (-25, 0, 25):
            a.box(x - 6, 32, x + 6, 45, SKY, O_DARK, 4)
    if n >= 3:
        a.poly([(-46, 54), (46, 54), (26, 78), (-26, 78)], BROWN, O_DARK)
    a.arch(0, B, 14, 25, O_DARK)
    if n >= 4:
        for x in (-14, 14):
            a.box(x - 2.5, B, x + 2.5, 20, WHITE, O_DARK, 4)
        a.poly([(-22, 20), (22, 20), (0, 32)], WHITE, O_DARK)
    if n >= 5:
        a.poly([(-9, 58), (9, 58), (9, 68), (0, 76), (-9, 68)], WHITE, O_DARK, 4)
        a.box(20, 74, 30, 92, WHITE, O_DARK, 4)
        for x in (-56, 56):
            a.line([(x, B), (x, 2)], O_DARK, 4)
            a.oval(x, 12, 10, 11, GREEN, O_GREEN)


def chapel(a, n):
    a.box(-20, B, 44, 14 if n == 1 else 34, WHITE, O_DARK)
    if n >= 2:
        for x in (4, 26):
            a.arch(x, 8, 10, 19, O_DARK)
    if n >= 3:
        a.poly([(-22, 34), (50, 34), (40, 60), (-22, 60)], RED, O_DARK)
        a.box(-42, B, -14, 58, WHITE, O_DARK)
    if n >= 4:
        a.box(-42, 58, -14, 74, WHITE, O_DARK)
        a.poly([(-48, 74), (-8, 74), (-28, 108)], RED, O_DARK)
        a.arch(-28, 52, 11, 16, O_DARK)
    a.arch(-28 if n >= 3 else -8, B, 14, 25 if n > 1 else 18, O_DARK)
    if n >= 5:
        a.line([(-28, 108), (-28, 124)], O_DARK, 4)
        a.line([(-34, 117), (-22, 117)], O_DARK, 4)
        a.oval(-28, 38, 5, 5, WHITE, O_DARK, 4)


def cottage(a, n):
    a.box(-46, B, 46, 12 if n == 1 else 28, WHITE, O_DARK)
    if n >= 2:
        for x in (-29, 29):
            a.box(x - 8, 5, x + 8, 18, SKY, O_DARK, 4)
            a.line([(x, 6), (x, 17)], O_DARK, 3.5)
    if n >= 3:
        # Thick thatched roof
        a.poly([(-58, 24), (-50, 44), (-34, 66), (34, 66), (50, 44), (58, 24)], PEACH, O_DARK)
    if n >= 4:
        a.poly([(-15, 27), (-15, 40), (0, 54), (15, 40), (15, 27)], WHITE, O_DARK)
        a.oval(0, 38, 4, 4, SKY, O_DARK, 4)
        a.box(18, 64, 29, 84, RED, O_DARK, 4)
    a.arch(0, B, 15, 21 if n == 1 else 27, O_DARK)
    if n >= 5:
        for x in (-68, -58, 58, 68):
            a.line([(x, B), (x, 11)], O_DARK, 4)
        for x in (-72, 54):
            a.line([(x, 5), (x + 18, 5)], O_DARK, 4)


# Saved planets refer to these by position: replace or append, never reorder
FANTASY = [("nsh", "Schwarzwaldhaus", black_forest_house), ("ngh", "Grachtenhäuser", canal_houses),
           ("nst", "Strandhaus", beach_house), ("nwm", "Wassermühle", water_mill), ("fzk", "Zirkuszelt", circus),
           ("fst", "Sternwarte", observatory), ("nbh", "Bauernhof", farm), ("fbi", "Bibliothek", library),
           ("fgw", "Gewächshaus", greenhouse), ("ffw", "Fachwerkhaus", half_timbered), ("fhu", "Berghütte", alpine_hut),
           ("fka", "Karussell", carousel), ("nba", "Bahnhof", station), ("nra", "Rathaus", town_hall),
           ("fbu", "Ritterburg", castle), ("fca", "Café", cafe), ("fki", "Kino", cinema), ("nvi", "Stadtvilla", villa),
           ("nka", "Kapelle", chapel), ("nlh", "Landhaus", cottage)]


# ---- Finds: small things, at most 46 units high, standing on the ground (y = 0).
# a.tone(e-paper, Mac): the e-paper needs white areas, the Mac app shows real colours.
# These are colours of feedbackplanet's pictures; only YELLOW, LILAC, FOX and PALE are added, as muted as the rest.
YELLOW, ORANGE, PINK, LILAC, PURE, WOOD, FOX, SLATE, PURPLE, PALE = (
    "#ecc587", "#e19c6a", "#e26f78", "#8c88a6", "#fffffe", "#c38f6a", "#cf7f58", "#5e7f8f", "#433e68", "#fbe7ca")
ICE = "#dcecf2"
# Outlines on the Mac: a darker tone of the colour inside, as in feedbackplanet
EDGES = {PEACH: O_PEACH, GREY: O_BLUE, RED: O_RED, GREEN: O_GREEN, SKY: O_BLUE, ICE: O_BLUE, PURE: O_BLUE, YELLOW: "#9c7440", ORANGE: "#94593a",
         PINK: "#a03f4c", PALE: "#a08463", WOOD: "#7d563c", FOX: "#8a4a31", SLATE: "#3a5563", O_BLUE: "#39525f",
         O_PEACH: "#5b4131", PURPLE: "#28244a"}

def cat(a):
    if a.mac:
        a.bar([(12, 4), (21, 8), (20, 20)], PURPLE, 3)
        a.poly([(-12, 0), (13, 0), (10, 20), (-9, 20)], PURPLE, O_DARK, 4)
        a.poly([(-17, 22), (-16, 42), (-8, 36), (1, 36), (9, 42), (10, 22), (4, 16), (-11, 16)], PURPLE, O_DARK, 4)
        for x in (-9, 2):
            a.oval(x, 27, 1.8, 2, YELLOW, YELLOW, 1.5)
        return
    COAT, EYES = a.tone(O_DARK, PURPLE), a.tone(WHITE, YELLOW)
    a.line([(12, 4), (21, 9), (19, 21)], COAT, 5)
    a.poly([(-9, 0), (13, 0), (11, 18), (-5, 24)], COAT, COAT, 3)
    a.oval(-6, 27, 9, 8, COAT, COAT, 2)
    a.poly([(-15, 28), (-13, 41), (-6, 34)], COAT, COAT, 2)
    a.poly([(3, 28), (1, 41), (-6, 34)], COAT, COAT, 2)
    for x in (-10, -3):
        a.oval(x, 28, 1.3, 1.6, EYES, EYES, 1.5)


def dog(a):
    if a.mac:
        a.poly([(-12, 0), (-6, 0), (-6, 8), (9, 8), (9, 0), (15, 0), (18, 30), (13, 22), (-12, 22)], PEACH, O_DARK, 4)
        a.oval(-13, 29, 11, 10, PEACH, O_DARK, 4)
        a.oval(-5, 27, 4, 8, O_PEACH, O_DARK, 4)
        a.oval(-24, 29, 2.5, 2.5, O_DARK, O_DARK, 2)
        a.oval(-15, 32, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    a.line([(16, 18), (23, 27)], O_PEACH, 5)
    for x in (-10, 12):
        a.line([(x, 1), (x, 12)], O_PEACH, 6)
    a.box(-13, 9, 16, 21, PEACH, O_PEACH, 4)
    a.oval(-15, 28, 9, 8, PEACH, O_PEACH, 4)
    a.poly([(-12, 36), (-4, 33), (-5, 20), (-10, 22)], O_PEACH, O_PEACH, 2)
    a.oval(-24, 27, 2, 2, O_DARK, O_DARK, 2)
    a.oval(-17, 30, 1, 1, O_DARK, O_DARK, 2)


def duck(a):
    if a.mac:
        a.poly([(-29, 27), (-18, 32), (-18, 23)], ORANGE, O_DARK, 4)
        a.poly([(-15, 8), (-12, 19), (4, 19), (21, 25), (16, 6), (8, 0), (-8, 0)], YELLOW, O_DARK, 4)
        a.oval(-10, 28, 10, 10, YELLOW, O_DARK, 4)
        a.oval(-8, 18, 4, 3, YELLOW, YELLOW, 1)
        a.oval(-13, 30, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    a.poly([(-18, 14), (-2, 18), (18, 22), (14, 4), (4, 0), (-10, 0)], a.tone(WHITE, YELLOW), O_DARK, 4)
    a.oval(-13, 25, 8, 8, a.tone(WHITE, YELLOW), O_DARK, 4)
    a.poly([(-21, 26), (-31, 22), (-20, 20)], a.tone(RED, ORANGE), O_DARK, 3)
    a.oval(-15, 27, 1, 1, O_DARK, O_DARK, 2)
    a.line([(-2, 11), (9, 11)], O_DARK, 3.5)


def hedgehog(a):
    if a.mac:
        a.poly([(-10, 0), (-13, 17), (-5, 18), (-3, 27), (5, 22), (12, 27), (15, 17), (23, 15), (21, 0)], O_PEACH, O_DARK, 4)
        a.poly([(-7, 0), (-9, 18), (-28, 4), (-28, 0)], PEACH, O_DARK, 4)
        a.oval(-14, 8, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    pts = [(20, 2)]
    for i in range(9):
        t = math.radians(8 + i * 18)
        r = 24 if i % 2 else 18
        pts.append((r * math.cos(t) + 2, 2 + r * math.sin(t)))
    pts += [(-16, 2)]
    a.poly(pts, a.tone(BROWN, O_PEACH), O_DARK, 4)
    a.poly([(-8, 0), (-8, 21), (-31, 3), (-31, 0)], a.tone(WHITE, PEACH), O_DARK, 4)
    a.oval(-15, 9, 1.4, 1.4, O_DARK, O_DARK, 1.5)
    a.oval(-31, 3, 1.5, 1.5, O_DARK, O_DARK, 2)


def flowers(a):
    if a.mac:
        for x, h, r, petal in ((11, 15, 4.5, YELLOW), (-7, 30, 6, PINK)):
            a.line([(x, 0), (x, h)], O_GREEN, 4.5)
            around = [(x + r * math.cos(math.radians(t + 18)), h + r * math.sin(math.radians(t + 18))) for t in range(0, 360, 72)]
            for px, py in around:
                a.oval(px, py, r, r, petal, O_DARK, 4)
            for px, py in around:
                a.oval(px, py, r - 3, r - 3, petal, petal, 2)
            a.oval(x, h, r, r, petal, petal, 1)
            a.oval(x, h, r - 3.5, r - 3.5, PALE, PALE, 2)
        return
    for x, h, petal in ((-14, 20, PINK), (0, 30, YELLOW), (14, 18, LILAC)):
        a.line([(x, 0), (x, h)], O_GREEN, 4)
        for t in range(0, 360, 72):
            a.oval(x + 5 * math.cos(math.radians(t + 18)), h + 5 * math.sin(math.radians(t + 18)), 3, 3, a.tone(WHITE, petal), a.tone(O_DARK, petal), 3)
        a.oval(x, h, 2, 2, a.tone(O_DARK, ORANGE), a.tone(O_DARK, ORANGE), 2)


def bench(a):
    if a.mac:
        for x in (-17, 17):
            a.line([(x, 0), (x, 28)], O_DARK, 4.5)
        for y in (13, 27):
            a.box(-25, y - 4, 25, y + 4, WOOD, O_DARK, 4)
        return
    for x in (-17, 17):
        a.line([(x, 0), (x, 28)], O_DARK, 4.5)
    for y in (14, 22, 30):
        a.line([(-24, y), (24, y)], a.tone(O_DARK, WOOD), 5 if y == 14 else 4.5)


def lamp(a):
    if a.mac:
        a.line([(0, 0), (0, 28)], O_DARK, 4.5)
        a.line([(-7, 0), (7, 0)], O_DARK, 4.5)
        a.poly([(-7, 28), (7, 28), (11, 42), (-11, 42)], YELLOW, O_DARK, 4)
        a.poly([(-11, 43), (11, 43), (0, 49)], O_DARK, O_DARK, 3)
        return
    a.line([(0, 0), (0, 30)], O_DARK, 5)
    a.line([(-7, 0), (7, 0)], O_DARK, 5)
    a.poly([(-5, 30), (5, 30), (9, 42), (-9, 42)], a.tone(WHITE, YELLOW), O_DARK, 4)
    a.poly([(-11, 43), (11, 43), (0, 49)], O_DARK, O_DARK, 3)


def mailbox(a):
    if a.mac:
        a.line([(0, 0), (0, 18)], O_DARK, 4.5)
        a.poly([(-17, 17), (17, 17), (17, 33), (11, 39), (-11, 39), (-17, 33)], RED, O_DARK, 4)
        a.line([(-7, 29), (7, 29)], O_RED, 4)
        return
    a.line([(0, 0), (0, 18)], O_DARK, 6)
    a.poly([(-15, 17), (17, 17), (17, 32), (13, 38), (-11, 38), (-15, 32)], RED, O_DARK, 4)
    a.line([(-9, 29), (5, 29)], O_DARK, 4)
    a.line([(17, 30), (24, 30), (24, 39)], O_DARK, 4)


def toadstool(a):
    a.poly([(-7, 0), (7, 0), (5, 18), (-5, 18)], a.tone(WHITE, PALE), O_DARK, 4)
    a.poly(arc(0, 17, 21, 0, 180, 20, 21), RED, O_DARK, 4)
    for x, y in ((-10, 24), (2, 31), (11, 23)):
        a.oval(x, y, 2.5, 2.5, *[a.tone(WHITE, PURE)] * 2, 2)


def sheep(a):
    if a.mac:
        for x in (-6, 11):
            a.line([(x, 0), (x, 10)], O_DARK, 4.5)
        cloud = ((-7, 18), (4, 15), (15, 19), (12, 28), (1, 30))
        for x, y in cloud:
            a.oval(x, y, 9, 9, PALE, O_DARK, 4)
        for x, y in cloud:
            a.oval(x, y, 6, 6, PALE, PALE, 1)
        a.oval(4, 22, 9, 7, PALE, PALE, 1)
        a.oval(-16, 23, 6, 8, O_DARK, O_DARK, 2)
        return
    for x in (-8, 10):
        a.line([(x, 0), (x, 10)], O_DARK, 5)
    for x, y in ((-10, 16), (0, 12), (11, 14), (16, 21), (8, 28), (-3, 29), (-11, 24)):
        a.oval(x, y, 7, 7, a.tone(WHITE, PALE), O_DARK, 4)
    a.oval(2, 20, 11, 8, *[a.tone(WHITE, PALE)] * 2, 1)
    a.oval(-20, 24, 6, 8, O_DARK, O_DARK, 2)
    a.oval(-22, 26, 1, 1, *[a.tone(WHITE, PURE)] * 2, 1.5)


def books(a):
    if a.mac:
        a.box(-20, 0, 20, 16, RED, O_DARK, 4)
        a.box(-15, 16, 17, 31, SLATE, O_DARK, 4)
        a.line([(-11, 2), (-11, 14)], O_RED, 3)
        return
    a.box(-22, 0, 20, 11, RED, O_DARK, 4)
    a.box(-17, 11, 23, 21, a.tone(WHITE, YELLOW), O_DARK, 4)
    a.box(-20, 21, 16, 32, a.tone(BROWN, SLATE), O_DARK, 4)
    a.line([(-9, 13), (-9, 19)], O_DARK, 3)


def snail(a):
    if a.mac:
        a.line([(-20, 18), (-24, 29)], EDGES[YELLOW], 3)
        a.poly([(-26, 0), (21, 0), (13, 9), (-13, 9), (-15, 19), (-26, 19)], YELLOW, O_DARK, 4)
        a.oval(4, 19, 15, 15, PEACH, O_DARK, 4)
        a.oval(4, 18, 3.5, 3.5, O_PEACH, O_PEACH, 2)
        return
    a.poly([(-26, 0), (22, 0), (15, 8), (-18, 8), (-20, 18), (-27, 18)], a.tone(WHITE, YELLOW), O_DARK, 4)
    a.oval(3, 17, 13, 13, PEACH, O_DARK, 4)
    a.oval(3, 16, 5, 5, None, O_DARK, 3.5)
    a.line([(-26, 18), (-29, 27)], O_DARK, 3)
    a.line([(-21, 18), (-19, 27)], O_DARK, 3)


def fox(a):
    if a.mac:
        a.poly([(8, 0), (25, 4), (27, 26), (15, 15)], FOX, O_DARK, 4)
        a.poly([(-12, 0), (13, 0), (9, 20), (-9, 20)], FOX, O_DARK, 4)
        a.poly([(-21, 43), (-18, 24), (-5, 13), (8, 24), (11, 43), (2, 36), (-12, 36)], FOX, O_DARK, 4)
        a.poly([(-10, 20), (-5, 16), (0, 20), (-5, 24)], PURE, PURE, 2)
        a.oval(-11, 29, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        a.oval(1, 29, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    a.poly([(8, 2), (28, 6), (30, 26), (20, 18), (10, 14)], a.tone(RED, FOX), O_DARK, 4)
    a.poly([(-10, 0), (13, 0), (10, 18), (-6, 22)], a.tone(RED, FOX), O_DARK, 4)
    a.poly([(-22, 42), (-19, 26), (-8, 16), (3, 26), (6, 42), (-2, 36), (-14, 36)], a.tone(RED, FOX), O_DARK, 4)
    a.poly([(-14, 23), (-8, 16), (-2, 23), (-8, 26)], a.tone(WHITE, PURE), O_DARK, 2)
    for x in (-14, -2):
        a.oval(x, 30, 1.2, 1.2, O_DARK, O_DARK, 2)


def owl(a):
    if a.mac:
        a.poly([(-14, 0), (14, 0), (17, 22), (15, 44), (6, 37), (-6, 37), (-15, 44), (-17, 22)], O_PEACH, O_DARK, 4)
        for x in (-7, 7):
            a.oval(x, 27, 5.5, 5.5, PALE, PALE, 1)
            a.oval(x, 27, 1.6, 1.6, O_DARK, O_DARK, 2)
        a.poly([(-3, 20), (3, 20), (0, 13)], ORANGE, ORANGE, 1.5)
        return
    a.poly([(-14, 0), (14, 0), (16, 22), (14, 42), (6, 36), (-6, 36), (-14, 42), (-16, 22)], a.tone(BROWN, O_PEACH), O_DARK, 4)
    for x in (-7, 7):
        a.oval(x, 28, 6, 6, *[a.tone(WHITE, PALE)] * 2, 1)
        a.oval(x, 28, 1.2, 1.2, O_DARK, O_DARK, 2)
    a.poly([(-3, 21), (3, 21), (0, 14)], a.tone(WHITE, ORANGE), a.tone(WHITE, ORANGE), 1.5)


def penguin(a):
    if a.mac:
        a.poly([(-14, 0), (14, 0), (17, 18), (12, 36), (5, 43), (-5, 43), (-12, 36), (-17, 18)], O_BLUE, O_DARK, 4)
        a.oval(0, 15, 9, 11, PURE, PURE, 1)
        a.oval(-5, 33, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        a.oval(5, 33, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        a.poly([(-3.5, 29), (3.5, 29), (0, 23)], ORANGE, ORANGE, 2)
        return
    a.poly([(-14, 0), (14, 0), (16, 18), (11, 36), (0, 43), (-11, 36), (-16, 18)], a.tone(O_DARK, O_BLUE), a.tone(O_DARK, O_BLUE), 3)
    a.oval(0, 14, 8, 12, *[a.tone(WHITE, PURE)] * 2, 1)
    for x in (-5, 5):
        a.oval(x, 32, 2.6, 2.6, *[a.tone(WHITE, PURE)] * 2, 1.5)
        a.oval(x, 32, .8, .8, O_DARK, O_DARK, 1.5)
    a.line([(-9, 0), (-3, 0)], a.tone(WHITE, ORANGE), 3)
    a.line([(9, 0), (3, 0)], a.tone(WHITE, ORANGE), 3)


def tent(a):
    a.poly([(-28, 0), (28, 0), (0, 38)], RED, O_DARK, 4.5)
    a.poly([(-10, 0), (10, 0), (0, 25)], a.tone(WHITE, BROWN), O_DARK, 4)
    a.line([(0, 38), (0, 46)], O_DARK, 4)


def campfire(a):
    if a.mac:
        a.poly([(-13, 7), (-16, 20), (-3, 46), (5, 33), (10, 36), (16, 20), (12, 7)], RED, O_DARK, 4)
        a.poly([(-5, 10), (-6, 17), (0, 27), (6, 17), (5, 10)], PEACH, PEACH, 2)
        a.bar([(-17, 4), (17, 4)], WOOD, 4)
        return
    a.poly([(-13, 8), (-16, 20), (-8, 28), (-2, 44), (6, 31), (10, 34), (16, 20), (12, 8)], a.tone(WHITE, RED), O_RED, 4.5)
    a.poly([(-6, 8), (-6, 17), (1, 27), (7, 16), (6, 8)], a.tone(RED, PEACH), a.tone(O_RED, PEACH), 3)
    a.line([(-20, 0), (18, 9)], a.tone(O_DARK, O_PEACH), 6)
    a.line([(20, 0), (-18, 9)], a.tone(O_DARK, O_PEACH), 6)


def well(a):
    if a.mac:
        for x in (-14, 14):
            a.line([(x, 12), (x, 33)], O_DARK, 4)
        a.poly([(-23, 32), (23, 32), (0, 49)], RED, O_DARK, 4)
        a.box(-19, 0, 19, 17, SKY, O_DARK, 4)
        return
    a.line([(-15, 10), (-15, 32)], O_DARK, 5)
    a.line([(15, 10), (15, 32)], O_DARK, 5)
    a.poly([(-24, 31), (24, 31), (0, 47)], RED, O_DARK, 4)
    a.line([(0, 31), (0, 22)], O_DARK, 3)
    a.box(-20, 0, 20, 15, a.tone(WHITE, SKY), O_DARK, 4.5)
    a.line([(-18, 8), (18, 8)], O_DARK, 3)
    a.line([(-6, 9), (-6, 14)], O_DARK, 3)
    a.line([(7, 1), (7, 7)], O_DARK, 3)


def snowman(a):
    if a.mac:
        a.oval(0, 12, 14, 13, ICE, O_DARK, 4)
        a.oval(0, 30, 10, 10, ICE, O_DARK, 4)
        a.box(-7, 40, 7, 48, O_DARK, O_DARK, 2)
        a.line([(-12, 40), (12, 40)], O_DARK, 4)
        a.poly([(0, 31), (0, 27), (9, 28)], ORANGE, ORANGE, 1.5)
        a.oval(-4, 33, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    a.oval(0, 11, 13, 12, a.tone(WHITE, "#dcecf2"), O_DARK, 4)
    a.oval(0, 30, 9, 9, a.tone(WHITE, "#dcecf2"), O_DARK, 4)
    a.box(-7, 39, 7, 48, O_DARK, O_DARK, 2)
    a.line([(-12, 39), (12, 39)], O_DARK, 4)
    a.poly([(1, 31), (1, 27), (14, 27)], a.tone(RED, ORANGE), O_DARK, 2)
    a.oval(-4, 33, 1, 1, O_DARK, O_DARK, 2)
    for y in (9, 16):
        a.oval(0, y, 1, 1, O_DARK, O_DARK, 2)


def balloon(a):
    if a.mac:
        a.line([(-7, 18), (-5, 9)], O_DARK, 3)
        a.line([(7, 18), (5, 9)], O_DARK, 3)
        a.poly([(-7, 15)] + [(-x, y) for x, y in arc(0, 32, 18, -20, 200, 24, 17)] + [(7, 15)], YELLOW, O_DARK, 4)
        a.poly([(-3, 17), (-6, 33), (-3, 47), (3, 47), (6, 33), (3, 17)], RED, RED, 1)
        a.box(-5, 0, 5, 8, BROWN, O_DARK, 4)
        return
    a.line([(-9, 20), (-5, 9)], O_DARK, 3)
    a.line([(9, 20), (5, 9)], O_DARK, 3)
    a.poly([(-8, 16)] + [(-x, y) for x, y in arc(0, 32, 18, -20, 200, 24, 17)] + [(8, 16)], a.tone(WHITE, YELLOW), O_DARK, 4)
    a.poly([(-3, 16), (-7, 33), (-3, 48), (3, 48), (7, 33), (3, 16)], RED, O_DARK, 3)
    a.box(-6, 0, 6, 9, BROWN, O_DARK, 4)


def deer(a):
    if a.mac:
        a.line([(-8, 36), (-5, 49)], O_PEACH, 3)
        a.line([(-6, 43), (1, 47)], O_PEACH, 3)
        a.line([(-13, 36), (-17, 49)], O_PEACH, 3)
        a.poly([(-9, 0), (-4, 0), (-3, 11), (9, 11), (11, 0), (16, 0), (19, 24), (-2, 25), (-6, 38), (-14, 39), (-24, 32), (-22, 28), (-13, 27)], PEACH, O_DARK, 4)
        a.oval(-13, 33, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    for x in (-7, -2, 11, 16):
        a.line([(x, 0), (x, 14)], O_DARK, 4)
    a.poly([(-10, 13), (17, 13), (20, 22), (16, 26), (-4, 25)], PEACH, O_DARK, 4)
    a.poly([(-10, 14), (-2, 25), (-7, 37), (-13, 39), (-23, 33), (-22, 29), (-14, 29)], PEACH, O_DARK, 4)
    a.line([(-9, 38), (-3, 43)], O_DARK, 4)
    a.line([(-13, 39), (-13, 52)], O_DARK, 3)
    a.line([(-13, 45), (-19, 50)], O_DARK, 3)
    a.oval(-14, 34, 1, 1, O_DARK, O_DARK, 2)


def stork(a):
    if a.mac:
        a.bar([(6, 2), (6, 16)], RED, 3, 3)
        a.poly([(-10, 48), (-10, 34), (-34, 37)], RED, O_DARK, 3)
        a.poly([(-15, 44), (-5, 44), (-3, 29), (20, 27), (12, 15), (-4, 15), (-11, 24)], PURE, O_DARK, 4)
        a.poly([(5, 27), (20, 27), (13, 17)], O_DARK, O_DARK, 2)
        a.oval(-10, 40, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    a.line([(1, 0), (1, 18)], a.tone(O_DARK, RED), 3.5)
    a.line([(8, 18), (8, 9), (2, 9)], a.tone(O_DARK, RED), 3.5)
    a.poly([(-8, 20), (0, 16), (14, 18), (22, 24), (6, 31), (-6, 30)], a.tone(WHITE, PURE), O_DARK, 4)
    a.poly([(8, 19), (25, 22), (14, 27)], O_DARK, O_DARK, 3)
    a.poly([(-9, 24), (-3, 29), (-7, 41), (-13, 41)], a.tone(WHITE, PURE), O_DARK, 4)
    a.oval(-11, 44, 5, 5, a.tone(WHITE, PURE), O_DARK, 4)
    a.line([(-16, 43), (-30, 37)], a.tone(O_DARK, RED), 4)
    a.oval(-12, 45, .8, .8, O_DARK, O_DARK, 1.5)


def bicycle(a):
    if a.mac:
        for x in (-17, 17):
            a.oval(x, 12, 12, 12, ICE, O_DARK, 4)
        a.line([(17, 12), (8, 29), (-12, 29), (0, 12), (8, 29)], O_DARK, 4)
        a.line([(-17, 12), (-10, 38), (-17, 39)], O_DARK, 4)
        a.line([(8, 29), (10, 35)], O_DARK, 4)
        a.line([(4, 36), (15, 36)], O_DARK, 5)
        return
    for x in (-17, 17):
        a.oval(x, 11, 11, 11, a.tone(WHITE, "#dcecf2"), O_DARK, 4)
        a.oval(x, 11, 1, 1, O_DARK, O_DARK, 2)
    a.line([(17, 11), (8, 27), (-11, 27), (0, 11), (17, 11)], a.tone(O_DARK, SLATE), 4)
    a.line([(0, 11), (10, 32)], a.tone(O_DARK, SLATE), 4)
    a.line([(5, 33), (15, 33)], O_DARK, 5)
    a.line([(-17, 11), (-10, 34), (-17, 36)], O_DARK, 4)


def horse(a):
    if a.mac:
        a.line([(17, 23), (26, 18), (26, 8)], O_DARK, 5)
        a.poly([(-10, 0), (-4, 0), (-3, 11), (10, 11), (12, 0), (18, 0), (19, 26), (-1, 26), (-5, 45), (-12, 42), (-26, 31), (-22, 25), (-12, 27)], O_PEACH, O_DARK, 4)
        a.line([(-4, 44), (3, 28)], O_DARK, 5)
        a.oval(-13, 35, 1.3, 1.5, O_DARK, O_DARK, 1.5)
        return
    a.line([(18, 24), (25, 20), (26, 8)], O_DARK, 6)
    for x in (-8, -2, 11, 17):
        a.line([(x, 0), (x, 13)], O_DARK, 4.5)
    a.poly([(-11, 12), (18, 12), (20, 24), (14, 27), (-3, 26)], a.tone(BROWN, O_PEACH), O_DARK, 4)
    a.poly([(-12, 14), (-1, 27), (-5, 42), (-12, 43), (-26, 31), (-22, 26), (-14, 29)], a.tone(BROWN, O_PEACH), O_DARK, 4)
    a.line([(-8, 43), (-7, 48)], O_DARK, 4)
    a.line([(-3, 43), (3, 28)], O_DARK, 6)
    a.oval(-13, 36, 1, 1, WHITE, WHITE, 1.5)


# Common, rare (from index 12), legendary (from index 20)
FINDS = [("Katze", cat), ("Hund", dog), ("Ente", duck), ("Igel", hedgehog), ("Blumen", flowers), ("Parkbank", bench),
         ("Laterne", lamp), ("Briefkasten", mailbox), ("Fliegenpilz", toadstool), ("Schaf", sheep),
         ("Bücherstapel", books), ("Schnecke", snail),
         ("Fuchs", fox), ("Eule", owl), ("Pinguin", penguin), ("Zelt", tent), ("Lagerfeuer", campfire), ("Brunnen", well),
         ("Schneemann", snowman), ("Ballon", balloon),
         ("Reh", deer), ("Storch", stork), ("Fahrrad", bicycle), ("Pferd", horse)]
