"""What is inside the shops on 5th Avenue that you can walk into. The rooms are made up; nothing in them copies a real business.

ROOMS says which buildings are open, which of their doors stands open, how deep the room goes and who furnishes it.
antigo.py leaves the way in free, and shops() here builds the rooms. In a room you read positions from the street: x grows to your left, y is 0
at the front wall and goes negative towards the back. Everything called Shop... is solid in the game, by its real shape.
"""
import math
import random

import antigo
from antigo import CURB, quad

rnd = random.Random(11)
CLOTH = ("PaintNavy", "PaintMaroon", "PaintCream", "PaintGreen", "PaintBlack", "PaintTeal", "PaintWhite", "PaintGold", "PaintOlive", "PaintRed")


def materials(textured, plain):
    for name, tint in {"Red": (0.30, 0.05, 0.05), "Grey": (0.24, 0.24, 0.26), "Green": (0.07, 0.17, 0.11), "Blue": (0.06, 0.10, 0.22), "Tan": (0.45, 0.35, 0.24)}.items():
        textured("Carpet" + name, "Stucco", 1.2, tint)
    textured("Boards", "Wood", 1.1, (0.72, 0.52, 0.36))
    textured("BoardsDark", "Wood", 1.1, (0.28, 0.17, 0.11))
    textured("LinoRed", "Lino", 1.2, (0.85, 0.42, 0.38))
    for name, tint in {"Dark": (0.21, 0.15, 0.13), "Yellow": (0.88, 0.72, 0.42), "Teal": (0.25, 0.45, 0.46), "Grey": (0.48, 0.49, 0.51), "Navy": (0.11, 0.14, 0.25)}.items():
        textured("Plaster" + name, "Plaster", 3.0, tint)
    for name, color in {"White": (0.74, 0.72, 0.68), "Cream": (0.72, 0.62, 0.46), "Rose": (0.66, 0.42, 0.40), "Sage": (0.42, 0.50, 0.38), "Teal": (0.20, 0.38, 0.39), "Grey": (0.42, 0.43, 0.45)}.items():
        plain("Drywall" + name, color, 0.85)
    textured("Marble", "Concrete", 1.5, (1.25, 1.2, 1.1))
    plain("MovieScreen", (0.55, 0.65, 0.85), 0.9, glow=1.2)
    plain("Felt", (0.015, 0.20, 0.08), 0.95)
    plain("Mirror", (0.80, 0.83, 0.85), 0.03, 1)
    plain("Vinyl", (0.42, 0.025, 0.02), 0.35)
    plain("VinylBlack", (0.02, 0.02, 0.022), 0.35)
    plain("Gem", (0.75, 0.88, 1.0), 0.02, 0.2)
    plain("GoldMetal", (0.85, 0.55, 0.16), 0.22, 1)
    plain("Bottle", (0.10, 0.045, 0.01), 0.08)
    plain("Leaf", (0.05, 0.16, 0.035), 0.7)
    plain("Petal", (0.75, 0.10, 0.22), 0.7)
    plain("PetalYellow", (0.90, 0.60, 0.05), 0.7)
    plain("PetalWhite", (0.85, 0.82, 0.80), 0.7)


# ---------- furniture ----------
def legs(p, x, y, top, mat, r=0.018):
    for i in (-1, 1):
        for j in (-1, 1):
            p.tube((i * x, j * y, 0), (i * x, j * y, top), r, mat, sides=8)


def furniture(Part, KIT):
    p = Part("ShopTable")  # cafe table for four
    p.tube((0, 0, 0), (0, 0, 0.03), 0.28, "PaintBlack", 0.24, 20)
    p.tube((0, 0, 0.03), (0, 0, 0.72), 0.035, "Chrome", sides=12)
    p.box(-0.4, 0.4, -0.4, 0.4, 0.72, 0.755, "Wood", 0.012)
    p.box(-0.06, 0.0, -0.05, 0.05, 0.755, 0.85, "Chrome", 0.006)  # napkins, salt and pepper
    for x, m in ((0.05, "PaintWhite"), (0.10, "PaintBlack")):
        p.tube((x, 0, 0.755), (x, 0, 0.83), 0.017, m, 0.013, 10)
    p.done()

    p = Part("ShopChair")  # you sit facing +Y
    legs(p, 0.18, 0.18, 0.44, "Chrome", 0.012)
    p.box(-0.21, 0.21, -0.21, 0.21, 0.44, 0.50, "Vinyl", 0.02)
    for x in (-0.18, 0.18):
        p.tube((x, -0.19, 0.44), (x, -0.23, 0.88), 0.012, "Chrome", sides=8)
    p.box(-0.2, 0.2, -0.25, -0.21, 0.62, 0.88, "Vinyl", 0.015)
    p.done()

    p = Part("ShopStool")
    p.tube((0, 0, 0), (0, 0, 0.03), 0.2, "Chrome", 0.17, 20)
    p.tube((0, 0, 0.03), (0, 0, 0.68), 0.03, "Chrome", sides=12)
    p.tube((0, 0, 0.25), (0, 0, 0.27), 0.16, "Chrome", 0.16, 20)
    p.tube((0, 0, 0.66), (0, 0, 0.71), 0.185, "Chrome", 0.185, 20)
    p.tube((0, 0, 0.71), (0, 0, 0.77), 0.18, "Vinyl", 0.165, 20)
    p.done()

    p = Part("ShopBooth")  # against a wall on -X: two benches and a table
    p.box(-0.6, 0.55, -0.34, 0.34, 0.72, 0.76, "Wood", 0.01)
    p.tube((0.3, 0, 0), (0.3, 0, 0.72), 0.04, "Chrome", sides=12)
    p.box(-0.56, -0.48, -0.06, 0.06, 0.76, 0.86, "Chrome", 0.006)
    for x, m in ((-0.42, "PaintRed"), (-0.35, "PaintGold")):
        p.tube((x, 0, 0.76), (x, 0, 0.92), 0.028, m, 0.022, 12)
        p.tube((x, 0, 0.92), (x, 0, 0.96), 0.02, m, 0.004, 10)
    for s in (-1, 1):
        y = lambda a, b: sorted((s * a, s * b))
        p.box(-0.6, 0.58, *y(0.42, 0.95), 0, 0.36, "PaintBlack")
        p.box(-0.6, 0.6, *y(0.40, 0.90), 0.36, 0.48, "Vinyl", 0.035)
        p.box(-0.6, 0.6, *y(0.84, 0.97), 0.44, 1.10, "Vinyl", 0.035)
        p.box(-0.6, 0.62, *y(0.83, 0.98), 1.10, 1.14, "Chrome", 0.008)
    p.done()

    p = Part("ShopSofa")  # you sit facing +Y
    p.box(-1.0, 1.0, -0.42, 0.42, 0.08, 0.30, "CarpetTan", 0.03)
    for x0, x1 in ((-0.8, -0.005), (0.005, 0.8)):
        p.box(x0, x1, -0.2, 0.44, 0.30, 0.46, "CarpetTan", 0.05)
        p.box(x0, x1, -0.36, -0.16, 0.44, 0.82, "CarpetTan", 0.06)
    p.box(-0.8, 0.8, -0.45, -0.3, 0.25, 0.76, "CarpetTan", 0.04)
    for x0, x1 in ((-1.02, -0.8), (0.8, 1.02)):
        p.box(x0, x1, -0.45, 0.43, 0.08, 0.62, "CarpetTan", 0.05)
    for x in (-0.9, 0.9):
        for y in (-0.36, 0.36):
            p.box(x - 0.03, x + 0.03, y - 0.03, y + 0.03, 0, 0.09, "Wood")
    p.done()

    p = Part("ShopArmchair")
    p.box(-0.42, 0.42, -0.4, 0.4, 0.1, 0.32, "CarpetGreen", 0.03)
    p.box(-0.27, 0.27, -0.2, 0.42, 0.30, 0.47, "CarpetGreen", 0.05)
    p.box(-0.3, 0.3, -0.45, -0.2, 0.28, 0.95, "CarpetGreen", 0.06)
    for x0, x1 in ((-0.44, -0.27), (0.27, 0.44)):
        p.box(x0, x1, -0.42, 0.41, 0.1, 0.62, "CarpetGreen", 0.05)
    legs(p, 0.34, 0.32, 0.11, "Wood", 0.025)
    p.done()

    p = Part("ShopCoffeeTable")
    p.box(-0.55, 0.55, -0.3, 0.3, 0.38, 0.42, "Boards", 0.012)
    p.box(-0.5, 0.5, -0.25, 0.25, 0.12, 0.14, "Boards")
    for x in (-0.5, 0.5):
        for y in (-0.25, 0.25):
            p.box(x - 0.03, x + 0.03, y - 0.03, y + 0.03, 0, 0.38, "Boards", 0.006)
    for i in range(3):
        p.box(0.1, 0.34, -0.12, 0.05, 0.42 + i * 0.025, 0.442 + i * 0.025, CLOTH[i], 0.002, spin=i * 9)
    p.done()

    p = Part("ShopFloorLamp")
    p.tube((0, 0, 0), (0, 0, 0.03), 0.15, "PaintBlack", 0.13, 20)
    p.tube((0, 0, 0.03), (0, 0, 1.45), 0.013, "GoldMetal", sides=8)
    p.tube((0, 0, 1.36), (0, 0, 1.64), 0.21, "Bulb", 0.13, 20)
    p.done()

    p = Part("ShopPlant")
    p.tube((0, 0, 0), (0, 0, 0.32), 0.13, "StuccoRust", 0.18, 16)
    p.tube((0, 0, 0.32), (0, 0, 0.35), 0.19, "StuccoRust", 0.19, 16)
    p.tube((0, 0, 0.35), (0, 0, 0.352), 0.16, "Rubber", sides=16)
    for i in range(16):
        t, lean, tall = i * 2.4, 0.10 + 0.20 * (i % 5) / 4, 1.25 - 0.09 * (i % 5)
        c, s = math.cos(t), math.sin(t)
        mid = (c * lean * 0.55, s * lean * 0.55, 0.35 + (tall - 0.35) * 0.65)
        tip = (c * lean * 1.35, s * lean * 1.35, tall - 0.12 * (i % 3))
        p.tube((c * 0.04, s * 0.04, 0.34), mid, 0.012, "Leaf", 0.045, 5)
        p.tube(mid, tip, 0.045, "Leaf", 0.004, 5)
    p.done()

    p = Part("ShopRack")  # clothes on hangers, 1.5 m
    for x in (-0.75, 0.75):
        p.box(x - 0.02, x + 0.02, -0.25, 0.25, 0, 0.04, "Chrome", 0.005)
        p.tube((x, 0, 0.03), (x, 0, 1.45), 0.016, "Chrome", sides=10)
    p.tube((-0.75, 0, 1.45), (0.75, 0, 1.45), 0.016, "Chrome", sides=10)
    x = -0.68
    while x < 0.68:
        m, low = rnd.choice(CLOTH), rnd.choice((0.55, 0.62, 0.7))
        w, t = rnd.uniform(0.17, 0.21), rnd.uniform(0.018, 0.028)
        p.tube((x, 0, 1.38), (x, 0, 1.47), 0.004, "Chrome", sides=5)
        quads = [(w, low), (w * 0.95, 1.22), (0.05, 1.37), (-0.05, 1.37), (-w * 0.95, 1.22), (-w, low)]
        side_on(p, quads, x - t, x + t, m)
        x += rnd.uniform(0.06, 0.085)
    p.done()

    p = Part("ShopGownRack")  # long white dresses, 1.5 m
    for x in (-0.75, 0.75):
        p.box(x - 0.02, x + 0.02, -0.25, 0.25, 0, 0.04, "GoldMetal", 0.005)
        p.tube((x, 0, 0.03), (x, 0, 1.75), 0.016, "GoldMetal", sides=10)
    p.tube((-0.75, 0, 1.75), (0.75, 0, 1.75), 0.016, "GoldMetal", sides=10)
    for i in range(11):
        x, t = -0.66 + i * 0.132, 0.04 + 0.012 * (i % 3)
        p.tube((x, 0, 1.68), (x, 0, 1.77), 0.004, "Chrome", sides=5)
        side_on(p, [(0.33, 0.12 + 0.05 * (i % 2)), (0.12, 1.15), (0.16, 1.45), (0.05, 1.67), (-0.05, 1.67), (-0.16, 1.45), (-0.12, 1.15), (-0.33, 0.12 + 0.05 * (i % 2))], x - t, x + t, ("PetalWhite", "PaintCream", "PetalWhite", "PaintWhite")[i % 4])
    p.done()

    p = Part("ShopOddments")  # two-sided shelf of secondhand things, 2.4 m
    p.box(-1.2, 1.2, -0.4, 0.4, 0, 0.1, "MetalDark", 0.008)
    p.box(-1.2, 1.2, -0.015, 0.015, 0.1, 1.45, "MetalWhite")
    for level, z in enumerate((0.1, 0.55, 1.0)):
        p.box(-1.2, 1.2, -0.38, 0.38, z, z + 0.022, "MetalWhite", 0.004)
        for s in (-1, 1):
            x, z1 = -1.12, z + 0.022
            while x < 1.0:
                kind, y, m = rnd.randrange(6), s * 0.2, rnd.choice(CLOTH)
                if kind < 2:  # a row of books
                    for _ in range(rnd.randint(5, 9)):
                        w = rnd.uniform(0.02, 0.045)
                        p.box(x, x + w, *sorted((s * 0.12, s * 0.3)), z1, z1 + rnd.uniform(0.18, 0.27), rnd.choice(CLOTH), 0.002)
                        x += w + 0.002
                elif kind == 2:  # vase
                    p.tube((x + 0.08, y, z1), (x + 0.08, y, z1 + 0.14), 0.045, m, 0.08, 16)
                    p.tube((x + 0.08, y, z1 + 0.14), (x + 0.08, y, z1 + 0.26), 0.08, m, 0.035, 16)
                    x += 0.17
                elif kind == 3:  # table lamp
                    p.tube((x + 0.1, y, z1), (x + 0.1, y, z1 + 0.16), 0.06, m, 0.02, 14)
                    p.tube((x + 0.1, y, z1 + 0.16), (x + 0.1, y, z1 + 0.33), 0.1, "PaintCream", 0.06, 18)
                    x += 0.22
                elif kind == 4:  # stack of plates
                    for k in range(5):
                        p.tube((x + 0.11, y, z1 + k * 0.014), (x + 0.11, y, z1 + 0.012 + k * 0.014), 0.07, "PaintWhite" if k % 2 else m, 0.11, 20)
                    x += 0.24
                else:  # an old radio
                    p.box(x, x + 0.3, *sorted((s * 0.1, s * 0.3)), z1, z1 + 0.2, "Wood", 0.02)
                    p.box(x + 0.03, x + 0.18, *sorted((s * 0.3, s * 0.305)), z1 + 0.04, z1 + 0.16, "PaintCream")
                    p.tube((x + 0.24, s * 0.3, z1 + 0.1), (x + 0.24, s * 0.315, z1 + 0.1), 0.025, "PaintBlack", sides=14)
                    x += 0.32
                x += rnd.uniform(0.03, 0.1)
    p.done()

    p = Part("ShopFolded")  # low table of folded clothes
    p.box(-0.7, 0.7, -0.4, 0.4, 0.70, 0.74, "Boards", 0.01)
    p.box(-0.66, 0.66, -0.36, 0.36, 0.22, 0.25, "Boards")
    for x in (-0.64, 0.64):
        for y in (-0.34, 0.34):
            p.box(x - 0.035, x + 0.035, y - 0.035, y + 0.035, 0, 0.7, "Boards")
    for i in range(4):
        for j in range(2):
            m = CLOTH[(i * 3 + j) % 10]
            for k in range(3 + (i + j) % 3):
                p.box(-0.62 + i * 0.32, -0.36 + i * 0.32, -0.34 + j * 0.36, -0.03 + j * 0.36, 0.742 + k * 0.035, 0.774 + k * 0.035, m, 0.012)
    p.done()

    for name, cloth, long in (("ShopGown", "PetalWhite", True), ("ShopMannequin", "PaintNavy", False)):
        p = Part(name)
        p.tube((0, 0, 0), (0, 0, 0.025), 0.2, "Chrome", 0.18, 20)
        p.tube((0, 0, 0.02), (0, 0, 0.9), 0.012, "Chrome", sides=8)
        if long:
            for z0, z1, r0, r1 in ((0.04, 0.5, 0.46, 0.33), (0.5, 0.98, 0.33, 0.14), (0.98, 1.22, 0.13, 0.17)):
                p.tube((0, 0, z0), (0, 0, z1), r0, cloth, r1, 28)
        else:
            for x in (-0.085, 0.085):
                p.tube((x, 0, 0.12), (x, 0, 0.92), 0.065, "PaintBlack", 0.085, 14)
            p.tube((0, 0, 0.88), (0, 0, 1.38), 0.155, cloth, 0.19, 20)
        p.tube((0, 0, 1.2), (0, 0, 1.42), 0.165, "PaintCream" if long else cloth, 0.10, 20)
        for x in (-1, 1):
            p.tube((x * 0.17, 0, 1.36), (x * 0.25, 0.02, 0.95), 0.042, "PaintCream" if long else cloth, 0.034, 10)
        p.tube((0, 0, 1.40), (0, 0, 1.53), 0.045, "PaintCream", sides=12)
        p.ball((0, 0.01, 1.63), 0.1, "PaintCream", 1.25)
        p.done()

    p = Part("ShopCase")  # glass jewelry case, 1.5 m. Customers stand on +Y
    p.box(-0.75, 0.75, -0.27, 0.27, 0.05, 0.62, "BoardsDark", 0.008)
    p.box(-0.72, 0.72, -0.24, 0.22, 0, 0.05, "Rubber")
    p.box(-0.73, 0.73, -0.25, 0.25, 0.62, 0.64, "PaintNavy")
    for x in (-0.74, 0.74):
        for y in (-0.26, 0.26):
            p.box(x - 0.01, x + 0.01, y - 0.01, y + 0.01, 0.62, 1.0, "GoldMetal")
    for y in (-0.26, 0.26):
        p.box(-0.75, 0.75, y - 0.01, y + 0.01, 0.99, 1.01, "GoldMetal")
    for y in (-0.262, 0.258):
        p.box(-0.73, 0.73, y, y + 0.004, 0.64, 0.99, "Glass")
    for x in (-0.742, 0.738):
        p.box(x, x + 0.004, -0.25, 0.25, 0.64, 0.99, "Glass")
    p.box(-0.74, 0.74, -0.25, 0.25, 0.996, 1.002, "Glass")
    for i in range(5):
        x = -0.58 + i * 0.29
        p.box(x - 0.12, x + 0.12, -0.18, 0.18, 0.64, 0.665, "PaintCream", 0.004)
        for j in range(6):
            a, b = x - 0.07 + (j % 3) * 0.07, -0.08 + (j // 3) * 0.16
            if i % 2:
                p.tube((a, b, 0.665), (a, b, 0.672), 0.018, "GoldMetal", 0.018, 12)
                p.ball((a, b + 0.018, 0.68), 0.009, "Gem", detail=1)
            else:
                p.box(a - 0.008, a + 0.008, b - 0.05, b + 0.05, 0.665, 0.672, "Chrome" if j % 2 else "GoldMetal")
                p.tube((a, b, 0.665), (a, b, 0.68), 0.018, "GoldMetal" if j % 2 else "Chrome", 0.016, 12)
    p.done()

    p = Part("ShopPool")  # 8-foot pool table, long along X
    for x in (-0.95, 0.95):
        for y in (-0.42, 0.42):
            p.box(x - 0.08, x + 0.08, y - 0.08, y + 0.08, 0, 0.6, "BoardsDark", 0.02)
    p.box(-1.22, 1.22, -0.66, 0.66, 0.55, 0.76, "BoardsDark", 0.015)
    p.box(-1.13, 1.13, -0.57, 0.57, 0.76, 0.772, "Felt")
    for s in (-1, 1):
        p.box(-1.32, 1.32, *sorted((s * 0.60, s * 0.76)), 0.72, 0.82, "BoardsDark", 0.02)
        p.box(*sorted((s * 1.16, s * 1.32)), -0.76, 0.76, 0.72, 0.82, "BoardsDark", 0.02)
        for x0, x1 in ((-1.06, -0.07), (0.07, 1.06)):
            p.box(x0, x1, *sorted((s * 0.55, s * 0.61)), 0.772, 0.812, "Felt")
        p.box(*sorted((s * 1.11, s * 1.17)), -0.48, 0.48, 0.772, 0.812, "Felt")
        for x in (-1.12, 0, 1.12):
            p.tube((x, s * 0.575, 0.7721), (x, s * 0.575, 0.8221), 0.058, "Rubber", sides=16)
    balls = [(-0.7, 0.0, "PaintWhite")]
    for row in range(5):
        for k in range(row + 1):
            balls.append((0.45 + row * 0.05, (k - row / 2) * 0.058, ("PaintGold", "PaintBlue", "PaintRed", "PaintGreen", "PaintMaroon", "PaintBlack")[(row * 2 + k) % 6]))
    for x, y, m in balls:
        p.ball((x, y, 0.80), 0.0285, m)
    p.tube((-1.0, -0.35, 0.835), (0.35, 0.68, 0.835), 0.012, "Wood", 0.007, 8)
    p.done()

    p = Part("ShopCues")  # wall rack, back at y = 0
    p.box(-0.45, 0.45, 0, 0.03, 0.7, 1.6, "BoardsDark", 0.008)
    p.box(-0.45, 0.45, 0, 0.11, 0.72, 0.76, "BoardsDark", 0.008)
    p.box(-0.45, 0.45, 0, 0.09, 1.45, 1.49, "BoardsDark", 0.008)
    for i in range(6):
        x = -0.35 + i * 0.14
        p.tube((x, 0.075, 0.765), (x, 0.06, 2.0), 0.014, "Wood" if i % 3 else "PaintBlack", 0.006, 8)
    p.done()

    p = Part("ShopBottles")  # back bar, 2.4 m, back at y = 0
    p.box(-1.2, 1.2, 0, 0.5, 0, 0.95, "BoardsDark", 0.01)
    p.box(-1.24, 1.24, 0, 0.54, 0.95, 1.0, "BoardsDark", 0.012)
    for x in (-0.8, 0, 0.8):
        p.box(x - 0.36, x + 0.36, 0.5, 0.515, 0.12, 0.85, "BoardsDark", 0.01)
        p.tube((x + 0.25, 0.53, 0.45), (x + 0.25, 0.53, 0.6), 0.008, "GoldMetal", sides=8)
    p.box(-1.15, 1.15, 0, 0.012, 1.0, 2.2, "Mirror")
    for x in (-1.2, 1.16):
        p.box(x, x + 0.04, 0, 0.26, 1.0, 2.3, "BoardsDark", 0.006)
    p.box(-1.24, 1.24, 0, 0.3, 2.2, 2.34, "BoardsDark", 0.012)
    for z in (1.0, 1.36, 1.74):
        if z > 1:
            p.box(-1.16, 1.16, 0.02, 0.22, z - 0.02, z, "BoardsDark")
        x = -1.08
        while x < 1.08:
            m = rnd.choice(("Bottle", "PaintGreen", "PaintWhite", "Bottle", "PaintGold", "Chrome"))
            h = rnd.uniform(0.16, 0.2)
            p.tube((x, 0.12, z), (x, 0.12, z + h), 0.034, m, sides=10)
            p.tube((x, 0.12, z + h), (x, 0.12, z + h + 0.045), 0.034, m, 0.012, 10)
            p.tube((x, 0.12, z + h + 0.045), (x, 0.12, z + h + 0.1), 0.012, m, sides=8)
            p.box(x - 0.022, x + 0.022, 0.1535, 0.1565, z + 0.04, z + 0.12, rnd.choice(("PaintCream", "PaintBlack", "PaintRed")))
            x += rnd.uniform(0.085, 0.12)
    p.done()

    p = Part("ShopTaps")  # beer taps for a bar top. The bartender stands on -Y
    for x in (-0.35, 0.35):
        p.tube((x, 0, 0), (x, 0, 0.32), 0.03, "Chrome", sides=12)
    p.tube((-0.42, 0, 0.32), (0.42, 0, 0.32), 0.045, "Chrome", sides=14)
    for i, m in enumerate(("PaintRed", "PaintGold", "PaintGreen", "PaintNavy", "PaintWhite")):
        x = -0.32 + i * 0.16
        p.tube((x, -0.03, 0.32), (x, -0.12, 0.25), 0.011, "Chrome", sides=8)
        p.tube((x, -0.03, 0.35), (x, -0.05, 0.56), 0.016, m, 0.024, 10)
    p.done()

    p = Part("ShopStation")  # hairdresser's mirror and shelf, back at y = 0
    p.box(-0.45, 0.45, 0, 0.03, 0.95, 2.0, "Boards", 0.01)
    p.box(-0.39, 0.39, 0.03, 0.036, 1.01, 1.94, "Mirror")
    p.box(-0.55, 0.55, 0, 0.36, 0.80, 0.85, "Boards", 0.01)
    p.box(-0.5, 0.5, 0, 0.32, 0.55, 0.80, "PaintWhite", 0.006)
    p.box(-0.006, 0.006, 0.32, 0.325, 0.56, 0.79, "PaintBlack")
    for i, m in enumerate(("PaintTeal", "PaintWhite", "PaintMaroon", "PaintBlack")):
        p.tube((0.18 + i * 0.075, 0.14, 0.85), (0.18 + i * 0.075, 0.14, 1.0 + 0.02 * (i % 2)), 0.026, m, sides=12)
    p.tube((-0.36, 0.16, 0.89), (-0.18, 0.16, 0.89), 0.035, "PaintBlack", 0.028, 12)
    p.tube((-0.33, 0.16, 0.89), (-0.33, 0.27, 0.87), 0.018, "PaintBlack", sides=8)
    p.done()

    p = Part("ShopSalonChair")  # faces +Y
    p.tube((0, 0, 0), (0, 0, 0.05), 0.3, "Chrome", 0.28, 24)
    p.tube((0, 0, 0.05), (0, 0, 0.42), 0.05, "Chrome", sides=14)
    p.box(-0.26, 0.26, -0.24, 0.26, 0.42, 0.56, "VinylBlack", 0.04)
    p.box(-0.24, 0.24, -0.32, -0.2, 0.5, 1.02, "VinylBlack", 0.04)
    for x0, x1 in ((-0.33, -0.27), (0.27, 0.33)):
        p.box(x0, x1, -0.24, 0.2, 0.70, 0.75, "VinylBlack", 0.02)
        p.box(x0 + 0.015, x1 - 0.015, -0.2, -0.16, 0.45, 0.71, "Chrome")
    p.box(-0.2, 0.2, 0.36, 0.5, 0.16, 0.19, "Chrome", 0.008)
    p.tube((0, 0.1, 0.42), (0, 0.42, 0.18), 0.02, "Chrome", sides=8)
    p.done()

    p = Part("ShopTreadmill")  # you run towards +Y
    p.box(-0.4, 0.4, -0.9, 0.75, 0.04, 0.17, "PaintBlack", 0.02)
    p.box(-0.26, 0.26, -0.88, 0.6, 0.17, 0.178, "Rubber")
    for x in (-0.36, 0.36):
        p.tube((x, 0.55, 0.15), (x, 0.72, 1.25), 0.03, "MetalSteel", sides=10)
        p.tube((x, 0.70, 1.02), (x, 0.2, 0.98), 0.022, "Rubber", sides=10)
    p.box(-0.42, 0.42, 0.66, 0.78, 1.15, 1.42, "PaintBlack", 0.03)
    p.box(-0.2, 0.2, 0.652, 0.66, 1.2, 1.38, "Screen")
    p.done()

    p = Part("ShopBenchPress")  # head towards -Y
    p.box(-0.14, 0.14, -0.6, 0.65, 0.40, 0.48, "VinylBlack", 0.025)
    for y in (-0.5, 0.55):
        p.box(-0.03, 0.03, y - 0.03, y + 0.03, 0.04, 0.4, "PaintRed")
        p.box(-0.24, 0.24, y - 0.03, y + 0.03, 0, 0.05, "PaintRed", 0.006)
    for x in (-0.5, 0.5):
        p.box(x - 0.03, x + 0.03, -0.75, -0.69, 0, 1.25, "PaintRed", 0.006)
        p.box(x - 0.03, x + 0.03, -1.0, -0.3, 0, 0.05, "PaintRed", 0.006)
        p.box(x - 0.03, x + 0.03, -0.69, -0.62, 1.0, 1.04, "MetalSteel")
    p.box(-0.5, 0.5, -0.75, -0.69, 0.3, 0.36, "PaintRed", 0.006)
    p.tube((-1.05, -0.655, 1.055), (1.05, -0.655, 1.055), 0.014, "Chrome", sides=10)
    for s in (-1, 1):
        for i, r in enumerate((0.22, 0.22, 0.16)):
            p.tube((s * (0.72 + i * 0.05), -0.655, 1.055), (s * (0.76 + i * 0.05), -0.655, 1.055), r, "Rubber", sides=24)
    p.done()

    p = Part("ShopDumbbells")  # rack, 2 m, front faces +Y
    for x in (-1.0, 1.0):
        p.box(x - 0.03, x + 0.03, -0.25, 0.25, 0, 0.05, "MetalDark", 0.006)
        p.box(x - 0.03, x + 0.03, -0.2, -0.14, 0.05, 1.05, "MetalDark", 0.006)
    for row, z in enumerate((0.3, 0.65, 1.0)):
        y = 0.12 - row * 0.13
        p.box(-1.0, 1.0, y - 0.13, y + 0.13, z - 0.03, z, "MetalDark", 0.006)
        for i in range(8):
            x, r = -0.86 + i * 0.245, 0.045 + 0.012 * ((2 - row) + i / 8)
            p.tube((x, y - 0.09, z + r), (x, y + 0.09, z + r), 0.014, "Chrome", sides=8)
            for s in (-1, 1):
                p.tube((x, y + s * 0.05, z + r), (x, y + s * 0.12, z + r), r, "Rubber", sides=8)
    p.done()

    p = Part("ShopBin")  # record bin, 1.2 m, you flip through it from +Y
    p.box(-0.6, 0.6, -0.35, 0.35, 0, 0.55, "BoardsDark", 0.008)
    for x in (-0.6, -0.2, 0.2, 0.58):
        p.box(x, x + 0.02, -0.35, 0.35, 0.55, 0.82, "Boards")
    for y0, y1, z in ((-0.35, -0.33, 1.0), (0.33, 0.35, 0.78)):
        p.box(-0.6, 0.6, y0, y1, 0.55, z, "Boards")
    for col in range(3):
        y = -0.28
        while y < 0.28:
            tall = rnd.uniform(0.28, 0.315)
            p.box(-0.56 + col * 0.395, -0.245 + col * 0.395, y, y + 0.006, 0.56, 0.56 + tall, "Labels", label=rnd.randrange(32))
            y += rnd.uniform(0.022, 0.045)
    p.done()

    p = Part("ShopFlowers")  # a stand of three buckets
    for i, (m, z) in enumerate((("Petal", 0.0), ("PetalYellow", 0.18), ("PetalWhite", 0.36))):
        y = 0.35 - i * 0.35
        p.box(-0.6, 0.6, y - 0.17, y + 0.17, 0, z + 0.02, "Boards")
        for x in (-0.4, 0, 0.4):
            p.tube((x, y, z + 0.02), (x, y, z + 0.34), 0.11, "MetalSteel", 0.15, 16)
            for k in range(13):
                t, r = k * 2.4, 0.045 * math.sqrt(k)
                a, b, top = x + math.cos(t) * r * 1.25, y + math.sin(t) * r * 0.95, z + 0.62 + 0.06 * math.cos(k * 1.7) - r * 0.5
                p.tube((x + math.cos(t) * r * 0.5, y + math.sin(t) * r * 0.5, z + 0.3), (a, b, top), 0.005, "Leaf", sides=4)
                p.ball((a, b, top), 0.04, m if (k + i) % 4 else "PetalWhite", 0.7, detail=1)
            for k in range(6):
                t = k * 1.05
                p.tube((x, y, z + 0.32), (x + math.cos(t) * 0.17, y + math.sin(t) * 0.14, z + 0.5), 0.03, "Leaf", 0.002, 5)
    p.done()

    p = Part("ShopArcade")  # front faces +Y
    side_on(p, [(-0.4, 0), (0.32, 0), (0.32, 0.85), (0.42, 0.95), (0.05, 1.12), (0.0, 1.55), (0.22, 1.62), (0.22, 1.85), (-0.4, 1.85)], -0.33, -0.3, "PaintBlue")
    side_on(p, [(-0.4, 0), (0.32, 0), (0.32, 0.85), (0.42, 0.95), (0.05, 1.12), (0.0, 1.55), (0.22, 1.62), (0.22, 1.85), (-0.4, 1.85)], 0.3, 0.33, "PaintBlue")
    side_on(p, [(-0.38, 0), (0.28, 0), (0.28, 0.85), (0.38, 0.93), (0.03, 1.08), (-0.03, 1.55), (0.19, 1.63), (0.19, 1.83), (-0.38, 1.83)], -0.3, 0.3, "PaintBlack")
    quad(p, [(-0.24, 0.032, 1.1), (0.24, 0.032, 1.1), (0.24, -0.018, 1.5), (-0.24, -0.018, 1.5)][::-1], "NeonBlue", 0.004)
    p.box(-0.28, 0.28, 0.19, 0.196, 1.65, 1.81, "NeonRed")
    p.tube((-0.12, 0.25, 0.97), (-0.12, 0.25, 1.09), 0.008, "Chrome", sides=8)
    p.ball((-0.12, 0.25, 1.11), 0.022, "PaintRed")
    for i, m in enumerate(("PaintRed", "PaintGold", "PaintWhite")):
        p.tube((0.03 + i * 0.08, 0.24, 0.98), (0.03 + i * 0.08, 0.245, 1.01), 0.02, m, sides=12)
    p.box(-0.12, 0.12, 0.28, 0.288, 0.4, 0.68, "MetalSteel", 0.004)
    p.done()

    p = Part("ShopDental")  # patient lies with the feet towards +Y
    p.box(-0.3, 0.3, -0.35, 0.35, 0, 0.06, "PaintWhite", 0.015)
    p.box(-0.12, 0.12, -0.2, 0.15, 0.06, 0.45, "PaintWhite", 0.03)
    p.box(-0.28, 0.28, -0.3, 0.35, 0.45, 0.57, "PaintTeal", 0.05)
    for a, b in (((0.35, 0.47), (1.05, 0.36)), ((-0.28, 0.5), (-1.0, 0.82)), ((-0.98, 0.84), (-1.25, 0.93))):
        w = 0.25 if a[0] > -0.5 else 0.12
        quad(p, [(-w, a[0], a[1] + 0.09), (w, a[0], a[1] + 0.09), (w, b[0], b[1] + 0.09), (-w, b[0], b[1] + 0.09)][:: 1 if b[0] > a[0] else -1], "PaintTeal", 0.1)
    p.tube((-0.55, -0.1, 0), (-0.55, -0.1, 0.03), 0.22, "PaintWhite", 0.2, 20)
    p.tube((-0.55, -0.1, 0.03), (-0.55, -0.1, 1.95), 0.03, "PaintWhite", sides=12)
    p.tube((-0.55, -0.1, 1.95), (-0.1, -0.7, 1.8), 0.02, "PaintWhite", sides=10)
    p.tube((-0.1, -0.7, 1.72), (-0.1, -0.7, 1.80), 0.13, "Bulb", 0.09, 20)
    p.tube((-0.55, -0.1, 0.95), (-0.3, 0.3, 0.95), 0.02, "PaintWhite", sides=10)
    p.box(-0.45, -0.05, 0.15, 0.45, 0.95, 0.98, "Chrome", 0.006)
    p.done()

    p = Part("ShopSeats")  # five cinema seats, 2.8 m. You look towards +Y
    for i in range(5):
        x = -1.12 + i * 0.56
        p.box(x - 0.23, x + 0.23, -0.05, 0.4, 0.38, 0.5, "CarpetRed", 0.04)
        quad(p, [(x - 0.23, -0.02, 0.42), (x + 0.23, -0.02, 0.42), (x + 0.23, -0.18, 1.0), (x - 0.23, -0.18, 1.0)][::-1], "CarpetRed", 0.09)
    for i in range(6):
        x = -1.4 + i * 0.56
        p.box(x - 0.03, x + 0.03, -0.15, 0.36, 0, 0.62, "PaintBlack", 0.01)
        p.box(x - 0.04, x + 0.04, -0.12, 0.38, 0.62, 0.66, "Wood", 0.01)
    p.done()

    p = Part("ShopDesk")  # you sit on -Y; visitors on +Y
    p.box(-0.8, 0.8, -0.4, 0.4, 0.72, 0.76, "Boards", 0.01)
    p.box(-0.78, -0.4, -0.36, 0.34, 0.05, 0.72, "Boards", 0.006)
    p.box(0.74, 0.78, -0.36, 0.34, 0, 0.72, "Boards")
    p.box(-0.4, 0.74, 0.3, 0.32, 0.2, 0.72, "Boards")
    for z in (0.14, 0.36, 0.58):
        p.box(-0.75, -0.43, -0.368, -0.36, z - 0.06, z + 0.1, "Wood", 0.004)
        p.box(-0.63, -0.55, -0.385, -0.368, z + 0.02, z + 0.035, "Chrome")
    p.box(-0.02, 0.46, -0.02, 0.01, 0.92, 1.2, "PaintBlack", 0.006)
    p.box(0.0, 0.44, -0.025, -0.02, 0.94, 1.18, "Screen")
    p.box(0.19, 0.25, 0.01, 0.03, 0.78, 1.0, "PaintBlack")
    p.box(0.1, 0.34, -0.08, 0.08, 0.76, 0.775, "PaintBlack", 0.004)
    p.box(0.02, 0.42, -0.3, -0.16, 0.76, 0.785, "PaintBlack", 0.006)
    for i in range(4):
        p.box(-0.66, -0.44, -0.1, 0.2, 0.76 + i * 0.006, 0.764 + i * 0.006, "PaintWhite", spin=i * 7 - 8)
    p.done()

    p = Part("ShopCandy")  # wall of candy bins, 2 m, back at y = 0
    p.box(-1.0, 1.0, 0, 0.45, 0, 0.6, "PaintWhite", 0.01)
    p.box(-1.0, 1.0, 0, 0.02, 0.6, 2.0, "PaintWhite")
    for row in range(3):
        z, y = 0.6 + row * 0.44, 0.42 - row * 0.1
        p.box(-1.0, 1.0, 0.02, y, z, z + 0.02, "PaintWhite")
        for i in range(6):
            x, m = -0.985 + i * 0.33, ("PaintRed", "PaintGold", "PaintGreen", "PaintBlue", "Petal", "PaintBrown", "PetalYellow")[(row * 3 + i) % 7]
            for q in (x, x + 0.31):
                p.box(q, q + 0.01, 0.04, y - 0.01, z + 0.02, z + 0.22, "PaintWhite")
            p.box(x, x + 0.32, y - 0.012, y - 0.007, z + 0.02, z + 0.2, "Glass")
            p.box(x + 0.012, x + 0.308, 0.045, y - 0.02, z + 0.02, z + 0.13, m)
            for k in range(22):
                p.ball((x + 0.035 + (k * 0.618 % 1) * 0.25, 0.07 + (k * 0.381 % 1) * (y - 0.12), z + 0.13), 0.022, m, detail=1)
    p.done()

    p = Part("ShopFreezer")  # ice cream case, 1.8 m. Customers stand on +Y
    p.box(-0.9, 0.9, -0.4, 0.4, 0.05, 0.82, "PaintWhite", 0.02)
    p.box(-0.88, 0.88, -0.38, 0.36, 0, 0.05, "Rubber")
    p.box(-0.9, 0.9, 0.4, 0.41, 0.3, 0.5, "Petal")
    for i in range(6):
        for j in range(2):
            x, y = -0.73 + i * 0.29, -0.17 + j * 0.34
            m = ("PetalWhite", "Petal", "PaintBrown", "PaintGreen", "PaintCream", "PetalYellow", "PaintTeal")[(i * 2 + j) % 7]
            p.tube((x, y, 0.82), (x, y, 0.835), 0.135, "Chrome", 0.135, 18)
            p.ball((x, y, 0.835), 0.12, m, 0.4, 0.12)
    for x in (-0.89, 0.88):
        p.box(x, x + 0.01, -0.38, 0.38, 0.82, 1.2, "Glass")
    quad(p, [(-0.89, 0.39, 0.84), (0.89, 0.39, 0.84), (0.89, 0.12, 1.24), (-0.89, 0.12, 1.24)], "Glass", 0.008)
    p.box(-0.9, 0.9, -0.16, 0.13, 1.23, 1.25, "Glass")
    p.done()

    p = Part("ShopTV")  # on a wall, back at y = 0
    p.box(-0.55, 0.55, 0.02, 0.07, 0, 0.66, "PaintBlack", 0.008)
    p.box(-0.53, 0.53, 0.07, 0.073, 0.02, 0.64, "Screen")
    p.done()

    for name, wide, high, seed in (("ShopPicture", 0.9, 0.65, 0), ("ShopPictureTall", 0.5, 0.75, 4)):  # framed landscapes, back at y = 0
        p = Part(name)
        p.box(-wide / 2, wide / 2, 0, 0.03, 0, high, "BoardsDark", 0.008)
        w = wide / 2 - 0.05
        p.box(-w, w, 0.03, 0.032, 0.05, high - 0.05, "StuccoSky")
        for k, (m, top) in enumerate((("PaintTeal", 0.62), ("PaintGreen", 0.45), ("PaintGold", 0.2))):
            pts = [(-w, 0.05), (w, 0.05)] + [(w - i * w / 5, 0.05 + (high - 0.1) * top * (0.75 + 0.25 * math.sin(i * 1.3 + k * 2 + seed))) for i in range(11)]
            antigo.profile(p, pts, 0.032 + k * 0.001, 0.033 + k * 0.001, m)
        p.done()

    p = Part("ShopTube")  # ceiling light. TownSky.cpp hangs a real light under each one near you
    p.box(-0.62, 0.62, -0.15, 0.15, -0.07, 0, "MetalWhite", 0.01)
    for y in (-0.07, 0.07):
        p.tube((-0.57, y, -0.085), (0.57, y, -0.085), 0.02, "Tube", sides=10)
    p.done()

    p = Part("ShopPendant")
    p.tube((0, 0, -0.02), (0, 0, 0), 0.05, "GoldMetal", sides=12)
    p.tube((0, 0, -0.6), (0, 0, -0.02), 0.006, "PaintBlack", sides=6)
    p.tube((0, 0, -0.8), (0, 0, -0.6), 0.2, "PaintGreen", 0.05, 24)
    p.ball((0, 0, -0.79), 0.07, "Bulb", detail=2)
    p.done()

    for name, model in (("ShopFridge", "DrinksFridge"), ("ShopTill", "CashRegister")):  # the corner store's, made solid
        KIT[name] = KIT[model].copy()
        KIT[name].name = "SM_" + name


def side_on(p, pts, x0, x1, mat):
    """Extrudes an outline drawn from the side (y, z) from x0 to x1."""
    import bmesh
    t = bmesh.new()
    a, b = [t.verts.new((x0, y, z)) for y, z in pts], [t.verts.new((x1, y, z)) for y, z in pts]
    t.faces.new(a[::-1])
    t.faces.new(b)
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        t.faces.new((a[i], a[j], b[j], b[i]))
    bmesh.ops.recalc_face_normals(t, faces=t.faces[:])
    p._take(t, mat)


# ---------- rooms ----------
class Room:
    def __init__(self, Part, put, name, spot, deep, high, floor, wall, ceiling, x0, x1, door):
        self.p, self._put, self.name, self.spot = Part("ShopRoom" + name), put, name, spot
        self.x0, self.x1, self.deep, self.high, self.door = x0, x1, deep, high, door
        p, back = self.p, -deep
        p.box(x0, x1, back, -0.32, -0.02, 0.012, floor)
        p.box(x0, x1, back, -0.3, high, high + 0.05, ceiling)
        for a, b in ((x0 - 0.03, x0), (x1, x1 + 0.03)):
            p.box(a, b, back, -0.3, 0, high, wall)
        p.box(x0 - 0.03, x1 + 0.03, back - 0.03, back, 0, high, wall)
        for a, b in ((x0, x0 + 0.015), (x1 - 0.015, x1)):
            p.box(a, b, back, -0.35, 0.012, 0.13, "PaintWhite")
        p.box(x0, x1, back, back + 0.015, 0.012, 0.13, "PaintWhite")

    def put(self, name, x, y, yaw=0.0, z=0.012):
        X, Y, turn = self.spot
        s = -1 if turn else 1
        self._put(name, X + s * x, Y + s * y, CURB + z, yaw + turn)

    def lights(self, xs, ys, name="ShopTube", yaw=0):
        for x in xs:
            for y in ys:
                self.put(name, x, y, yaw, self.high)

    def back_door(self, x, mat="Wood", side=None):
        """A shut door to the rooms you can't see: in the back wall, or in a side wall at y = x."""
        p, y = self.p, -self.deep
        if side is None:
            p.box(x - 0.52, x + 0.52, y, y + 0.05, 0, 2.15, "PaintWhite")
            p.box(x - 0.44, x + 0.44, y + 0.05, y + 0.07, 0.02, 2.07, mat)
            p.tube((x + 0.36, y + 0.07, 1.0), (x + 0.36, y + 0.12, 1.0), 0.02, "Chrome", sides=10)
            p.ball((x + 0.36, y + 0.13, 1.0), 0.03, "Chrome")
        else:
            a, s = (self.x0, 1) if side < 0 else (self.x1, -1)
            p.box(*sorted((a, a + s * 0.05)), x - 0.52, x + 0.52, 0, 2.15, "PaintWhite")
            p.box(*sorted((a + s * 0.05, a + s * 0.07)), x - 0.44, x + 0.44, 0.02, 2.07, mat)
            p.ball((a + s * 0.11, x + 0.36, 1.0), 0.03, "Chrome")

    def counter(self, x0, x1, y0, y1, front="Wood", top="PaintWhite", high=0.95):
        self.p.box(x0, x1, y0, y1, 0, high - 0.04, front, 0.008)
        self.p.box(x0 - 0.04, x1 + 0.04, y0 - 0.04, y1 + 0.04, high - 0.04, high, top, 0.012)

    def table(self, x, y, chairs=2):
        self.put("ShopTable", x, y)
        for i in range(chairs):
            t = math.tau * i / chairs
            self.put("ShopChair", x + math.sin(t) * 0.66, y + math.cos(t) * 0.66, 180 - math.degrees(t))


def spread(a, b, n):
    return [a + (b - a) * (i + 0.5) / n for i in range(n)]


def diner(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    r.counter(a + 1.6, b - 1.3, d + 2.4, d + 3.0, "MetalRed", "Chrome", 1.0)
    for x in spread(a + 1.7, b - 1.4, 9):
        r.put("ShopStool", x, d + 3.4)
    p.box(a + 1.4, b - 0.02, d + 0.015, d + 0.02, 0.9, 2.2, "MetalWhite")
    p.box(a + 1.4, b - 1.5, d + 0.02, d + 0.75, 0, 0.92, "MetalSteel", 0.01)  # the line: grill, fryer, coffee
    p.box(a + 2.2, a + 4.0, d + 0.1, d + 0.72, 0.92, 0.95, "MetalDark", 0.006)
    p.box(a + 2.0, a + 4.2, d + 0.02, d + 0.85, 2.05, 2.5, "MetalSteel", 0.02)
    for x in (b - 3.0, b - 2.5):
        p.box(x - 0.18, x + 0.18, d + 0.2, d + 0.6, 0.92, 1.38, "Chrome", 0.012)
        p.tube((x, d + 0.42, 1.0), (x, d + 0.42, 1.16), 0.07, "Bottle", 0.05, 14)
    p.box(b - 1.3, b - 0.1, d + 0.02, d + 0.75, 0, 2.0, "MetalSteel", 0.012)
    p.box(b - 0.71, b - 0.69, d + 0.75, d + 0.755, 0.05, 1.95, "PaintBlack")
    for x in spread(a + 1.8, b - 1.6, 4)[1:3]:  # pie stands
        p.tube((x, d + 2.7, 1.0), (x, d + 2.7, 1.12), 0.05, "Chrome", 0.17, 16)
        p.tube((x, d + 2.7, 1.12), (x, d + 2.7, 1.16), 0.14, "PaintGold", 0.12, 16)
    r.put("ShopTill", a + 2.0, d + 2.7, 0, 1.0)
    for y in (-2.6, -4.7, -6.8):
        r.put("ShopBooth", b - 0.62, y, 180)
    for x in (0.4, 2.7):
        for y in (-2.3, -5.0):
            r.table(x, y, 4)
    r.back_door(a + 0.7)
    r.put("ShopPicture", a, -3.0, -90, 1.4)
    r.lights((-3.0, 0.6, 3.8), (-3.2, d + 3.4))


def burgers(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    r.counter(a + 1.8, b - 0.4, d + 3.0, d + 3.6, "SidingRed", "Chrome", 1.0)
    for x in (a + 3.2, 0.8):
        r.put("ShopTill", x, d + 3.3, 0, 1.0)
    for i, x in enumerate(spread(a + 2.0, b - 0.8, 4)):  # menu boards over the counter
        p.box(x - 1.05, x + 1.05, d + 2.6, d + 2.66, 2.3, 2.95, "PaintBlack", 0.01)
        p.box(x - 0.95, x + 0.95, d + 2.66, d + 2.665, 2.36, 2.89, ("PaintCream", "PaintGold", "PaintCream", "PaintRed")[i])
    p.box(a + 0.2, b - 0.2, d + 0.05, d + 0.85, 0, 0.92, "MetalSteel", 0.01)
    p.box(a + 0.6, a + 3.2, d + 0.05, d + 1.0, 2.0, 2.7, "MetalSteel", 0.02)
    p.box(a + 0.8, a + 3.0, d + 0.1, d + 0.8, 0.92, 0.95, "MetalDark")
    p.box(b - 1.6, b - 0.4, d + 0.05, d + 0.8, 0.92, 1.9, "MetalWhite", 0.02)
    p.box(b - 1.5, b - 0.5, d + 0.8, d + 0.81, 1.3, 1.8, "MetalRed")
    for y in (-2.0, -4.1, -6.2, -8.3):
        r.put("ShopBooth", a + 0.62, y)
        r.put("ShopBooth", b - 0.62, y, 180)
    for x, y in ((-0.4, -3.0), (3.0, -5.8), (0.2, -5.8), (-2.8, -5.8)):
        r.table(x, y, 4)
    r.lights((a + 2.5, 0.2, b - 2.5), (-2.6, -6.2, d + 2.0))


def ice_cream(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for x in (1.0, 2.9):
        r.put("ShopFreezer", x, d + 2.6)
    r.counter(b - 2.2, b - 0.3, d + 2.2, d + 3.0, "PaintWhite", "Petal", 1.0)
    r.put("ShopTill", b - 1.2, d + 2.6, 0, 1.0)
    r.counter(-0.4, b - 0.3, d + 0.1, d + 0.7, "PaintWhite", "PaintTeal")
    for x in spread(0, b - 0.6, 10):  # cones and jars
        p.tube((x, d + 0.35, 0.95), (x, d + 0.35, 1.2), 0.07, "PetalWhite" if int(x * 3) % 2 else "PaintGold", 0.08, 14)
    for i, m in enumerate(("Petal", "PaintTeal", "PetalYellow")):
        p.box(0.0 + i * 1.7, 1.5 + i * 1.7, d, d + 0.03, 1.7, 2.6, m, 0.01)
    for x, y in ((3.8, -2.6), (3.8, -5.0), (1.2, -3.6), (-4.6, -3.0), (-4.6, -5.4), (-4.6, -7.8)):
        r.table(x, y, 3)
    r.back_door(-3.0)
    r.put("ShopPlant", b - 0.5, -0.9)
    r.lights((-4.0, 0.0, 4.0), (-2.8, -6.6))


def bar(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    r.counter(b - 1.75, b - 1.15, -12.0, -3.0, "BoardsDark", "BoardsDark", 1.08)
    for y in spread(-11.8, -3.2, 9):
        r.put("ShopStool", b - 2.15, y)
    for y in (-10.4, -7.8, -5.2):
        r.put("ShopBottles", b, y, 90)
    r.put("ShopTaps", b - 1.4, -7.5, 90, 1.08)
    r.put("ShopTill", b - 1.4, -10.2, 90, 1.08)
    for y in (-3.4, -5.6, -7.8):
        r.put("ShopBooth", a + 0.62, y)
    r.put("ShopArcade", a + 0.5, -10.4, -90)
    r.put("ShopTV", a, -12.4, -90, 1.7)
    r.back_door(a + 0.9)
    r.lights((-0.4,), (-3.0, -6.0, -9.0, -12.0), "ShopPendant")


def pool_hall(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for x in (-3.6, 0.3):
        for y in (-6.0, -9.2, -12.4):
            r.put("ShopPool", x, y)
            r.put("ShopPendant", x - 0.6, y, 0, r.high)
            r.put("ShopPendant", x + 0.6, y, 0, r.high)
    r.counter(b - 2.3, b - 1.7, -14.0, -6.4, "BoardsDark", "BoardsDark", 1.08)
    for y in spread(-13.6, -6.8, 7):
        r.put("ShopStool", b - 2.75, y)
    for y in (-12.4, -9.8, -7.2):
        r.put("ShopBottles", b, y, 90)
    r.put("ShopTaps", b - 2.0, -9.6, 90, 1.08)
    r.put("ShopTill", b - 2.0, -12.6, 90, 1.08)
    for y in (-7.6, -10.8):
        r.put("ShopCues", a, y, -90)
    for x in (a + 1.0, a + 2.3, a + 3.6):
        r.put("ShopArcade", x, d + 0.5)
    r.table(a + 1.6, -3.2, 3)
    r.table(1.0, -3.4, 3)
    r.back_door(1.6)
    r.put("ShopTV", b - 4.6, d, 0, 1.8)
    r.lights((b - 3.3,), (-4.0, -7.5, -11.0), "ShopPendant")


def clothing(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for x in (a + 1.5, a + 3.9, b - 3.9, b - 1.5):
        for y in (-3.6, -5.6, -7.6):
            r.put("ShopRack", x, y)
    r.put("ShopFolded", 0, -4.4)
    r.put("ShopFolded", 0, -6.6)
    for x in (a + 1.0, a + 2.2, a + 5.6, b - 0.7):
        r.put("ShopMannequin", x, -1.4)
    r.counter(-1.6, 1.2, -9.6, -9.0, "Boards", "PaintBlack")
    r.put("ShopTill", 0.6, -9.3, 0, 0.95)
    for x in (a + 1.0, a + 2.3, a + 3.6):  # changing rooms
        p.box(x - 0.55, x + 0.55, d, d + 0.03, 0, 2.2, "PaintWhite")
        p.box(x - 0.45, x + 0.45, d + 0.03, d + 0.08, 0.15, 2.1, "PaintMaroon", 0.02)
        p.tube((x - 0.55, d + 0.09, 2.12), (x + 0.55, d + 0.09, 2.12), 0.012, "GoldMetal", sides=8)
    p.box(b - 0.015, b, -6.0, -5.2, 0.2, 2.1, "Mirror")
    r.back_door(b - 1.4)
    r.lights((-3.6, 0, 3.6), (-2.6, -5.8, -9.6))


def thrift(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for x in (a + 1.2, a + 3.0):
        for y in (-3.0, -5.0, -7.0, -9.0):
            r.put("ShopRack", x, y)
    for y in (-3.6, -6.4, -9.2):
        r.put("ShopOddments", 1.6, y, 90)
        r.put("ShopOddments", 3.8, y, 90)
    r.put("ShopSofa", b - 0.6, -4.0, 90)
    r.put("ShopArmchair", b - 0.6, -6.0, 90)
    r.put("ShopFloorLamp", b - 0.5, -7.0)
    r.put("ShopSofa", b - 0.6, -8.4, 90)
    r.put("ShopFolded", -1.2, -5.4)
    r.put("ShopFolded", -1.2, -7.8)
    r.counter(-1.8, 1.0, -11.0, -10.4, "Wood", "PaintCream")
    r.put("ShopTill", -1.2, -10.7, 0, 0.95)
    r.put("ShopBin", a + 1.0, d + 0.5)
    r.put("ShopBin", a + 2.3, d + 0.5)
    for i, x in enumerate((b - 4.4, b - 3.0, b - 1.6)):
        r.put("ShopPicture" if i % 2 else "ShopPictureTall", x, d, 0, 1.4)
    r.back_door(0.6)
    r.lights((-4.4, 0.2, 4.6), (-3.0, -6.6, -10.2))


def antiques(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    r.put("ShopSofa", a + 0.6, -3.2, -90)
    r.put("ShopCoffeeTable", a + 1.8, -3.2, 90)
    r.put("ShopFloorLamp", a + 0.4, -1.7)
    r.put("ShopArmchair", a + 0.6, -5.4, -90)
    r.put("ShopArmchair", b - 0.6, -3.0, 90)
    r.put("ShopDesk", b - 0.6, -5.0, 90)
    for y in (-7.0, -8.6):  # tall cabinets
        for s, x in ((1, a), (-1, b)):
            x0, x1 = sorted((x, x + s * 0.45))
            p.box(x0, x1, y - 0.6, y + 0.6, 0, 2.1, "BoardsDark", 0.02)
            for k in (-1, 1):
                p.box(*sorted((x + s * 0.45, x + s * 0.465)), y + k * 0.29 - 0.26, y + k * 0.29 + 0.26, 0.15, 1.95, "Boards", 0.008)
                p.ball((x + s * 0.48, y + k * 0.06, 1.0), 0.02, "GoldMetal")
    r.table(0.2, -5.0, 4)
    r.put("ShopCase", 0.4, -7.6)
    r.put("ShopCase", -1.1, -7.6)
    r.put("ShopTill", 0.9, -7.6, 0, 1.0)
    for i, y in enumerate((-2.6, -4.0, -5.4)):
        r.put("ShopPicture" if i % 2 else "ShopPictureTall", a, y - 0.2, -90, 1.4)
        r.put("ShopPictureTall" if i % 2 else "ShopPicture", b, y, 90, 1.4)
    r.back_door(0)
    r.lights((-1.8, 1.8), (-3.2, -6.4), "ShopPendant")
    r.lights((0,), (-8.6,), "ShopPendant")


def furniture_store(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for i, (x, y) in enumerate(((a + 2.2, -4.2), (a + 2.2, -9.0), (b - 2.2, -4.7), (b - 2.2, -9.0))):  # four living rooms
        p.box(x - 1.7, x + 1.7, y - 1.5, y + 1.5, 0.012, 0.022, ("CarpetRed", "CarpetBlue", "CarpetGreen", "CarpetGrey")[i])
        r.put("ShopSofa", x, y - 1.0)
        r.put("ShopCoffeeTable", x, y + 0.2)
        r.put("ShopArmchair", x + (1.2 if x < 0 else -1.2), y + 0.9, 150 if x < 0 else 210)
        r.put("ShopFloorLamp", x + (-1.4 if x < 0 else 1.4), y - 1.1)
    for x in (a + 1.5, b - 1.5):  # beds
        p.box(x - 0.8, x + 0.8, -14.4, -12.4, 0.1, 0.35, "BoardsDark", 0.01)
        p.box(x - 0.78, x + 0.78, -14.35, -12.42, 0.35, 0.62, "PaintWhite", 0.06)
        p.box(x - 0.8, x + 0.8, -13.7, -12.4, 0.4, 0.66, "CarpetBlue" if x < 0 else "CarpetTan", 0.05)
        p.box(x - 0.85, x + 0.85, -14.5, -14.4, 0, 1.25, "BoardsDark", 0.02)
        for k in (-0.38, 0.38):
            p.box(x + k - 0.32, x + k + 0.32, -14.3, -13.9, 0.62, 0.76, "PetalWhite", 0.06)
    r.put("ShopDesk", 0, -12.2)
    r.put("ShopChair", 0, -13.0)
    r.table(0, -14.9, 4)
    r.back_door(0)
    for x in (a + 2.2, b - 2.2):
        r.put("ShopPicture", x, d, 0, 1.5)
    r.lights((a + 2.6, b - 2.6), (-3.4, -8.2, -13.2))
    r.lights((0,), (-6.0, -11.0))


def jewelry(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for y in (-4.0, -5.52, -7.04):
        r.put("ShopCase", a + 1.35, y, -90)
        r.put("ShopCase", b - 1.35, y, 90)
    for x in (-1.5, 0.02, 1.54):
        r.put("ShopCase", x, -9.0)
    r.put("ShopTill", 1.9, -9.05, 0, 1.0)
    for s, x in ((1, a), (-1, b)):  # lit wall shelves
        for y in (-4.4, -6.6):
            p.box(*sorted((x, x + s * 0.06)), y - 0.8, y + 0.8, 1.0, 2.2, "BoardsDark", 0.01)
            for z in (1.3, 1.75):
                p.box(*sorted((x + s * 0.06, x + s * 0.25)), y - 0.75, y + 0.75, z - 0.015, z, "Glass")
                for k in range(5):
                    q = y - 0.6 + k * 0.3
                    p.tube((x + s * 0.15, q, z), (x + s * 0.15, q, z + 0.1 + 0.03 * (k % 3)), 0.05, "PaintNavy", 0.035, 12)
                    p.tube((x + s * 0.15, q, z + 0.09), (x + s * 0.15, q, z + 0.1), 0.046, "GoldMetal", sides=14)
    x = a + 1.2  # the safe
    p.box(x - 0.5, x + 0.5, d + 0.02, d + 0.8, 0, 1.6, "MetalDark", 0.03)
    p.box(x - 0.42, x + 0.42, d + 0.8, d + 0.84, 0.08, 1.52, "MetalSteel", 0.012)
    p.tube((x, d + 0.84, 0.85), (x, d + 0.88, 0.85), 0.07, "Chrome", sides=20)
    for t in range(4):
        c, s = math.cos(t * math.pi / 2), math.sin(t * math.pi / 2)
        p.tube((x - 0.22, d + 0.88, 0.85), (x - 0.22 + c * 0.11, d + 0.88, 0.85 + s * 0.11), 0.01, "Chrome", sides=8)
    r.back_door(1.4)
    r.lights((0,), (-4.6, -8.0))
    r.lights((a + 1.35, b - 1.35), (-5.6,), "ShopPendant")


def flowers(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for y in (-2.6, -4.2, -5.8):
        r.put("ShopFlowers", a + 0.65, y, -90)
    for x in (b - 1.0, b - 2.4):
        r.put("ShopFlowers", x, -4.6)
    for x, y in ((b - 0.5, -6.0), (b - 0.5, -7.2), (a + 0.5, -7.4), (b - 1.5, -6.6)):
        r.put("ShopPlant", x, y, x * 77)
    r.put("ShopFridge", b - 1.2, d + 0.72)
    r.counter(a + 1.2, a + 3.2, d + 1.6, d + 2.2, "PaintWhite", "Boards")
    r.put("ShopTill", a + 1.7, d + 1.9, 0, 0.95)
    r.back_door(a + 1.0)
    r.lights((0.5 * (a + b),), (-3.0, -6.4))


def records(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for x in (-3.4, -1.9, 1.7, 3.2):
        for y in (-4.4, -6.0, -7.6):
            r.put("ShopBin", x, y)
    for y in spread(-9.0, -2.4, 5):
        r.put("ShopBin", b - 0.38, y, 90)
        for k in (0, 1):
            for s, x in ((1, a), (-1, b)):  # covers on the wall
                p.box(*sorted((x, x + s * 0.012)), y - 0.17, y + 0.17, 1.35 + k * 0.45, 1.69 + k * 0.45, "Labels", label=int(abs(y * 7) + k * 5 + s) % 32)
    r.counter(-2.4, 1.0, -10.4, -9.8, "PlasterTeal", "Boards")
    r.put("ShopTill", -1.8, -10.1, 0, 0.95)
    for x in (0.0, 0.62):  # turntables
        p.box(x - 0.25, x + 0.25, -10.3, -9.9, 0.95, 1.03, "PaintBlack", 0.01)
        p.tube((x - 0.04, -10.1, 1.03), (x - 0.04, -10.1, 1.045), 0.155, "VinylBlack", sides=28)
        p.tube((x - 0.04, -10.1, 1.045), (x - 0.04, -10.1, 1.047), 0.05, "PaintRed", sides=16)
    for x in (a + 1.0, b - 1.0):  # speakers
        p.box(x - 0.28, x + 0.28, d + 0.05, d + 0.45, 0, 1.2, "PaintBlack", 0.015)
        for z, q in ((0.35, 0.2), (0.85, 0.14)):
            p.tube((x, d + 0.45, z), (x, d + 0.47, z), q, "Rubber", q * 0.9, 24)
    r.put("ShopArmchair", a + 0.6, -3.0, -90)
    r.back_door(1.8)
    r.lights((-3.6, 0, 3.6), (-3.2, -6.6, -10.2))


def bridal(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    p.tube((0.4, -6.4, 0.012), (0.4, -6.4, 0.2), 0.9, "PaintWhite", 0.9, 36)  # fitting stand and mirrors
    r.put("ShopGown", 0.4, -6.4, 0, 0.2)
    for x, y, t in ((-0.7, -8.6, 25), (0.4, -8.8, 0), (1.5, -8.6, -25)):
        p.box(x - 0.45, x + 0.45, y - 0.02, y + 0.02, 0.05, 2.1, "GoldMetal", 0.008, spin=t)
        c, s = math.cos(math.radians(t)), math.sin(math.radians(t))
        q = 0.028
        p.box(x - s * q - 0.4, x - s * q + 0.4, y + c * q - 0.004, y + c * q + 0.004, 0.1, 2.05, "Mirror", spin=t)
    for y in (-3.4, -5.4, -7.4):
        for x in (a + 0.45, b - 0.45):
            r.put("ShopGownRack", x, y, 90)
    for x in (a + 1.0, a + 2.0, b - 1.0, b - 2.0):
        r.put("ShopGown", x, -1.35)
    r.counter(a + 0.4, a + 2.2, -10.4, -9.8, "PaintWhite", "GoldMetal")
    r.put("ShopTill", a + 0.9, -10.1, 0, 0.95)
    r.put("ShopSofa", b - 1.3, -10.3)
    r.back_door(0)
    r.lights((-1.8, 1.8), (-3.0, -6.4, -9.8))


def hair(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    n = 4 if r.deep > 11 else 3
    for y in spread(-3.2 - n * 1.7, -3.2, n):
        for x, yaw in ((a, -90), (b, 90)) if b - a > 6.5 else ((b, 90),):
            r.put("ShopStation", x, y, yaw)
            r.put("ShopSalonChair", x + (1.05 if x < 0 else -1.05), y, yaw + 180)
    for y in ((-3.4, -4.1, -4.8) if b - a < 6.5 else ()):
        r.put("ShopChair", a + 0.35, y, -90)
    r.put("ShopPlant", a + 0.4, -2.4)
    r.counter(0.2, 1.8, d + 1.6, d + 2.2, "PaintTeal", "PaintWhite", 1.05)
    r.put("ShopTill", 0.6, d + 1.9, 0, 1.05)
    x = a + 0.9  # wash basins
    for k in range(2):
        p.box(x + k * 0.9 - 0.3, x + k * 0.9 + 0.3, d + 0.02, d + 0.5, 0.6, 0.95, "PaintWhite", 0.05)
        p.box(x + k * 0.9 - 0.2, x + k * 0.9 + 0.2, d + 0.1, d + 0.42, 0.94, 0.955, "PaintBlack", 0.004)
        p.tube((x + k * 0.9, d + 0.06, 0.95), (x + k * 0.9, d + 0.16, 1.15), 0.014, "Chrome", sides=8)
    r.back_door(1.4)
    r.lights((0,), (-3.4, -6.6, d + 1.6))


def candy(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for y in (-2.6, -4.7, -6.8):
        r.put("ShopCandy", a, y, -90)
    for y in (-2.6, -4.7):
        r.put("ShopCandy", b, y, 90)
    r.put("ShopFreezer", 0.6, d + 2.4)
    r.counter(1.6, 2.7, d + 2.1, d + 2.8, "PaintWhite", "Petal", 1.0)
    r.put("ShopTill", 2.2, d + 2.45, 0, 1.0)
    for x in (0.3, 1.0, 1.7):  # slabs of fudge on the back counter
        p.box(x - 0.25, x + 0.25, d + 0.2, d + 0.55, 0.95, 1.0, "PaintBrown" if x != 1.0 else "PaintCream", 0.008)
    r.counter(0, b - 0.3, d + 0.1, d + 0.7, "PaintWhite", "MetalSteel")
    p.tube((0, -4.2, 0), (0, -4.2, 0.5), 0.32, "Boards", 0.36, 20)  # barrel
    p.tube((0, -4.2, 0.5), (0, -4.2, 0.85), 0.36, "Boards", 0.32, 20)
    for k in range(20):
        t, q = k * 2.4, 0.062 * math.sqrt(k)
        p.ball((math.cos(t) * q, -4.2 + math.sin(t) * q, 0.86), 0.035, ("PaintRed", "PaintGold", "PaintGreen", "PaintBlue")[k % 4], detail=1)
    r.back_door(a + 1.0)
    r.lights((0,), (-3.0, -6.4))


def games(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    for x in spread(a + 0.4, -0.6, 5):
        r.put("ShopArcade", x, d + 0.5)
    for y in (-3.4, -4.4, -5.4, -6.4):
        r.put("ShopArcade", a + 0.5, y, -90)
    for x, y in ((-3.0, -4.6), (-3.0, -7.4), (0.0, -5.2), (0.0, -8.0)):
        r.table(x, y, 4)
    r.counter(b - 1.7, b - 1.1, -8.8, -3.6, "PaintGreen", "PaintWhite", 1.05)  # the juice bar
    r.put("ShopTill", b - 1.4, -4.2, 90, 1.05)
    for i in range(3):
        p.box(b - 1.55, b - 1.25, -5.5 - i * 0.6, -5.2 - i * 0.6, 1.05, 1.2, "PaintBlack", 0.02)
        p.tube((b - 1.4, -5.35 - i * 0.6, 1.2), (b - 1.4, -5.35 - i * 0.6, 1.45), 0.07, ("PaintGreen", "PetalYellow", "Petal")[i], 0.09, 14)
    for y in (-7.4, -8.2):
        r.put("ShopStool", b - 2.1, y)
    r.put("ShopFridge", b - 1.0, d + 0.72)
    for z in (1.2, 1.6):
        p.box(b - 0.3, b, -8.6, -3.8, z - 0.03, z, "Boards")
        for y in spread(-8.5, -3.9, 16):
            p.ball((b - 0.15, y, z + 0.055), 0.055, ("PaintGreen", "PetalYellow", "PaintRed")[int(abs(y * 2)) % 3])
    r.back_door(1.4)
    r.lights((-4.2, 0, 4.2), (-3.2, -6.4, -9.4))


def dentist(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    r.counter(a + 1.6, a + 3.8, -5.0, -4.4, "PaintWhite", "PaintTeal", 1.05)
    r.put("ShopDesk", a + 2.7, -5.8)
    for y in (-1.7, -2.4, -3.1, -3.8):
        r.put("ShopChair", b - 0.4, y, 90)
    r.put("ShopPlant", b - 0.5, -5.0)
    for x0, x1 in ((a, -1.2), (0.2, b)):  # wall to the treatment rooms, with a gap to walk through
        p.box(x0, x1, -7.1, -7.0, 0, r.high, "DrywallGrey")
    p.box(-1.2, 0.2, -7.1, -7.0, 2.15, r.high, "DrywallGrey")
    p.box(-0.55, -0.45, d, -9.0, 0, r.high, "DrywallGrey")
    for x in (a + 2.0, b - 2.2):
        r.put("ShopDental", x, d + 2.0)
        r.counter(x - 1.2, x + 1.2, d + 0.02, d + 0.45, "PaintWhite", "PaintTeal", 0.9)
    r.put("ShopPicture", a, -2.6, -90, 1.4)
    r.lights((-2.4, 2.4), (-2.8, -5.8, d + 2.0))


def gym(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    p.box(b - 0.015, b, -10.5, -5.0, 0.5, 2.3, "Mirror")
    for x in (a + 0.9, a + 2.1, a + 3.3):
        r.put("ShopTreadmill", x, -2.8)
    for x in (b - 1.6, b - 4.2):
        for y in (-6.6, -9.6):
            r.put("ShopBenchPress", x, y)
    r.put("ShopDumbbells", a + 0.4, -6.6, -90)
    r.put("ShopDumbbells", a + 0.4, -9.0, -90)
    p.box(a + 1.2, a + 3.6, -11.0, -6.0, 0.012, 0.04, "PaintBlue", 0.01)
    p.tube((a + 2.4, -8.4, 1.0), (a + 2.4, -8.4, 2.0), 0.18, "Vinyl", 0.18, 20)  # heavy bag
    p.tube((a + 2.4, -8.4, 2.0), (a + 2.4, -8.4, r.high), 0.012, "Chrome", sides=6)
    r.counter(b - 3.2, b - 1.4, -3.4, -2.8, "PaintNavy", "PaintWhite", 1.05)
    r.put("ShopTill", b - 1.9, -3.1, 0, 1.05)
    for i in range(8):  # lockers
        x = -1.0 + i * 0.4
        p.box(x, x + 0.39, d + 0.02, d + 0.45, 0, 1.9, "MetalBlue", 0.008)
        p.box(x + 0.3, x + 0.33, d + 0.45, d + 0.47, 0.95, 1.1, "Chrome")
    r.back_door(a + 1.4)
    r.lights((-3.0, 0.6, 3.6), (-3.0, -7.0, -11.0))


def teller_line(r, x0, x1, y, mat, top):
    """Bank counter with glass. Customers stand on +Y."""
    p = r.p
    r.counter(x0, x1, y - 0.35, y + 0.35, mat, top, 1.1)
    n = round((x1 - x0) / 1.8)
    for i in range(n + 1):
        x = x0 + (x1 - x0) * i / n
        p.box(x - 0.03, x + 0.03, y - 0.03, y + 0.03, 1.1, 2.0, "GoldMetal")
    p.box(x0, x1, y - 0.03, y + 0.03, 2.0, 2.05, "GoldMetal")
    for i in range(n):
        x = x0 + (x1 - x0) * (i + 0.5) / n
        p.box(x - 0.86, x + 0.86, y - 0.006, y + 0.006, 1.3, 2.0, "Glass")
        r.put("ShopTill", x + 0.35, y - 0.16, 0, 1.1)


def vault(p, x, y):
    """A round vault door in the back wall, shut."""
    p.tube((x, y, 1.25), (x, y + 0.14, 1.25), 1.2, "MetalSteel", 1.2, 48)
    p.tube((x, y + 0.14, 1.25), (x, y + 0.3, 1.25), 1.02, "Chrome", 0.98, 48)
    p.tube((x, y + 0.3, 1.25), (x, y + 0.34, 1.25), 0.5, "MetalSteel", 0.5, 36)
    for k in range(12):
        t = math.tau * k / 12
        p.tube((x + math.cos(t) * 0.8, y + 0.3, 1.25 + math.sin(t) * 0.8), (x + math.cos(t) * 0.8, y + 0.33, 1.25 + math.sin(t) * 0.8), 0.05, "GoldMetal", sides=14)
    for k in range(6):
        t = math.tau * k / 6
        c, s = math.cos(t), math.sin(t)
        p.tube((x, y + 0.42, 1.25), (x + c * 0.36, y + 0.42, 1.25 + s * 0.36), 0.018, "GoldMetal", sides=8)
        p.ball((x + c * 0.38, y + 0.42, 1.25 + s * 0.38), 0.035, "GoldMetal")
    p.tube((x, y + 0.34, 1.25), (x, y + 0.45, 1.25), 0.06, "GoldMetal", sides=16)
    p.box(x + 1.1, x + 1.35, y, y + 0.3, 0.6, 1.9, "MetalSteel", 0.02)


def bank(r):
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    teller_line(r, a + 3.4, b - 2.4, d + 3.6, "BoardsDark", "StuccoCream")
    vault(p, 0.0, d)
    for x in (a + 1.7, a + 4.7):
        r.put("ShopDesk", x, -3.6)
        r.put("ShopChair", x, -4.4)
        r.put("ShopChair", x, -2.7, 180)
    r.put("ShopSofa", b - 0.7, -6.4, 90)
    r.put("ShopCoffeeTable", b - 1.9, -6.4, 90)
    r.put("ShopPlant", b - 0.5, -4.8)
    r.put("ShopPlant", a + 0.5, -6.6)
    for i in range(4):  # rope line
        x = -0.4 + i * 1.5
        p.tube((x, d + 6.0, 0.012), (x, d + 6.0, 0.04), 0.16, "GoldMetal", 0.14, 20)
        p.tube((x, d + 6.0, 0.04), (x, d + 6.0, 0.95), 0.022, "GoldMetal", sides=12)
        if i:
            for k in range(6):
                z = lambda q: 0.86 - 0.22 * (1 - (2 * q - 1) ** 2)
                p.tube((x - 1.5 + k * 0.25, d + 6.0, z(k / 6)), (x - 1.25 + k * 0.25, d + 6.0, z((k + 1) / 6)), 0.018, "Vinyl", sides=8)
    p.box(b - 3.0, b - 0.6, -9.2, -8.6, 0, 1.05, "BoardsDark", 0.01)  # writing desk
    r.back_door(a + 1.2)
    for x in (a + 4.5, b - 3.0):
        r.put("ShopPicture", x, d, 0, 1.5)
    r.lights((-6.0, -1.2, 3.4, 6.8), (-3.0, -6.8, d + 1.8))


def cinema(r):
    """Lobby, then a wall with two openings, then the auditorium, stepping down to the screen."""
    p, a, b, d = r.p, r.x0, r.x1, -r.deep
    r.counter(a + 0.6, a + 3.8, -7.0, -6.4, "PaintMaroon", "GoldMetal", 1.05)
    p.box(a + 0.8, a + 1.7, -6.95, -6.45, 1.05, 1.85, "Glass")  # popcorn
    p.box(a + 0.78, a + 1.72, -6.97, -6.43, 1.85, 2.05, "PaintRed", 0.01)
    for k in range(70):
        p.ball((a + 0.86 + (k * 0.618 % 1) * 0.78, -6.9 + (k * 0.381 % 1) * 0.4, 1.09 + (k % 5) * 0.04), 0.03, "PetalYellow" if k % 3 else "PetalWhite", detail=1)
    r.put("ShopTill", a + 2.6, -6.7, 0, 1.05)
    r.put("ShopFridge", a + 1.6, -8.95)
    for y in (-3.4, -5.2, -7.0):  # poster frames
        p.box(b - 0.04, b, y - 0.45, y + 0.45, 0.9, 2.2, "GoldMetal", 0.008)
        p.box(b - 0.045, b - 0.04, y - 0.39, y + 0.39, 0.96, 2.14, ("PaintNavy", "PaintTeal", "PaintMaroon")[int(-y) % 3])
    r.put("ShopArcade", b - 1.0, -9.15)
    r.put("ShopArcade", b - 1.8, -9.15)
    wall = -9.8
    for x0, x1 in ((a, -3.4), (-1.8, 1.8), (3.4, b)):
        p.box(x0, x1, wall - 0.2, wall, 0, r.high, "PlasterDark")
    for x0, x1 in ((-3.4, -1.8), (1.8, 3.4)):
        p.box(x0, x1, wall - 0.2, wall, 2.3, r.high, "PlasterDark")
        for x in (x0 + 0.14, x1 - 0.14):
            p.box(x - 0.14, x + 0.14, wall, wall + 0.08, 0.02, 2.3, "Vinyl", 0.03)
    for i in range(9):
        for x in (-4.6, -1.45, 1.45, 4.6):
            r.put("ShopSeats", x, -14.0 - i * 1.15, 180)
    p.box(a + 0.6, b - 0.6, d + 0.6, d + 2.4, 0, 0.7, "BoardsDark", 0.02)  # stage
    p.box(-4.6, 4.6, d + 0.3, d + 0.34, 1.0, r.high - 0.15, "MovieScreen")
    for s, x0, x1 in ((1, a, -4.6), (-1, 4.6, b)):  # curtains
        n = 8
        for k in range(n):
            x = x0 + (x1 - x0) * (k + 0.5) / n
            p.tube((x, d + 0.45, 0.7), (x, d + 0.45, r.high), (x1 - x0) / n * 0.55, "Vinyl", sides=10)
    r.lights((-3.6, 3.6), (-3.2, -7.2))
    for y in (-13.0, -18.0, -23.0):
        for x, yaw in ((a, -90), (b, 90)):  # wall lamps
            s = 1 if x < 0 else -1
            p.box(*sorted((x, x + s * 0.05)), y - 0.1, y + 0.1, 1.9, 2.3, "GoldMetal", 0.01)
            p.tube((x + s * 0.12, y, 2.0), (x + s * 0.12, y, 2.2), 0.05, "Bulb", 0.09, 14)
        r.put("ShopPendant", 0.0, y, 0, r.high)


# name: (open door, counted from the left over all pieces of the storefront; how deep; floor; walls; ceiling; furnished by; share of the width, from the left)
ROOMS = {
    "N832": (2, 13.0, "Rubber", "PlasterGrey", "Ceiling", gym, (0, 1)),
    "N824": (1, 11.5, "Boards", "DrywallWhite", "DrywallWhite", clothing, (0, 1)),
    "N818": (2, 13.0, "Lino", "PlasterYellow", "Ceiling", thrift, (0, 1)),
    "N814": (3, 15.5, "BoardsDark", "PlasterDark", "PlasterDark", pool_hall, (0, 1)),
    "N806": (2, 11.0, "Boards", "DrywallSage", "DrywallWhite", antiques, (0, 1)),
    "N800": (2, 10.0, "LinoRed", "DrywallRose", "DrywallWhite", ice_cream, (0, 1)),
    "N722": (1, 14.5, "Marble", "DrywallCream", "DrywallWhite", bank, (0, 1)),
    "N714": (4, 12.5, "LinoRed", "PlasterYellow", "Ceiling", diner, (0, 1)),
    "N710": (3, 17.5, "Boards", "DrywallCream", "DrywallWhite", furniture_store, (0, 1)),
    "S839": (1, 10.0, "Lino", "DrywallTeal", "DrywallWhite", hair, (0, 1)),
    "S831": (3, 13.0, "LinoRed", "Plaster", "Ceiling", burgers, (0, 1)),
    "S825": (2, 14.5, "BoardsDark", "PlasterNavy", "PlasterDark", bar, (0, 1)),
    "S823": (4, 30.0, "CarpetRed", "PlasterDark", "PlasterDark", cinema, (0, 1)),
    "S821": (2, 11.5, "CarpetGrey", "DrywallWhite", "DrywallWhite", jewelry, (0, 1)),
    "S817": (6, 9.5, "Lino", "DrywallSage", "DrywallWhite", flowers, (0.44, 1)),
    "S813": (2, 12.5, "BoardsDark", "PlasterGrey", "Ceiling", records, (0, 1)),
    "S733": (2, 12.0, "CarpetTan", "DrywallRose", "DrywallWhite", bridal, (0, 1)),
    "S731": (2, 12.0, "Lino", "DrywallWhite", "DrywallWhite", hair, (0, 1)),
    "S725": (3, 9.5, "LinoRed", "DrywallRose", "DrywallWhite", candy, (0, 1)),
    "S709": (4, 11.5, "CarpetBlue", "PlasterNavy", "PlasterDark", games, (0, 1)),
    "S701": (2, 11.5, "Lino", "DrywallGrey", "DrywallWhite", dentist, (0, 1)),
}
antigo.OPEN.update({name: (row[0], row[1], row[6]) for name, row in ROOMS.items()})


def shops(Part, put, KIT):
    furniture(Part, KIT)
    for name, (_, deep, floor, wall, ceiling, furnish, _) in ROOMS.items():
        x0, x1, ground, door, spot = antigo.INSIDE[name]
        r = Room(Part, put, name, spot, deep, ground - 0.3, floor, wall, ceiling, x0, x1, door)
        furnish(r)
        r.p.done()
        put("ShopRoom" + name, spot[0], spot[1], CURB, spot[2])
