"""The motel, the care home, and the parks: shelters, playgrounds, courts, soccer fields and piers on the lake.

Positions come from the map. The motel stands on a mapped outline, but which building it is, its look and all names are made up.
"""
import math

import numpy as np

import antigo_civic as civic
import antigo_works as works
from antigo import quad

works.WHERE["care"] = (1563, 758)
MOTEL = (1121, 2214)
SHELTERS = ((392, -246, -30), (755, 267, 0), (1021, -598, 0), (1171, -573, 0), (-255, -950, 0))  # x, y, turn
BIG_SHELTER = (379, 704)
# A mapped pitch each: middle, turn.
TENNIS = ((-1503, -943.5, 1), (-1486, -943.2, 1), (-1469, -942.9, 1), (-1452, -942.6, 1), (-1504, -907.7, 4), (-1487, -906.6, 4), (-1470, -905.4, 4), (-1453, -904.2, 4), (49, 1224.3, -2), (66, 1223.7, -2))
HOOPS = ((-1681, -1065, 0), (-1622, -925, 94), (-284, 516, 3))
SOCCER = ((-1671, -1128, 3), (-821, -123, 4), (-131, -951, 86))
PIERS = ((700, 188.5, 172), (850, 179.5, 180), (430, 212, 164))
GAZEBO = (725, 207)


def claims(g):
    c = g.centroid
    return any(math.dist((c.x, c.y), q[:2]) < 6 for q in (MOTEL, BIG_SHELTER, *SHELTERS))


def materials(textured, plain):
    textured("CourtGreen", "Asphalt", 6.0, (0.16, 0.42, 0.26))
    textured("CourtBlue", "Asphalt", 6.0, (0.16, 0.30, 0.55))
    plain("PoolWater", (0.03, 0.30, 0.38), 0.05)


# ---------- the motel ----------
def motel(Site, put):
    """Two floors of doors along an outside walkway, an office with a drive-through roof, and a neon sign."""
    p = Site("BlocksMotel")
    x, y = MOTEL
    with p.moved(0, 0, -90):  # drawn facing +Y, turned to face east
        n, w = 16, 3.9
        a0 = -38.0 + 14
        for f, z in enumerate((0.0, 3.0)):
            for i in range(n - 2):
                a = a0 + (i + 0.5) * w
                p.box(a - w / 2, a + w / 2, -9, 5, z, z + 3.0, "StuccoCream" if f else "PaleCream")
                p.box(a - 1.55, a - 0.5, 5, 5.07, z + 0.05, z + 2.25, "PaintWhite")
                p.box(a - 1.47, a - 0.58, 5.05, 5.1, z + 0.05, z + 2.15, ("PaintBlue", "PaintRed")[f])
                p.box(a - 0.72, a - 0.66, 5.1, 5.16, z + 1.0, z + 1.12, "Chrome")
                p.text(str((f + 1) * 100 + i + 1), a - 1.02, 5.105, z + 1.75, 0.22, "PaintWhite", 0.008)
                p.box(a - 0.2, a + 1.65, 5, 5.06, z + 0.85, z + 2.25, "PaintWhite")
                p.box(a - 0.12, a + 1.57, 5.05, 5.075, z + 0.93, z + 2.17, "PaneDark")
                if (i * 5 + f * 3) % 4:
                    p.box(a - 0.12, a + 0.5 + 0.25 * (i % 4), 5.076, 5.082, z + 0.93, z + 2.17, "Curtain")
                if (i * 3 + f) % 5 == 0:
                    p.box(a - 0.05, a + 1.5, 5.083, 5.087, z + 0.95, z + 2.15, "Shade")
                p.box(a + 0.1, a + 1.3, 5, 5.3, z + 0.12, z + 0.75, "MetalSteel")  # room heater and air conditioner
                p.box(a - 0.40, a - 0.28, 5, 5.12, z + 1.95, z + 2.15, "LampGlow")
        lo, hi = a0, a0 + (n - 2) * w
        for i in range(n - 1):  # back windows
            a = a0 + (i + 0.5) * w
            if a < hi:
                for z in (1.4, 4.4):
                    p.box(a - 0.5, a + 0.5, -9.05, -9, z, z + 0.8, "PaneDark")
        p.box(lo, hi, 5, 7.0, 2.85, 3.03, "Concrete")  # upstairs walkway
        p.box(lo, hi, 5, 7.2, 0, 0.12, "Concrete")
        p.box(lo - 0.4, hi + 0.4, -9.5, 7.5, 6.0, 6.35, "PaintWhite")
        p.box(lo - 0.42, hi + 0.42, -9.52, 7.52, 6.12, 6.28, "PaintRed")
        for i in range(n - 1):
            a = lo + i * w
            p.box(a - 0.07, a + 0.07, 6.82, 6.96, 0.12, 6.0, "PaintWhite")
        for z in (3.15, 4.05):
            p.box(lo, hi, 6.86, 6.92, z, z + 0.06, "PaintBlue")
        for i in range(int((hi - lo) / 0.28)):
            a = lo + 0.14 + i * 0.28
            p.box(a - 0.015, a + 0.015, 6.875, 6.905, 3.18, 4.06, "PaintBlue")
        for a, s in ((lo, -1), (hi, 1)):  # stairs at both ends
            for i in range(16):
                b, z = 5.7 - i * 0.29, 3.0 - (i + 1) * 0.18
                p.box(*sorted((a + s * 0.15, a + s * 1.35)), b - 0.3, b, z, z + 0.06, "Concrete")
            p.box(*sorted((a, a + s * 1.4)), 5.7, 7.0, 2.85, 3.03, "Concrete")
            for q in (0.12, 1.38):
                p.tube((a + s * q, 5.7, 3.95), (a + s * q, 1.1, 1.0), 0.03, "PaintBlue", sides=6)
        # Office
        civic.mass(p, -38, lo - 1.6, -7, 7, 4.4, "StoneTan", back=[(0, 1.2, 1.6, 1.4, "pair")], bands=((3.3, 4.0, "PaintRed"),), cap="PaintWhite")
        with p.moved(-31.8, 7):
            civic.glazing(p, -5, 5, 0.3, 2.9, 1.4)
            civic.doors(p, 0, 2)
            p.text("OFFICE", 0, 0.06, 3.65, 0.6, "PaintWhite", 0.04)
            civic.canopy(p, -5.5, 5.5, 8.5, 3.95, (-4.6, 4.6), "PaintWhite", "PaintRed", 0.55)
            p.box(3.3, 3.95, 0.05, 0.1, 1.3, 1.65, "NeonRed")
        for a, c in ((-0.7, "PaintBlue"), (0.7, "PaintRed")):  # ice and pop, under the stairs side
            p.box(lo - 1.45, lo - 0.35, 3.1 + a, 3.1 + a + 1.0, 0, 1.9, c)
        # Pool behind a fence
        px, py = 22, 22
        p.box(px - 11, px + 11, py - 6.5, py + 6.5, 0, 0.10, "Concrete")
        p.box(px - 6.2, px + 6.2, py - 3.2, py + 3.2, 0.1, 0.16, "PaintWhite")
        p.box(px - 5.8, px + 5.8, py - 2.8, py + 2.8, 0.12, 0.175, "PoolWater")
        fence(p, px - 11, px + 11, py - 6.5, py + 6.5, 1.5, "PaintWhite")
        for i in range(5):
            a = px - 8 + i * 4
            p.box(a - 0.3, a + 0.3, py + 4.0, py + 5.7, 0.35, 0.42, ("PaintBlue", "PaintWhite")[i % 2])
            quad(p, [(a - 0.3, py + 5.7, 0.4), (a + 0.3, py + 5.7, 0.4), (a + 0.3, py + 6.2, 1.0), (a - 0.3, py + 6.2, 1.0)], ("PaintBlue", "PaintWhite")[i % 2], 0.05)
    # Sign by the drive, lettered on both sides
    with p.moved(44, 34, 0):
        for a in (-1.6, 1.6):
            p.box(a - 0.15, a + 0.15, -0.15, 0.15, 0, 8.6, "PaintNavy")
        p.box(-3.2, 3.2, -0.3, 0.3, 5.2, 8.2, "PaintNavy")
        p.box(-2.2, 2.2, -0.2, 0.2, 3.9, 4.9, "PaintWhite")
        for turn in (0, 180):
            with p.moved(0, 0, turn):
                p.text("PINE LAKE", 0, 0.32, 7.45, 1.0, "NeonBlue", 0.03)
                p.text("MOTEL", 0, 0.32, 6.15, 1.55, "NeonRed", 0.03)
                p.text("VACANCY  POOL", 0, 0.22, 4.4, 0.55, "PaintRed", 0.02)
        p.tube((0, 0, 8.2), (0, 0, 9.6), 0.75, "PaintGreen", 0.05, 8)
        p.tube((0, 0, 8.9), (0, 0, 10.3), 0.55, "PaintGreen", 0.03, 8)
    p.done()
    put("BlocksMotel", x, y, civic.CURB)
    civic.clear(x, y, 0, 5, 35, -40, 40)


def fence(p, x0, x1, y0, y1, h, mat="MetalSteel", wires=0, gate=True):
    """Posts and rails around a rectangle, with a gap in the front."""
    for a, b, turn, L in (((x0 + x1) / 2, y1, 0, x1 - x0), ((x0 + x1) / 2, y0, 180, x1 - x0), (x0, (y0 + y1) / 2, 90, y1 - y0), (x1, (y0 + y1) / 2, -90, y1 - y0)):
        with p.moved(a, b, turn):
            n = max(1, round(L / 3))
            runs = [(-L / 2, -0.8), (0.8, L / 2)] if gate and turn == 180 else [(-L / 2, L / 2)]
            for i in range(n + 1):
                c = -L / 2 + L * i / n
                if any(s - 0.1 <= c <= e + 0.1 for s, e in runs):
                    p.tube((c, 0, 0), (c, 0, h), 0.035, mat, sides=6)
            for s, e in runs:
                p.box(s, e, -0.02, 0.02, h - 0.05, h, mat)
                for i in range(wires):
                    z = 0.1 + (h - 0.2) * i / wires
                    p.box(s, e, -0.008, 0.008, z, z + 0.016, mat)
                if not wires:
                    p.box(s, e, -0.02, 0.02, 0.12, 0.17, mat)
                    for i in range(int((e - s) / 0.24)):
                        p.box(s + i * 0.24 + 0.1, s + i * 0.24 + 0.125, -0.01, 0.01, 0.15, h - 0.03, mat)


# ---------- the care home ----------
def care(Site, put):
    """One floor of long wings under a steep shingled edge."""
    w = works.Yard(Site, put, "care")
    p, pts, h = w.p, w.pts, 3.4

    def wall(L):
        for x in works.spread(L, 4.2, 1.2) if L > 5 else ():
            p.box(x - 0.95, x + 0.95, 0, 0.05, 0.85, 2.55, "PaintWhite")
            p.box(x - 0.85, x + 0.85, 0.05, 0.07, 0.95, 2.45, "PaneDark")
            p.box(x - 0.03, x + 0.03, 0.07, 0.09, 0.95, 2.45, "PaintWhite")
            for s in (-1, 1):
                p.box(x + s * 1.17 - 0.2, x + s * 1.17 + 0.2, 0, 0.05, 0.85, 2.55, "PaintGreen")
    works.shell(p, pts, h, "BrickPale", "StoneTan", 0.6, cap="PaintWhite", each=wall)
    ring = []
    for i, b in enumerate(pts):  # push each corner in or out along its own diagonal
        a, c = np.array(pts[i - 1]), np.array(pts[(i + 1) % len(pts)])
        b = np.array(b)
        u, v = (b - a) / np.linalg.norm(b - a), (c - b) / np.linalg.norm(c - b)
        m = np.array([u[1] + v[1], -u[0] - v[0]])
        m = m / max(np.linalg.norm(m), 1e-6)
        m = m / max(0.6, m.dot([u[1], -u[0]]))
        ring.append((b + m * 0.75, b - m * 1.1))
    for (a, d), (b, c) in zip(ring, ring[1:] + ring[:1]):
        quad(p, [(*a, h - 0.15), (*b, h - 0.15), (*c, h + 1.9), (*d, h + 1.9)], "RoofDark", 0.12)
        quad(p, [(*a, h - 0.4), (*b, h - 0.4), (*b, h - 0.12), (*a, h - 0.12)], "PaintWhite", 0.06)
    works.deck(p, works.Polygon([tuple(d) for _, d in ring]).buffer(0), h + 1.8, "Lot")
    L, at = w.on("N")
    with at:
        for s in (-3.4, 3.0):
            for y in (6.4, 0.6):
                p.box(s, s + 0.4, y, y + 0.4, 0, 3.3, "StoneTan")
        p.box(-4.2, 4.2, 0, 7.4, 3.3, 3.7, "PaintWhite")
        for s in (-1, 1):
            quad(p, [(s * 4.6, 7.8, 3.6), (0, 7.8, 5.7), (0, -1.0, 5.7), (s * 4.6, -1.0, 3.6)][::s], "RoofDark", 0.12)
        works.profile(p, [(-4.1, 3.7), (4.1, 3.7), (0, 5.55)], 7.2, 7.4, "PaintWhite")
        civic.glazing(p, -2.6, 2.6, 0.1, 2.7, 1.3)
        civic.doors(p, 0, 2)
        p.text("MAPLE HOLLOW", 0, 7.42, 4.35, 0.6, "PaintGreen", 0.03)
    with p.moved(-12, 47, 0):
        civic.monument(p, "MAPLE HOLLOW CARE HOME", 6.4, "StoneTan", "PaintGreen")
    w.done()
    civic.clear(w.x, w.y, 0, facing_x(pts) - 6, facing_x(pts) + 6, 30, 45)


def facing_x(pts):
    return works.facing(pts, "N")[0][1]


# ---------- park things ----------
def table(p, x, y, turn=0):
    with p.moved(x, y, turn):
        p.box(-0.95, 0.95, -0.38, 0.38, 0.72, 0.77, "Wood")
        for s in (-1, 1):
            p.box(-0.95, 0.95, s * 0.72 - 0.13, s * 0.72 + 0.13, 0.43, 0.47, "Wood")
            p.box(s * 0.6 - 0.04, s * 0.6 + 0.04, -0.75, 0.75, 0.36, 0.43, "PoleWood")
            for t in (-1, 1):
                p.tube((s * 0.6, t * 0.62, 0), (s * 0.6, t * 0.2, 0.74), 0.04, "PoleWood", sides=6)


def shelter(p, w, d, tables):
    """An open picnic roof on log posts. The ridge runs front to back."""
    p.box(-w / 2, w / 2, -d / 2, d / 2, 0, 0.08, "Concrete")
    n = max(1, round(d / 4.5))
    for s in (-1, 1):
        for i in range(n + 1):
            y = -d / 2 + 0.4 + (d - 0.8) * i / n
            p.tube((s * (w / 2 - 0.4), y, 0), (s * (w / 2 - 0.4), y, 2.8), 0.14, "PoleWood", sides=10)
            p.tube((s * (w / 2 - 0.4), y, 2.0), (s * (w / 2 - 1.3), y, 3.0), 0.07, "PoleWood", sides=6)
        p.box(s * (w / 2 - 0.4) - 0.1, s * (w / 2 - 0.4) + 0.1, -d / 2, d / 2, 2.75, 3.0, "Wood")
        k = 0.45
        quad(p, [(s * (w / 2 + 0.6), d / 2 + 0.6, 2.95 - 0.6 * k), (0, d / 2 + 0.6, 2.95 + w / 2 * k), (0, -d / 2 - 0.6, 2.95 + w / 2 * k), (s * (w / 2 + 0.6), -d / 2 - 0.6, 2.95 - 0.6 * k)][::s], "RoofDark", 0.14)
    for i in range(n + 1):
        y = -d / 2 + 0.4 + (d - 0.8) * i / n
        p.box(-w / 2 + 0.4, w / 2 - 0.4, y - 0.08, y + 0.08, 2.75, 3.0, "Wood")
        p.box(-0.08, 0.08, y - 0.08, y + 0.08, 3.0, 2.9 + w / 2 * k, "Wood")
    for i in range(tables):
        for s in (-1, 1):
            table(p, s * w * 0.2, -d / 2 + d * (i + 0.5) / tables)


def small_things(Site):
    p = Site("BlocksShelter")
    shelter(p, 7.5, 10.5, 3)
    p.done()
    p = Site("BlocksShelterBig")
    shelter(p, 10, 31, 8)
    p.box(-3.5, 3.5, -15, -12.2, 0.08, 2.7, "StoneTan")  # kitchen at one end
    with p.moved(0, -12.2):
        p.box(-2.2, 2.2, 0, 0.05, 1.05, 2.2, "MetalSteel")
        p.box(-2.5, 2.5, 0, 0.45, 0.95, 1.03, "Wood")
    p.done()
    p = Site("BlocksPlayground")
    civic.playground(p, 0, 0)
    p.done()
    p = Site("PicnicTable")
    table(p, 0, 0)
    p.done()
    p = Site("ParkBench")
    for s in (-0.7, 0.7):
        p.box(s - 0.04, s + 0.04, -0.25, 0.25, 0, 0.42, "MetalDark")
        quad(p, [(s - 0.04, -0.22, 0.4), (s + 0.04, -0.22, 0.4), (s + 0.04, -0.36, 0.95), (s - 0.04, -0.36, 0.95)], "MetalDark", 0.05)
    for y in (-0.16, 0.02, 0.2):
        p.box(-0.95, 0.95, y - 0.07, y + 0.07, 0.42, 0.46, "Wood")
    for y, z in ((-0.24, 0.55), (-0.30, 0.75)):
        p.box(-0.95, 0.95, y - 0.02, y + 0.02, z, z + 0.14, "Wood")
    p.done()
    p = Site("ParkGrill")
    p.tube((0, 0, 0), (0, 0, 0.8), 0.04, "MetalDark", sides=8)
    p.box(-0.3, 0.3, -0.2, 0.2, 0.8, 0.84, "MetalDark")
    for a, b, c, d in ((-0.3, 0.3, -0.2, -0.17), (-0.3, -0.27, -0.2, 0.2), (0.27, 0.3, -0.2, 0.2)):
        p.box(a, b, c, d, 0.84, 1.08, "MetalDark")
    for i in range(9):
        p.box(-0.27 + i * 0.065, -0.255 + i * 0.065, -0.18, 0.2, 1.02, 1.035, "MetalSteel")
    p.done()
    p = Site("BlocksTennis")  # one court, 24 m long the way it faces
    p.box(-8.3, 8.3, -17, 17, 0, 0.03, "CourtGreen")
    p.box(-5.5, 5.5, -11.9, 11.9, 0.03, 0.036, "CourtBlue")
    for a, b, c, d in ((-5.5, 5.5, -11.9, -11.8), (-5.5, 5.5, 11.8, 11.9), *((x - 0.03, x + 0.03, -11.9, 11.9) for x in (-5.46, -4.12, 4.12, 5.46)), (-4.12, 4.12, -6.43, -6.37), (-4.12, 4.12, 6.37, 6.43), (-0.03, 0.03, -6.4, 6.4)):
        p.box(a, b, c, d, 0.036, 0.042, "PaintWhite")
    for x in (-6.4, 6.4):
        p.tube((x, 0, 0), (x, 0, 1.07), 0.05, "PaintGreen", sides=8)
    p.box(-6.4, 6.4, -0.02, 0.02, 0.98, 1.05, "PaintWhite")
    for i in range(9):
        p.box(-6.4, 6.4, -0.006, 0.006, 0.12 + i * 0.1, 0.13 + i * 0.1, "PaintBlack")
    for i in range(54):
        p.box(-6.36 + i * 0.24, -6.35 + i * 0.24, -0.006, 0.006, 0.1, 1.0, "PaintBlack")
    for y in (-17, 17):  # tall back fences
        for i in range(7):
            p.tube((-8.3 + i * 16.6 / 6, y, 0), (-8.3 + i * 16.6 / 6, y, 3), 0.035, "MetalSteel", sides=6)
        for i in range(13):
            p.box(-8.3, 8.3, y - 0.008, y + 0.008, 0.05 + i * 0.245, 0.066 + i * 0.245, "MetalSteel")
        for i in range(56):
            p.box(-8.3 + i * 0.3, -8.288 + i * 0.3, y - 0.006, y + 0.006, 0.05, 3, "MetalSteel")
    p.done()
    p = Site("BlocksHoops")
    p.box(-7.2, 7.2, -12.5, 12.5, 0, 0.03, "Lot")
    ring = [(1.8 * math.cos(math.tau * i / 24), 1.8 * math.sin(math.tau * i / 24)) for i in range(25)]
    for a, b in zip(ring, ring[1:]):
        p.tube((*a, 0.03), (*b, 0.03), 0.03, "PaintWhite", sides=4)
    for a, b, c, d in ((-7, 7, -0.03, 0.03), (-7, 7, -12.2, -12.14), (-7, 7, 12.14, 12.2), (-7, -6.94, -12.2, 12.2), (6.94, 7, -12.2, 12.2)):
        p.box(a, b, c, d, 0.03, 0.036, "PaintWhite")
    for turn in (0, 180):
        with p.moved(0, -12.2, 0) if turn == 0 else p.moved(0, 12.2, 180):
            for a, b, c, d in ((-2.45, -2.39, 0, 5.8), (2.39, 2.45, 0, 5.8), (-2.45, 2.45, 5.74, 5.8)):
                p.box(a, b, c, d, 0.03, 0.036, "PaintWhite")
            p.tube((0, -0.2, 0), (0, -0.2, 3.3), 0.08, "MetalDark", sides=10)
            p.tube((0, -0.2, 3.2), (0, 1.0, 3.4), 0.06, "MetalDark", sides=8)
            p.box(-0.9, 0.9, 1.0, 1.05, 2.9, 3.95, "PaintWhite")
            for a, b, c, d in ((-0.3, 0.3, 3.05, 3.09), (-0.3, 0.3, 3.46, 3.5), (-0.3, -0.26, 3.05, 3.5), (0.26, 0.3, 3.05, 3.5)):
                p.box(a, b, 1.05, 1.06, c, d, "PaintRed")
            rim = [(0.23 * math.cos(math.tau * i / 14), 1.35 + 0.23 * math.sin(math.tau * i / 14)) for i in range(15)]
            for a, b in zip(rim, rim[1:]):
                p.tube((*a, 3.05), (*b, 3.05), 0.015, "PaintRed", sides=5)
                p.tube((*a, 3.05), (a[0] * 0.6, 1.35 + (a[1] - 1.35) * 0.6, 2.65), 0.008, "PaintWhite", sides=4)
    p.done()
    p = Site("BlocksSoccer")  # goals at both ends of the long way
    for a, b, c, d in ((-31, 31, -20, -19.9), (-31, 31, 19.9, 20), (-31, -30.9, -20, 20), (30.9, 31, -20, 20), (-0.05, 0.05, -20, 20), *((x, x + 0.1, -10, 10) for x in (-20, 19.9)), *((min(x, y), max(x, y), s * 10 - 0.05, s * 10 + 0.05) for x, y in ((-31, -20), (20, 31)) for s in (-1, 1))):
        p.box(a, b, c, d, 0, 0.02, "PaintWhite")
    ring = [(7 * math.cos(math.tau * i / 32), 7 * math.sin(math.tau * i / 32)) for i in range(33)]
    for a, b in zip(ring, ring[1:]):
        p.tube((*a, 0.0), (*b, 0.0), 0.05, "PaintWhite", sides=4)
    for s in (-1, 1):
        for y in (-3.2, 3.2):
            p.tube((s * 31, y, 0), (s * 31, y, 2.4), 0.06, "PaintWhite", sides=10)
            p.tube((s * 31, y, 2.4), (s * 32.8, y, 0), 0.03, "PaintWhite", sides=6)
        p.tube((s * 31, -3.2, 2.4), (s * 31, 3.2, 2.4), 0.06, "PaintWhite", sides=10)
        for i in range(17):
            y = -3.2 + i * 0.4
            p.tube((s * 31, y, 2.4), (s * 32.8, y, 0), 0.008, "PaintWhite", sides=4)
        for i in range(1, 7):
            p.box(*sorted((s * (31 + 1.8 * i / 7), s * (31.012 + 1.8 * i / 7))), -3.2, 3.2, 2.4 * (1 - i / 7), 2.4 * (1 - i / 7) + 0.014, "PaintWhite")
    p.done()
    p = Site("BlocksPier")  # starts on the shore at 0,0 and runs out toward +Y
    for i in range(80):
        p.box(-1.0, 1.0, -2 + i * 0.2, -2 + i * 0.2 + 0.18, 0.1, 0.16, "Wood")
    for i in range(24):
        p.box(-3.5 + i * 0.3, -3.5 + i * 0.3 + 0.27, 14, 17.5, 0.1, 0.16, "Wood")
    for y in (2, 6, 10, 14.2, 17.3):
        for x in (-0.95, 0.95) if y < 14 else (-3.3, 0, 3.3):
            p.tube((x, y, -2.5), (x, y, 1.0 if y > 14 else 0.1), 0.1, "PoleWood", sides=8)
    for s in (-3.4, 3.4):
        p.box(s - 0.04, s + 0.04, 14.2, 17.3, 0.92, 1.0, "Wood")
    p.box(-3.4, 3.4, 17.26, 17.34, 0.92, 1.0, "Wood")
    with p.moved(2.3, 8, 6, -0.62):  # a rowboat tied alongside
        for s in (-1, 1):
            quad(p, [(s * 0.35, -1.6, 0), (s * 0.7, -1.7, 0.5), (s * 0.7, 1.0, 0.5), (s * 0.35, 0.9, 0)][::s], "PaintGreen", 0.05)
            quad(p, [(s * 0.35, 0.9, 0), (s * 0.7, 1.0, 0.5), (0, 2.3, 0.6), (0, 1.9, 0.1)][::s], "PaintGreen", 0.05)
        p.box(-0.68, 0.68, -1.72, -1.62, 0, 0.5, "PaintGreen")
        p.box(-0.4, 0.4, -1.65, 1.2, 0.0, 0.05, "Wood")
        for y in (-1.0, 0.3):
            p.box(-0.62, 0.62, y - 0.12, y + 0.12, 0.3, 0.34, "Wood")
    p.done()
    p = Site("BlocksGazebo")
    n, r = 8, 3.6
    at = lambda i, q, z: (q * math.cos(math.tau * (i + 0.5) / n), q * math.sin(math.tau * (i + 0.5) / n), z)
    p.tube((0, 0, 0), (0, 0, 0.45), r + 0.3, "Concrete", sides=n)
    p.box(r, r + 1.0, -1.0, 1.0, 0, 0.22, "Concrete")
    p.tube((0, 0, 3.1), (0, 0, 5.4), r + 0.9, "RoofDark", 0.15, n)
    p.tube((0, 0, 5.3), (0, 0, 6.1), 0.12, "PaintWhite", 0.02, 8)
    for i in range(n):
        p.tube(at(i, r, 0.45), at(i, r, 3.15), 0.09, "PaintWhite", sides=10)
        p.tube(at(i, r, 3.0), at(i + 1, r, 3.0), 0.09, "PaintWhite", sides=6)
        if i != n - 1:
            for z in (0.65, 1.35):
                p.tube(at(i, r, z), at(i + 1, r, z), 0.04, "PaintWhite", sides=6)
            a, b = np.array(at(i, r, 0.65)), np.array(at(i + 1, r, 0.65))
            for k in range(1, 12):
                q = a + (b - a) * k / 12
                p.tube(tuple(q), (q[0], q[1], 1.35), 0.018, "PaintWhite", sides=4)
    p.done()


def parks(put):
    C = civic.CURB
    put("BlocksShelterBig", *BIG_SHELTER, C)
    civic.clear(*BIG_SHELTER, 0, -6, 6, -17, 17)
    put("BlocksPlayground", 400, 700, C, 90)
    civic.clear(400, 700, 90, -11, 11, -8, 8)
    for x, y, turn in SHELTERS:
        put("BlocksShelter", x, y, C, turn)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        at = lambda a, b: (x + a * c - b * s, y + a * s + b * c)
        civic.clear(x, y, turn, -5, 5, -7, 7)
        put("BlocksPlayground", *at(-20, 4), C, turn)
        civic.clear(*at(-20, 4), turn, -11, 11, -8, 8)
        for a, b, t in ((8, 7, 20), (9, -3, 80), (-9, -11, 5), (2, -12, 40)):
            put("PicnicTable", *at(a, b), C, turn + t)
        for a, b in ((6.2, 5), (6.2, -5)):
            put("ParkGrill", *at(a, b), C, turn - 90)
        for a, b, t in ((-8.5, 7, 90), (-13, -5.5, 0), (-26, -5.5, 0)):
            put("ParkBench", *at(a, b), C, turn + t)
    for name, spots, w, d in (("BlocksTennis", TENNIS, 8.5, 17.5), ("BlocksHoops", HOOPS, 7.5, 12.7), ("BlocksSoccer", SOCCER, 33, 20)):
        for x, y, turn in spots:
            put(name, x, y, C, turn)
            civic.clear(x, y, turn, -w, w, -d, d)
    for x, y, turn in PIERS:
        put("BlocksPier", x, y, C, turn)
    put("BlocksGazebo", *GAZEBO, C, 90)
    civic.clear(*GAZEBO, 0, -5, 5, -5, 5)
    for x, y, t in ((738, 200, 190), (712, 201, 170), (690, 198, 175), (835, 187, 180), (865, 187, 180)):
        put("ParkBench", x, y, C, t)


def walks():
    s = civic.antigo_town.strip
    x, y = MOTEL
    L = lambda x0, x1, y0, y1: works.Polygon([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    return (("Lot", L(x + 7, x + 34, y - 40, y + 40)), ("Lot", s((x + 26, y + 38), (x + 40, y + 62), 8)),
            ("Concrete", s((755, 273), (755, 317), 2.0)), ("Concrete", s((755, 261), (728, 212), 2.0)), ("Concrete", s((723, 204), (702, 191), 2.0)),
            ("Lot", s((1564, 795), (1564, 812), 7)), ("Concrete", s((384, 704), (391, 702), 2.0)))


def build(Site, put):
    motel(Site, put)
    care(Site, put)
    small_things(Site)
    parks(put)
