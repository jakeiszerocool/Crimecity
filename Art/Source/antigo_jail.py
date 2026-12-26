"""The county jail and the state prison, out in the country south-east of town. Made up; they copy no real jail.

They stand where LockupSpot() in TownProps.cpp puts prisoners: people arrive on the middle of each, and other inmates stand around it, so the
middle is kept clear. y is negative towards the cells. Everything called Jail... is solid in the game, by its real shape.
"""
import math

from antigo import quad

JAIL, PRISON = (3300.0, -3000.0), (3300.0, -3300.0)
CELL_W, CELL_D, CELL_H = 2.6, 3.4, 2.75
FLOOR = 0.03
LIFT = 0.11    # the countryside lies at 0.10
CLEARING = 70.0  # no woods this close


def materials(textured, plain):
    textured("JailBlockwork", "Block", 1.3, (0.80, 0.79, 0.72))
    textured("JailStripe", "Block", 1.3, (0.24, 0.36, 0.42))
    textured("JailFloor", "Concrete", 2.4, (0.62, 0.62, 0.60))
    plain("JailSteel", (0.30, 0.36, 0.38), 0.45, 0.2)
    plain("JailMattress", (0.10, 0.17, 0.30), 0.8)
    plain("JailOrange", (0.72, 0.20, 0.03), 0.8)


def bars(p, x0, x1, y, z0, z1):
    n = round((x1 - x0) / 0.115)
    for i in range(1, n):
        x = x0 + (x1 - x0) * i / n
        p.tube((x, y, z0), (x, y, z1), 0.012, "JailSteel", sides=6)
    for z in (z0, (z0 + z1) / 2, z1 - 0.05):
        p.box(x0, x1, y - 0.02, y + 0.02, z, z + 0.05, "JailSteel")


def cell(Part):
    """One cell, front bars at y = 0. The door is slid open; both bunks are made."""
    p = Part("JailCell")
    w, d, h = CELL_W / 2, CELL_D, CELL_H
    for s in (-1, 1):
        p.box(*sorted((s * (w - 0.06), s * w)), -d, 0, 0, h, "JailBlockwork")
        p.box(*sorted((s * (w - 0.066), s * (w - 0.06))), -d + 0.1, -0.04, 0.02, 1.1, "JailStripe")
    p.box(-w, w, -d, -d + 0.1, 0, h, "JailBlockwork")
    p.box(-w + 0.06, w - 0.06, -d + 0.1, -d + 0.106, 0.02, 1.1, "JailStripe")
    p.box(-w, w, -d, 0, h, h + 0.1, "Concrete")
    p.box(-w + 0.06, w - 0.06, -d + 0.1, 0, 0, 0.02, "JailFloor")
    p.box(-w, w, -0.05, 0.05, 2.25, h, "JailSteel", 0.008)  # over the door
    p.box(-w, w, -0.04, 0.04, 0.02, 0.05, "JailSteel")
    bars(p, -w + 0.06, 0.28, 0, 0.05, 2.25)
    for x in (0.28, 1.14):
        p.box(x - 0.03, x + 0.03, -0.04, 0.04, 0.02, 2.25, "JailSteel")
    bars(p, -0.62, 0.24, 0.07, 0.07, 2.2)  # the door
    for x in (-0.65, 0.24):
        p.box(x, x + 0.05, 0.045, 0.095, 0.06, 2.22, "JailSteel")
    p.box(0.02, 0.24, 0.04, 0.1, 1.0, 1.22, "JailSteel", 0.008)
    for z in (0.42, 1.45):  # bunks along the left wall
        p.box(-w + 0.06, -w + 0.86, -d + 0.1, -d + 2.15, z, z + 0.05, "JailSteel", 0.008)
        p.box(-w + 0.08, -w + 0.83, -d + 0.13, -d + 2.12, z + 0.05, z + 0.14, "JailMattress", 0.03)
        p.box(-w + 0.08, -w + 0.84, -d + 0.75, -d + 2.13, z + 0.12, z + 0.16, "CarpetGrey", 0.015)
        p.box(-w + 0.16, -w + 0.74, -d + 0.17, -d + 0.5, z + 0.14, z + 0.23, "PaintWhite", 0.04)
    for y in (-d + 0.16, -d + 2.1):
        p.box(-w + 0.82, -w + 0.86, y - 0.02, y + 0.02, 0.02, 1.5, "JailSteel")
    for z in (0.75, 1.05, 1.3):
        p.box(-w + 0.82, -w + 0.86, -d + 1.75, -d + 2.1, z, z + 0.03, "JailSteel")
    x, y = 0.75, -d + 0.1  # steel toilet with a basin on top
    p.box(x - 0.24, x + 0.24, y, y + 0.32, 0.02, 0.95, "MetalSteel", 0.02)
    p.box(x - 0.18, x + 0.18, y + 0.04, y + 0.26, 0.945, 0.955, "PaintBlack")
    p.tube((x, y + 0.05, 0.95), (x, y + 0.12, 1.06), 0.012, "Chrome", sides=8)
    p.tube((x, y + 0.5, 0.02), (x, y + 0.5, 0.4), 0.15, "MetalSteel", 0.2, 20)
    p.tube((x, y + 0.5, 0.4), (x, y + 0.5, 0.42), 0.2, "Chrome", 0.2, 20)
    p.tube((x, y + 0.5, 0.42), (x, y + 0.5, 0.425), 0.13, "PaintBlack", sides=20)
    p.box(x - 0.2, x + 0.2, y, y + 0.01, 1.3, 1.75, "Mirror")
    p.box(w - 0.5, w - 0.06, -1.75, -1.0, 0.72, 0.76, "JailSteel", 0.006)  # shelf to write on, with a stool
    p.tube((w - 0.62, -1.38, 0.02), (w - 0.62, -1.38, 0.44), 0.03, "JailSteel", sides=10)
    p.tube((w - 0.62, -1.38, 0.44), (w - 0.62, -1.38, 0.47), 0.15, "JailSteel", sides=18)
    p.box(w - 0.35, w - 0.15, -1.5, -1.3, 0.76, 0.79, "PaintCream", 0.003, spin=12)
    p.box(-0.12, 0.12, -d + 0.1, -d + 0.106, 1.75, 2.3, "Shade")  # slit window
    p.box(-0.3, 0.3, -1.9, -1.7, h - 0.04, h, "Tube")
    p.done()


def table(Part):
    p = Part("JailTable")  # steel, with four seats bolted on
    p.tube((0, 0, 0), (0, 0, 0.74), 0.06, "JailSteel", sides=14)
    p.box(-0.48, 0.48, -0.48, 0.48, 0.74, 0.77, "MetalSteel", 0.01)
    for i in range(4):
        c, s = math.cos(i * math.pi / 2), math.sin(i * math.pi / 2)
        p.tube((c * 0.05, s * 0.05, 0.2), (c * 0.74, s * 0.74, 0.2), 0.03, "JailSteel", sides=8)
        p.tube((c * 0.74, s * 0.74, 0.2), (c * 0.74, s * 0.74, 0.44), 0.03, "JailSteel", sides=8)
        p.tube((c * 0.74, s * 0.74, 0.44), (c * 0.74, s * 0.74, 0.47), 0.17, "MetalSteel", sides=18)
    for i in range(5):  # a hand of cards
        p.box(-0.12 + i * 0.05, -0.06 + i * 0.05, -0.16, -0.07, 0.771 + i * 0.001, 0.772 + i * 0.001, "PaintWhite", spin=i * 14 - 28)
    p.done()


def phone(p, x, y, out):
    """A phone on a wall that faces out (1 for +Y)."""
    side = lambda a, b: sorted((y + out * a, y + out * b))
    p.box(x - 0.13, x + 0.13, *side(0, 0.1), 1.15, 1.6, "MetalSteel", 0.012)
    p.box(x - 0.10, x - 0.05, *side(0.1, 0.15), 1.25, 1.5, "PaintBlack", 0.015)
    for i in range(3):
        for j in range(4):
            p.box(x + i * 0.035, x + 0.025 + i * 0.035, *side(0.1, 0.106), 1.25 + j * 0.035, 1.275 + j * 0.035, "Chrome")
    p.tube((x - 0.075, y + out * 0.12, 1.25), (x - 0.02, y + out * 0.1, 0.98), 0.008, "Chrome", sides=6)
    p.tube((x - 0.02, y + out * 0.1, 0.98), (x + 0.03, y + out * 0.06, 1.15), 0.008, "Chrome", sides=6)


def steel_door(p, x, y, out):
    side = lambda a, b: sorted((y + out * a, y + out * b))
    p.box(x - 0.62, x + 0.62, *side(0, 0.08), 0, 2.35, "JailSteel", 0.008)
    p.box(x - 0.5, x + 0.5, *side(0.08, 0.12), 0.05, 2.2, "MetalSteel", 0.01)
    p.box(x - 0.09, x + 0.09, *side(0.12, 0.126), 1.45, 1.85, "PaneDark")
    p.box(x + 0.3, x + 0.42, *side(0.12, 0.16), 0.95, 1.15, "Chrome", 0.01)


def shell(p, x0, x1, y0, y1, high, outside, thick=0.3, gaps=()):
    """Walls, floor and roof. gaps: (x0, x1, height) open in the +Y wall."""
    p.box(x0, x1, y0, y1, -0.3, FLOOR, "JailFloor")
    p.box(x0, x1, y0, y1, high, high + 0.4, "Concrete")
    p.box(x0 - thick - 0.1, x1 + thick + 0.1, y0 - thick - 0.1, y1 + thick + 0.1, high + 0.4, high + 0.55, "MetalSteel")
    ways = [(a, b, -0.31, h) for a, b, h in gaps]
    for t0, t1, m in ((0, 0.12, "JailBlockwork"), (0.12, thick, outside)):
        p.box(x0 - t1, x0 - t0, y0 - t0, y1 + t0, -0.3, high + 0.4, m)
        p.box(x1 + t0, x1 + t1, y0 - t0, y1 + t0, -0.3, high + 0.4, m)
        p.box(x0 - t1, x1 + t1, y0 - t1, y0 - t0, -0.3, high + 0.4, m)
        p.wall(x0 - t1, x1 + t1, -0.3, high + 0.4, y1 + t0, y1 + t1, ways, m)


def jail(Part, put):
    """One room of 18 by 18 m: six cells, a dayroom, the officers' booth, phones and the visiting windows."""
    p = Part("JailCounty")
    e, high = 9.0, 4.2
    shell(p, -e, e, -e, e, high, "BrickBrown")
    p.box(-3 * CELL_W, 3 * CELL_W, -e, -e + CELL_D, CELL_H + 0.13, high, "JailBlockwork")  # above the cells
    for s in (-1, 1):
        p.box(*sorted((s * (3 * CELL_W), s * e)), -e, -e + CELL_D, 0, high, "JailBlockwork")
    p.box(-3 * CELL_W, 3 * CELL_W, -e + CELL_D, -e + CELL_D + 0.015, CELL_H + 0.25, CELL_H + 0.65, "JailStripe")
    for i in range(6):
        put("JailCell", -2.5 * CELL_W + i * CELL_W, -e + CELL_D, 0, FLOOR)
    for s in (-1, 1):  # painted stripe
        p.box(*sorted((s * e, s * (e - 0.012))), -e + CELL_D, e, 0, 1.2, "JailStripe")
    # Officers' booth in the corner by the door
    x0, y0 = 5.6, 4.6
    p.box(x0, e, y0 - 0.15, y0, 0, 1.1, "JailBlockwork")
    p.box(x0 - 0.15, x0, y0 - 0.15, e, 0, 1.1, "JailBlockwork")
    p.box(x0, e, y0 - 0.15, y0, 2.5, high, "JailBlockwork")
    p.box(x0 - 0.15, x0, y0 - 0.15, e, 2.5, high, "JailBlockwork")
    p.box(x0 + 0.05, e, y0 - 0.09, y0 - 0.06, 1.1, 2.5, "Glass")
    p.box(x0 - 0.09, x0 - 0.06, y0, e, 1.1, 2.5, "Glass")
    for x, y in ((x0 - 0.075, y0 - 0.075), (7.3, y0 - 0.075), (x0 - 0.075, 6.8)):
        p.box(x - 0.05, x + 0.05, y - 0.05, y + 0.05, 1.1, 2.5, "JailSteel")
    p.box(x0, e, y0, y0 + 0.6, 0.72, 0.78, "MetalSteel", 0.008)
    for i in range(3):
        p.box(x0 + 0.4 + i * 0.95, x0 + 1.15 + i * 0.95, y0 + 0.12, y0 + 0.18, 0.85, 1.35, "PaintBlack", 0.01)
        p.box(x0 + 0.44 + i * 0.95, x0 + 1.11 + i * 0.95, y0 + 0.18, y0 + 0.185, 0.9, 1.3, "Screen")
    put("ShopChair", 7.3, 6.0, 180, FLOOR)
    # The way in, and the windows where visitors sit
    steel_door(p, 4.2, e, -1)
    for i in range(4):
        x = -7.6 + i * 1.9
        p.box(x - 0.55, x + 0.55, e - 0.04, e, 1.0, 1.9, "JailSteel", 0.008)
        p.box(x - 0.48, x + 0.48, e - 0.05, e - 0.04, 1.07, 1.83, "PaneDark")
        p.box(x - 0.6, x + 0.6, e - 0.45, e, 0.78, 0.82, "MetalSteel", 0.008)
        for s in (-1, 1):
            p.box(x + s * 0.92 - 0.03, x + s * 0.92 + 0.03, e - 0.6, e, 0.4, 2.1, "JailSteel")
        p.box(x + 0.62, x + 0.74, e - 0.09, e, 1.2, 1.5, "PaintBlack", 0.015)
        p.tube((x, e - 0.85, FLOOR), (x, e - 0.85, 0.45), 0.035, "JailSteel", sides=10)
        p.tube((x, e - 0.85, 0.45), (x, e - 0.85, 0.48), 0.17, "MetalSteel", sides=18)
    # Showers on the left wall, phones and a TV on the right one
    for i in range(2):
        y = -3.6 + i * 1.3
        p.box(-e, -e + 1.2, y - 0.68, y - 0.60, 0, 2.2, "JailBlockwork")
        p.tube((-e + 0.02, y, 2.0), (-e + 0.25, y, 1.95), 0.02, "Chrome", sides=8)
        p.tube((-e + 0.25, y, 1.95), (-e + 0.27, y, 1.88), 0.03, "Chrome", 0.06, 14)
        p.box(-e + 0.4, -e + 0.6, y - 0.1, y + 0.1, FLOOR, FLOOR + 0.004, "PaintBlack")
        p.box(-e + 1.18, -e + 1.2, y - 0.6, y + 0.1, 0.5, 1.9, "PaintWhite")
    p.box(-e, -e + 1.2, -1.68, -1.60, 0, 2.2, "JailBlockwork")
    p.box(e - 0.5, e, -4.3, -4.2, 0, 2.2, "JailBlockwork")
    for y in (-3.6, -2.9, -2.2):
        p.box(e - 0.1, e, y - 0.13, y + 0.13, 1.15, 1.6, "MetalSteel", 0.012)
        p.box(e - 0.15, e - 0.1, y + 0.05, y + 0.10, 1.25, 1.5, "PaintBlack", 0.015)
        p.box(e - 0.106, e - 0.1, y - 0.09, y + 0.01, 1.25, 1.4, "Chrome")
        p.tube((e - 0.12, y + 0.07, 1.25), (e - 0.1, y, 0.95), 0.008, "Chrome", sides=6)
        p.tube((e - 0.1, y, 0.95), (e - 0.06, y - 0.05, 1.15), 0.008, "Chrome", sides=6)
    p.box(e - 0.3, e, 0.9, 1.0, 2.5, 2.9, "JailSteel")
    p.box(e - 0.36, e - 0.28, 0.35, 1.55, 2.45, 3.15, "PaintBlack", 0.01)
    p.box(e - 0.365, e - 0.36, 0.4, 1.5, 2.5, 3.1, "Screen")
    for x in (-5.6, -2.0, 1.6, 5.2):
        put("JailTable", x, -3.4, 0, FLOOR)
    put("JailTable", -6.6, 5.4, 45, FLOOR)
    put("JailTable", -2.6, 6.0, 45, FLOOR)
    for x in (-5.6, 0, 5.6):
        for y in (-3.4, 0.6, 5.4):
            put("ShopTube", x, y, 0, high)
    # Outside: slits, a loading door and lamps
    out = e + 0.3
    for i in range(6):
        x = -2.5 * CELL_W + i * CELL_W
        p.box(x - 0.12, x + 0.12, -out - 0.02, -out, 1.8, 2.35, "PaneDark")
        p.box(x - 0.2, x + 0.2, -out - 0.05, -out, 1.7, 1.8, "Concrete")
    p.box(-out, out, out, out + 0.05, 0, 0.6, "Concrete")
    steel_door(p, 4.2, out, 1)
    p.box(-6.5, -2.5, out, out + 0.06, 0, 3.0, "MetalSteel")
    for z in range(9):
        p.box(-6.5, -2.5, out + 0.06, out + 0.09, 0.05 + z * 0.33, 0.1 + z * 0.33, "MetalDark")
    p.box(-12, 12, out, out + 9, -0.3, 0.02, "Asphalt")
    p.done()


def wire(p, a, b, z):
    """Coils of razor wire along the top of a wall, from a to b."""
    ax, ay = a
    long = math.dist(a, b)
    n = round(long / 0.5)
    dx, dy = (b[0] - ax) / n, (b[1] - ay) / n
    for i in range(n):
        x, y = ax + dx * i, ay + dy * i
        ring = [(x + dx * k / 6 - dy / 0.5 * 0.3 * math.cos(math.tau * k / 6), y + dy * k / 6 + dx / 0.5 * 0.3 * math.cos(math.tau * k / 6), z + 0.32 + 0.3 * math.sin(math.tau * k / 6)) for k in range(7)]
        for u, v in zip(ring, ring[1:]):
            p.tube(u, v, 0.008, "Chrome", sides=3)


def prison(Part, put):
    """48 by 48 m inside a 7 m wall: a cell house with two floors of cells at the back, and the yard."""
    e, high = 24.0, 7.0
    top = CELL_H + 0.1
    p = Part("JailWall")
    for s in (-1, 1):
        p.box(*sorted((s * e, s * (e + 0.5))), -e - 0.5, e + 0.5, -0.4, high, "Concrete")
        p.box(-e, e, *sorted((s * e, s * (e + 0.5))), -0.4, high, "Concrete")
        for i in range(9):
            y = -e + i * 6
            p.box(*sorted((s * (e + 0.5), s * (e + 0.8))), y - 0.25, y + 0.25, -0.4, high, "Concrete")
            p.box(y - 0.25, y + 0.25, *sorted((s * (e + 0.5), s * (e + 0.8))), -0.4, high, "Concrete")
    c = e + 0.25
    for a, b in (((-c, -c), (c, -c)), ((c, -c), (c, c)), ((c, c), (-c, c)), ((-c, c), (-c, -c))):
        wire(p, a, b, high)
    # The gate, shut, in the +Y wall
    p.box(-3.2, 3.2, e - 0.12, e, 0, 5.0, "JailSteel", 0.01)
    for x in (-1.55, 1.55):
        p.box(x - 1.5, x + 1.5, e - 0.2, e - 0.12, 0.05, 4.85, "MetalSteel", 0.01)
        for z in range(9):
            p.box(x - 1.5, x + 1.5, e - 0.24, e - 0.2, 0.3 + z * 0.52, 0.38 + z * 0.52, "JailSteel")
    p.box(-3.2, 3.2, e + 0.5, e + 0.6, 0, 5.0, "MetalSteel", 0.01)
    p.box(-4, 4, e + 0.6, e + 40, -0.3, 0.02, "Asphalt")
    p.done()

    p = Part("JailTower")  # stands on a corner of the wall. The way up is outside, out of reach
    p.box(-1.5, 1.5, -1.5, 1.5, -0.4, 8.2, "Concrete")
    p.box(-2.2, 2.2, -2.2, 2.2, 8.2, 8.45, "Concrete")
    for s in (-1, 1):
        for box in ((-1.7, 1.7, *sorted((s * 1.62, s * 1.7))), (*sorted((s * 1.62, s * 1.7)), -1.7, 1.7)):
            p.box(*box, 8.45, 9.4, "MetalSteel")
        for box in ((-1.65, 1.65, *sorted((s * 1.65, s * 1.67))), (*sorted((s * 1.65, s * 1.67)), -1.65, 1.65)):
            p.box(*box, 9.4, 10.7, "PaneDark")
        for t in (-1, 1):
            p.box(s * 1.66 - 0.07, s * 1.66 + 0.07, t * 1.66 - 0.07, t * 1.66 + 0.07, 8.45, 10.8, "MetalSteel")
        for box in ((-2.2, 2.2, s * 2.17 - 0.02, s * 2.17 + 0.02), (s * 2.17 - 0.02, s * 2.17 + 0.02, -2.2, 2.2)):
            p.box(*box, 9.35, 9.4, "MetalDark")
    p.box(-2.3, 2.3, -2.3, 2.3, 10.8, 11.0, "MetalDark")
    p.tube((0, 0, 11.0), (0, 0, 11.5), 0.06, "MetalDark", sides=10)
    p.tube((0, 0, 11.5), (0, 0, 11.85), 0.25, "NightLamp", 0.3, 18)
    p.done()
    for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        put("JailTower", x * (e + 0.6), y * (e + 0.6), 0, 0)

    # ---------- cell house ----------
    p = Part("JailCellhouse")
    x0, x1, y0, y1, roof = -e + 0.42, e - 0.42, -e + 0.42, -7.0, 6.6
    shell(p, x0, x1, y0, y1, roof, "BrickRed", 0.4, [(-9.2, -7.2, 2.6), (7.2, 9.2, 2.6)])
    front, n = y0 + CELL_D, 17
    half = n * CELL_W / 2
    for tier in (0, 1):
        z = FLOOR + tier * top
        for i in range(n):
            put("JailCell", -half + CELL_W * (i + 0.5), front, 0, z)
    for s in (-1, 1):
        p.box(*sorted((s * half, s * x1)), y0, front, 0, roof, "JailBlockwork")
    p.box(-half, half, y0, front, FLOOR + 2 * top + 0.01, roof, "JailBlockwork")
    walk = front + 1.5  # the walkway in front of the upper cells
    z = FLOOR + top
    p.box(x0, x1, front, walk, z - 0.18, z + 0.02, "Concrete")
    stairs = x1 - 1.3
    for x in [x0 + 0.1 + k * 2.28 for k in range(21)]:
        if x < stairs - 0.2:
            p.box(x - 0.025, x + 0.025, walk - 0.08, walk - 0.03, z, z + 1.05, "JailSteel")
            if round((x - x0) / 2.28) % 3 == 0:
                p.box(x - 0.06, x + 0.06, walk - 0.2, walk - 0.08, FLOOR, z - 0.18, "JailSteel")
    for q in (0.4, 0.72, 1.02):
        p.box(x0, stairs, walk - 0.075, walk - 0.035, z + q, z + q + 0.04, "JailSteel")
    steps, run = 16, 0.27
    for k in range(steps):  # down along the right-hand wall
        t = z + 0.02 - (k + 1) * (z - FLOOR + 0.02) / (steps + 1)
        p.box(stairs, x1, walk + k * run, walk + (k + 1) * run + 0.03, t - 0.05, t, "MetalSteel")
        p.box(stairs, x1, walk + (k + 1) * run, walk + (k + 1) * run + 0.02, max(FLOOR, t - 0.18), t, "JailSteel")
    foot = walk + steps * run
    quad(p, [(stairs, walk, z - 0.02), (stairs, foot, FLOOR), (stairs, foot, FLOOR + 0.25), (stairs, walk, z + 0.23)], "JailSteel", 0.05)
    for a, b in ((walk, walk + steps * run * 0.5), (walk + steps * run * 0.5, foot)):
        za, zb = (z + 1.0 - (q - walk) / (foot - walk) * (z - FLOOR) for q in (a, b))
        p.tube((stairs, a, za), (stairs, b, zb), 0.025, "JailSteel", sides=8)
        p.tube((stairs, b, zb - 0.95), (stairs, b, zb), 0.02, "JailSteel", sides=8)
    for x in (-18.0, -14.5, -11.0, -3.4, 0.0, 3.4, 11.0, 14.5, 18.0):
        put("JailTable", x, -12.4 if abs(x) > 5 else -13.2, 0, FLOOR)
    for i in range(5):
        phone(p, -5.4 + i * 0.9, y1, -1)
    # Officers' desk on a platform between the two doors to the yard
    p.box(1.0, 5.4, y1 - 2.6, y1, 0, 0.3, "Concrete", 0.01)
    p.box(1.0, 5.4, y1 - 2.6, y1 - 2.0, 0.3, 1.35, "JailSteel", 0.01)
    p.box(0.95, 5.45, y1 - 2.65, y1 - 1.95, 1.35, 1.4, "MetalSteel", 0.01)
    p.box(1.2, 3.0, y1 - 0.12, y1, 1.6, 2.5, "PaintBlack", 0.01)
    p.box(1.24, 2.96, y1 - 0.125, y1 - 0.12, 1.64, 2.46, "Screen")
    for x in (-8.2, 8.2):  # doors to the yard, standing open
        for s in (-1, 1):
            p.box(*sorted((x + s * 1.0, x + s * 1.06)), y1 + 0.4, y1 + 1.4, 0.05, 2.5, "MetalSteel", 0.01)
        p.box(x - 1.2, x + 1.2, y1 + 0.4, y1 + 1.6, 2.62, 2.75, "Concrete")
        p.box(x - 1.2, x + 1.2, y1, y1 + 1.6, -0.3, 0.02, "Concrete")
    for i in range(9):  # high windows on the yard side
        x = -20 + i * 5
        for y, s in ((y1 + 0.4, 1), (y1, -1)):
            p.box(x - 1.1, x + 1.1, *sorted((y, y + s * 0.03)), 4.2, 5.8, "NightLate" if s > 0 else "Shade")
            for k in range(9):
                p.box(x - 1.1 + k * 0.27, x - 1.06 + k * 0.27, *sorted((y + s * 0.03, y + s * 0.06)), 4.2, 5.8, "JailSteel")
    for x in (-19, -11.5, -4, 4, 11.5, 19):
        for y in (-12.0, -16.6 + 1.0):
            put("ShopTube", x, y, 0, roof)
    p.done()

    # ---------- yard ----------
    p = Part("JailYard")
    p.box(-e, e, -6.6, e, -0.3, 0.005, "Grass")
    p.box(-e, e, -6.6, -4.4, -0.3, 0.015, "Concrete")
    p.box(-3.0, 3.0, -4.4, e, -0.3, 0.012, "Concrete")
    p.box(-21.5, -7.5, 1.0, 21.0, -0.3, 0.02, "Asphalt")  # basketball
    for x0, x1, y0, y1 in ((-21.2, -7.8, 1.3, 1.36), (-21.2, -7.8, 20.64, 20.7), (-21.2, -21.14, 1.3, 20.7), (-7.86, -7.8, 1.3, 20.7), (-21.2, -7.8, 10.97, 11.03),
                           (-16.4, -16.34, 1.3, 7.0), (-12.66, -12.6, 1.3, 7.0), (-16.4, -12.6, 6.94, 7.0), (-16.4, -16.34, 15.0, 20.7), (-12.66, -12.6, 15.0, 20.7), (-16.4, -12.6, 15.0, 15.06)):
        p.box(x0, x1, y0, y1, 0.02, 0.024, "RoadPaint")
    for y, s in ((0.6, 1), (21.4, -1)):
        p.tube((-14.5, y, 0), (-14.5, y, 3.0), 0.07, "MetalSteel", sides=12)
        p.tube((-14.5, y, 3.0), (-14.5, y + s * 1.1, 3.35), 0.05, "MetalSteel", sides=10)
        p.box(-15.4, -13.6, *sorted((y + s * 1.1, y + s * 1.14)), 2.9, 3.95, "MetalWhite", 0.006)
        rim = [(-14.5 + 0.23 * math.cos(math.tau * k / 14), y + s * 1.4 + 0.23 * math.sin(math.tau * k / 14), 3.05) for k in range(15)]
        for a, b in zip(rim, rim[1:]):
            p.tube(a, b, 0.012, "JailOrange", sides=6)
    p.box(8.0, 21.0, -3.6, 4.4, -0.3, 0.02, "Asphalt")  # weights
    for k in range(4):  # bleachers
        p.box(10.0, 21.0, 18.0 + k * 0.7, 18.35 + k * 0.7, 0.36 + k * 0.38, 0.42 + k * 0.38, "MetalSteel", 0.008)
        for x in (10.4, 15.5, 20.6):
            p.box(x - 0.04, x + 0.04, 18.05 + k * 0.7, 18.3 + k * 0.7, 0, 0.36 + k * 0.38, "MetalDark")
    p.box(-5.4, -4.4, 21.5, 23.5, 0, 2.3, "MetalSteel", 0.02)  # shed
    p.done()
    for x in (9.8, 13.0, 16.2, 19.4):
        put("ShopBenchPress", x, 1.6, 0, 0.02)
    for x in (11.0, 14.6):
        put("ShopDumbbells", x, -2.8, 0, 0.02)
    for x, y in ((8.0, 9.0), (12.0, 9.8), (16.0, 9.0), (8.6, 13.6), (13.2, 14.2)):
        put("JailTable", x, y, 20, 0.005)
    for x, y in ((-22.6, -3.6), (22.6, 7.0), (-5.6, 22.6), (22.6, 22.6), (-22.6, 22.6)):
        put("LotLight", x, y, 45, 0)


def build(Part, put):
    cell(Part)
    table(Part)
    for name, make, (x0, y0) in (("jail", jail, JAIL), ("prison", prison, PRISON)):
        make(Part, lambda mesh, x, y, yaw=0, z=0.0: put(mesh, x0 + x, y0 + y, z + LIFT, yaw))
        for mesh in {"jail": ("JailCounty",), "prison": ("JailWall", "JailCellhouse", "JailYard")}[name]:
            put(mesh, x0, y0, LIFT)
