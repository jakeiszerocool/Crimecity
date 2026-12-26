"""The biggest stores on US 45 and Highway 64, and the bowling alley, hand-built on their mapped outlines.

The outlines and main colors are real; the fronts are made up, and the sign boards are blank. Walls are drawn at y = 0 facing +Y, then moved into place, as in antigo_works.py.
"""
import math

from mathutils import Vector

import antigo_civic as civic
import antigo_works as works
from antigo import profile, quad

WHERE = {"barn": (1351, 2226), "yard": (827, 2568), "plaza": (582, 2279), "foods": (498, 2610), "outfitter": (539, 2898), "den": (1381, 2093), "lanes": (535, 1283)}


def claims(g):
    c = g.centroid
    for name, at in WHERE.items():
        if math.dist((c.x, c.y), at) < 6:
            clean = g.buffer(6, join_style="mitre").buffer(-12, join_style="mitre").buffer(6, join_style="mitre").simplify(2.5)  # drops the notches too small to matter
            clean = max(getattr(clean, "geoms", [clean]), key=lambda q: q.area)
            q = [(x - at[0], y - at[1]) for x, y in clean.exterior.coords[:-1]]
            works.WHERE[name], works.OUTLINE[name] = at, q if clean.exterior.is_ccw else q[::-1]
            return True
    return False


# ---------- pieces ----------
def big_walls(w, h, wall, base, band, front):
    """Store walls with piers and a stripe. The front stays clear for doors and signs."""
    p, pts = w.p, w.pts
    face = works.facing(pts, front)[0]
    with p.moved(*face[1:]):
        keep_clear(w, -face[0] / 2, face[0] / 2, 0, 9)

    def each(L):
        n = max(1, round(L / 9))
        for i in range(n + 1):
            x = -L / 2 + L * i / n
            p.box(max(-L / 2, x - 0.45), min(L / 2, x + 0.45), 0, 0.2, 0, h - 0.5, wall)
    works.shell(p, pts, h, wall, base, 1.2, ((h - 1.7, h - 1.2, band),), "PaintWhite", each=each)
    return face


def vestibule(p, x, w, h, mat, words=None, band="PaintNavy", ink="PaintWhite", size=1.6, top="flat"):
    """A projecting entrance with sliding doors."""
    p.box(x - w / 2, x + w / 2, 0, 3.2, 0, h, mat)
    if top == "gable":
        profile(p, [(x - w / 2 - 0.6, h), (x + w / 2 + 0.6, h), (x, h + w * 0.26)], 0, 3.4, mat)
        for s in (-1, 1):
            quad(p, [(x + s * (w / 2 + 1.0), 4.0, h - 0.1), (x, 4.0, h + w * 0.26 + 0.15), (x, -3.0, h + w * 0.26 + 0.15), (x + s * (w / 2 + 1.0), -3.0, h - 0.1)][::s], "MetalGreen", 0.2)
    else:
        p.box(x - w / 2 - 0.15, x + w / 2 + 0.15, -0.3, 3.35, h, h + 0.3, "PaintWhite")
    with p.moved(x, 3.2):
        civic.glazing(p, -w * 0.36, w * 0.36, 0.05, 3.5, 1.5, bars=(2.6,))
        n = max(2, 2 * int(w * 0.36 // 2))
        civic.doors(p, 0, n)
        p.box(-w * 0.42, w * 0.42, 0, 2.2, 3.7, 4.05, "PaintWhite")
        p.box(-w * 0.42 - 0.02, w * 0.42 + 0.02, 0, 2.22, 3.8, 3.95, band)
        if words:
            p.box(-w / 2 + 0.3, w / 2 - 0.3, 0, 0.08, 4.4, min(h - 0.3, 6.6), band)
            p.text(words, 0, 0.1, 5.5, min(size, 1.9 * w / len(words)), ink, 0.08)
        for s in (-1, 1):
            p.box(s * w * 0.42 - 0.5, s * w * 0.42 + 0.5, 0.3, 1.0, 0, 0.9, "Concrete")
            p.tube((s * w * 0.2, 4.0, 0), (s * w * 0.2, 4.0, 1.05), 0.11, "PaintGold", sides=10)


def keep_clear(w, x0, x1, y0, y1):
    """No parked cars or trees on this patch, measured from wherever the drawing is now."""
    a, b = w.p.at @ Vector(((x0 + x1) / 2, (y0 + y1) / 2, 0)), w.p.at.to_euler().z
    civic.clear(w.x + a.x, w.y + a.y, math.degrees(b), (x0 - x1) / 2, (x1 - x0) / 2, (y0 - y1) / 2, (y1 - y0) / 2)


def carts(w, x, y, turn=0, n=7):
    """A cart corral in the parking lot with a few carts in it."""
    p = w.p
    keep_clear(w, x - 1.8, x + 1.8, y - 3.6, y + 3.6)
    with p.moved(x, y, turn):
        for s in (-0.95, 0.95):
            for z in (0.45, 0.95):
                p.tube((s, -3, z), (s, 3, z), 0.03, "MetalSteel", sides=6)
            for b in (-3, 0, 3):
                p.tube((s, b, 0), (s, b, 0.98 if b < 3 else 2.3), 0.035, "MetalSteel", sides=6)
        p.box(-0.95, 0.95, 2.97, 3.03, 1.75, 2.3, "PaintBlue")
        for i in range(n):
            b = -2.4 + i * 0.33
            quad(p, [(-0.27, b - 0.4, 0.55), (0.27, b - 0.4, 0.55), (0.29, b + 0.45, 0.62), (-0.29, b + 0.45, 0.62)], "MetalSteel", 0.02)
            for s in (-0.28, 0.28):
                p.box(s - 0.01, s + 0.01, b - 0.4, b + 0.45, 0.58, 1.0, "MetalSteel")
                p.tube((s, b - 0.3, 0.08), (s, b - 0.3, 0.6), 0.015, "MetalSteel", sides=5)
            p.tube((-0.29, b - 0.5, 1.02), (0.29, b - 0.5, 1.02), 0.02, "PaintRed", sides=6)


def garden(p, x0, x1, reach, glass=True):
    """A fenced garden yard along the wall, with a greenhouse, benches of plants and bags of soil."""
    for i in range(round((x1 - x0) / 3) + 1):
        a = x0 + (x1 - x0) * i / round((x1 - x0) / 3)
        p.tube((a, reach, 0), (a, reach, 3.2), 0.06, "PaintBlack", sides=6)
    for a in (x0, x1):
        for i in range(1, int(reach // 3) + 1):
            p.tube((a, i * 3 - 1, 0), (a, i * 3 - 1, 3.2), 0.06, "PaintBlack", sides=6)
        for z in (0.2, 1.7, 3.15):
            p.box(a - 0.02, a + 0.02, 0, reach, z, z + 0.05, "PaintBlack")
    for z in (0.2, 1.7, 3.15):
        p.box(x0, x1, reach - 0.02, reach + 0.02, z, z + 0.05, "PaintBlack")
    for i in range(int((x1 - x0) / 0.3)):
        p.box(x0 + i * 0.3, x0 + i * 0.3 + 0.02, reach - 0.01, reach + 0.01, 0.2, 3.15, "PaintBlack")
    m = (x0 + x1) / 2
    if glass:
        for s in (-1, 1):
            quad(p, [(m + s * 5.5, reach * 0.8, 3.0), (m, reach * 0.8, 4.9), (m, 0, 4.9), (m + s * 5.5, 0, 3.0)][::s], "PaneDark", 0.06)
            for i in range(5):
                b = reach * 0.8 * i / 4
                quad(p, [(m + s * 5.5, b + 0.05, 3.05), (m, b + 0.05, 4.95), (m, b - 0.05, 4.95), (m + s * 5.5, b - 0.05, 3.05)][::s], "PaintWhite", 0.06)
                p.box(m + s * 5.5 - 0.06, m + s * 5.5 + 0.06, b - 0.06, b + 0.06, 0, 3.0, "PaintWhite")
    for i in range(int((x1 - x0 - 3) // 3)):
        a = x0 + 2.5 + i * 3
        for b in (reach * 0.3, reach * 0.65):
            p.box(a - 1.1, a + 1.1, b - 0.6, b + 0.6, 0.55, 0.62, "Wood")
            for k in (-0.8, 0.8):
                p.box(a + k - 0.05, a + k + 0.05, b - 0.5, b + 0.5, 0, 0.55, "PoleWood")
            for k in range(3):
                p.ball((a - 0.7 + k * 0.7, b, 0.85), 0.34, ("PaintGreen", "MetalGreen", "PaintRed", "PaintGold")[(i + k) % 4], 0.8, 0.3, 1)


def back_doors(w, way, n, parked):
    """Docks and a compactor behind the store, if trucks fit there."""
    L, x, y, turn = works.facing(w.pts, way)[0]
    w.docks(way, [-L / 4 + i * 4.8 for i in range(n)], parked)
    with w.p.moved(x, y, turn):
        w.p.box(L / 4, L / 4 + 2.6, 0.3, 6.5, 0, 2.4, "MetalGreen")
        works.entry(w.p, L / 4 - 3)


def roof_grid(p, pts, z, step=22):
    """Air handlers spaced over the roof, kept in from the edges."""
    g = works.Polygon(pts).buffer(-7)
    x0, y0, x1, y1 = g.bounds
    spots = [(x0 + step * (i + 0.5), y0 + step * (j + 0.5)) for i in range(int((x1 - x0) // step)) for j in range(int((y1 - y0) // step))]
    works.roof_kit(p, [q for q in spots if g.contains(civic.Point(q))], z)


# ---------- the stores ----------
def barn(Site, put):
    w = works.Yard(Site, put, "barn")
    p, h = w.p, 8.2
    L, x, y, turn = big_walls(w, h, "PaleCream", "StoneTan", "PaintGreen", "N")
    with p.moved(x, y, turn):
        for a, words in ((-L * 0.24, "GROCERY"), (L * 0.24, "HOME")):
            vestibule(p, a, 17, 9.4, "StoneTan", words, "PaintGreen", top="gable")
        p.box(-15, 15, 0, 0.7, 0, 10.6, "PaintGreen")
        p.box(-15.3, 15.3, -0.3, 0.9, 10.6, 11.0, "PaintGold")
        p.text("VALUE BARN", 0, 0.72, 7.6, 3.6, "PaintWhite", 0.15)
        p.text("GROCERIES  CLOTHES  TOYS  TIRES", 0, 0.72, 5.0, 1.0, "PaintWhite", 0.06)
        for a in (-9, -3, 3, 9):  # stacked carts and pop machines under the sign
            p.box(a - 1.0, a + 1.0, 0.7, 1.6, 0, 1.95, ("PaintBlue", "PaintRed", "PaintGreen", "PaintWhite")[int(a + 9) // 6])
        for a in (-L * 0.24, 0, L * 0.24):
            for b in (26, 48):
                carts(w, a, b)
    L, x, y, turn = works.facing(w.pts, "E")[0]
    with p.moved(x, y, turn):
        garden(p, -14, 14, 13)
    L, x, y, turn = works.facing(w.pts, "S")[0]
    back_doors(w, "S", 6, "t st t")
    roof_grid(p, w.pts, h - 0.6)
    w.done()


def yard(Site, put):
    w = works.Yard(Site, put, "yard")
    p, h = w.p, 9.0
    L, x, y, turn = big_walls(w, h, "PaleTaupe", "Concrete", "PaintBlue", "W")
    with p.moved(x, y, turn):
        vestibule(p, 0, 20, 11.0, "PaintBlue", None, "PaintGold")
        p.text("BUILDER'S YARD", 0, 3.3, 7.8, 2.4, "PaintGold", 0.12)
        for s, words in ((-1, "LUMBER"), (1, "PAINT & TOOLS")):
            if L > 44:
                p.text(words, s * L * 0.33, 0.24, 5.6, 1.3, "PaintNavy", 0.06)
                works.roll(p, s * L * 0.33, 4.4, 4.2)
        for i in range(6):  # sheds and grills for sale out front
            a = -L / 2 + 4 + i * 2.6
            if abs(a) > 11:
                p.box(a - 0.9, a + 0.9, 1.0, 2.6, 0, 1.0 + 0.25 * (i % 3), ("Wood", "PaintGreen", "MetalSteel")[i % 3])
        for a in (-12, 12):
            for b in (24, 46):
                carts(w, a, b)
    back_doors(w, "E", 4, "ts t")
    roof_grid(p, w.pts, h - 0.6)
    w.done()


def plaza(Site, put):
    """A long shopping center: an anchor store and a row of shops under a covered walk."""
    w = works.Yard(Site, put, "plaza")
    p, h = w.p, 6.4
    L, x, y, turn = big_walls(w, h, "StuccoCream", "StoneTan", "PaintGreen", "N")
    names = ("LUCKY DOLLAR BIN", "GOLDEN WOK II", "PINE LAKE CINEMA", "TOP KNOT SALON", "GAME ATTIC", "FANCY FEET SHOES", "SUDS & SPIN", "NORTHERN VISION", "THE PET STOP", "CRAFT CORNER")
    colors = ("PaintNavy", "PaintRed", "PaintMaroon", "PaintGreen", "PaintBlue", "PaintBrown")
    with p.moved(x, y, turn):
        n = max(3, int(L // 14))
        big = n // 2
        for i in range(n):
            a, wide = -L / 2 + L * (i + 0.5) / n, L / n
            if i == big:
                p.box(a - wide / 2, a + wide / 2, 0, 3.6, 0, 10.5, "StoneTan")
                p.box(a - wide / 2 - 0.2, a + wide / 2 + 0.2, -0.3, 3.8, 10.5, 10.9, "PaintGreen")
                with p.moved(a, 3.6):
                    civic.glazing(p, -wide * 0.38, wide * 0.38, 0.05, 4.0, 1.5, bars=(2.6,))
                    civic.doors(p, 0, 4)
                    p.text("DISCOUNT DEN", 0, 0.03, 7.9, 1.9 * wide / 14, "PaintRed", 0.1)
                    p.text("LAKE COUNTRY PLAZA", 0, 0.03, 5.8, 0.85 * wide / 14, "PaintGreen", 0.05)
                continue
            civic.glazing(p, a - wide / 2 + 0.7, a + wide / 2 - 0.7, 0.4, 2.9, 1.7)
            civic.doors(p, a, 2)
            p.box(a - wide / 2 + 0.4, a + wide / 2 - 0.4, 3.55, 3.68, 3.35, 4.75, colors[i % len(colors)])
            p.text(names[i % len(names)], a, 3.7, 4.05, min(1.0, 1.75 * wide / len(names[i % len(names)])), "PaintWhite", 0.05)
            p.box(a - wide / 2, a + wide / 2, 0, 3.6, 3.2, 3.38, "PaintWhite")
            p.box(a - wide / 2, a + wide / 2, 0, 3.6, 0, 0.12, "Concrete")
            quad(p, [(a - wide / 2, 0, 5.7), (a - wide / 2, 3.7, 4.75), (a + wide / 2, 3.7, 4.75), (a + wide / 2, 0, 5.7)], "MetalGreen", 0.1)
            for s in (-1, 1):
                b = a + s * (wide / 2 - 0.3)
                p.box(b - 0.2, b + 0.2, 3.1, 3.5, 0, 3.2, "StoneTan")
        for a in (-L * 0.3, 0, L * 0.3):
            carts(w, a, 28)
    roof_grid(p, w.pts, h - 0.6)
    w.done()


def foods(Site, put):
    w = works.Yard(Site, put, "foods")
    p, h = w.p, 7.6
    L, x, y, turn = big_walls(w, h, "PaleTan", "StoneTan", "PaintRed", "S")
    with p.moved(x, y, turn):
        vestibule(p, 0, min(18, L * 0.4), 9.8, "BrickBrown", None, "PaintRed", top="gable")
        p.text("NORTH FORK FOODS", 0, 3.3, 7.6, min(1.7, L * 0.045), "PaintWhite", 0.1)
        for s, words in ((-1, "BAKERY  DELI"), (1, "PHARMACY")):
            if L > 40:
                p.text(words, s * L * 0.33, 0.22, 4.6, 0.95, "PaintRed", 0.05)
                civic.glazing(p, s * L * 0.33 - 4.5, s * L * 0.33 + 4.5, 0.9, 3.3, 1.5)
        for i in range(6):  # pumpkins and flowers by the door
            p.box(-L * 0.2 - 8 + i * 1.3, -L * 0.2 - 7 + i * 1.3, 0.5, 1.4, 0, 0.7, "Wood")
            p.ball((-L * 0.2 - 7.5 + i * 1.3, 0.95, 0.85), 0.42, ("RoofOrange", "PaintGold", "PaintRed")[i % 3], 0.6, 0.2, 1)
        for a in (-14, 14):
            for b in (24, 44):
                carts(w, a, b)
    roof_grid(p, w.pts, h - 0.6)
    w.done()


def outfitter(Site, put):
    """Hunting and fishing: a store dressed as a log lodge."""
    w = works.Yard(Site, put, "outfitter")
    p, h = w.p, 7.4
    L, x, y, turn = big_walls(w, h, "SidingTan", "StoneGrey", "PaintBrown", "W")
    with p.moved(x, y, turn):
        for z in range(int((h - 1.4) / 0.45)):  # logs
            p.tube((-L / 2 + 0.2, 0.05, 1.45 + z * 0.45), (L / 2 - 0.2, 0.05, 1.45 + z * 0.45), 0.235, "PoleWood", sides=8)
        p.box(-9, 9, 0, 5, 0, 1.1, "StoneGrey")
        p.box(-8.8, 8.8, 0, 4.4, 1.1, 7.6, "PaneDark")
        for a in (-8.6, -4.4, 4.4, 8.6):
            p.tube((a, 6.4, 0), (a, 6.4, 7.8 + (8.6 - abs(a)) * 0.45), 0.34, "PoleWood", sides=12)
            p.box(a - 0.7, a + 0.7, 5.7, 7.1, 0, 1.3, "StoneGrey")
        profile(p, [(-9.6, 7.6), (9.6, 7.6), (0, 11.9)], 0, 4.5, "SidingTan")
        for s in (-1, 1):
            quad(p, [(s * 10.6, 7.6, 7.3), (0, 7.6, 12.2), (0, -6, 12.2), (s * 10.6, -6, 7.3)][::s], "MetalGreen", 0.25)
        with p.moved(0, 5.0):
            civic.glazing(p, -4, 4, 0.05, 3.4, 1.3, bars=(2.6,), frame="PaintBrown")
            civic.doors(p, 0, 4, frame="PaintBrown")
            p.box(-8.8, 8.8, 1.8, 2.0, 5.7, 7.5, "PaintBrown")  # hung across the porch posts
            p.text("THE OUTFITTER", 0, 2.02, 6.6, 1.7, "PaintGold", 0.08)
        for s in (-1, 1):
            for a, t in ((L * 0.3, "BAIT & TACKLE" if s < 0 else "BOATS"),):
                p.box(s * a - 4.2, s * a + 4.2, 0.28, 0.4, 4.9, 6.1, "PaintBrown")
                p.text(t, s * a, 0.42, 5.5, 0.9, "PaintGold", 0.04)
        for i in range(4):  # canoes on a rack
            z = 0.5 + i * 0.75
            b = -L / 2 + 6
            p.tube((b - 2.4, 1.3, z), (b, 1.3, z), 0.08, ("PaintRed", "PaintGreen", "PaintGold", "PaintBlue")[i], 0.34, 10)
            p.tube((b, 1.3, z), (b + 2.4, 1.3, z), 0.34, ("PaintRed", "PaintGreen", "PaintGold", "PaintBlue")[i], 0.08, 10)
        for a in (-1.5, 1.5):
            p.box(-L / 2 + 6 + a - 0.05, -L / 2 + 6 + a + 0.05, 0.9, 1.7, 0, 3.2, "PoleWood")
    roof_grid(p, w.pts, h - 0.6)
    w.done()


def den(Site, put):
    w = works.Yard(Site, put, "den")
    p, h = w.p, 6.6
    L, x, y, turn = big_walls(w, h, "BrickPale", "StoneGrey", "PaintBlue", "E")  # the other long side backs onto the Value Barn docks
    with p.moved(x, y, turn):
        for i, (words, c) in enumerate((("SOFA CITY", "PaintBlue"), ("NORTHWOODS GYM", "PaintGreen"))):
            wide = L / 2
            a = -L / 2 + wide * (i + 0.5)
            p.box(a - 7, a + 7, 0, 0.8, 0, 8.2, "PaintWhite")
            p.box(a - 6.8, a + 6.8, 0.8, 0.88, 4.6, 7.6, c)
            p.text(words, a, 0.9, 6.1, min(1.7, 24 / len(words)), "PaintWhite", 0.08)
            with p.moved(a, 0.8):
                civic.glazing(p, -6, 6, 0.4, 3.6, 1.5, bars=(2.6,))
                civic.doors(p, 0, 2)
                p.box(-6.6, 6.6, 0, 2.0, 3.9, 4.2, "PaintWhite")
            for s in (-1, 1):
                p.box(a + s * 8.4 - 0.5, a + s * 8.4 + 0.5, 0.2, 0.9, 0, 0.8, "Concrete")
    roof_grid(p, w.pts, h - 0.6)
    w.done()


def lanes(Site, put):
    """A bowling alley with a giant pin."""
    w = works.Yard(Site, put, "lanes")
    p, h = w.p, 6.2
    L, x, y, turn = big_walls(w, h, "PaleTaupe", "StoneGrey", "PaintMaroon", "W")
    L, x, y, turn = works.facing(w.pts, "S")[0]
    with p.moved(x, y, turn):
        p.box(-11, 11, 0, 4, 0, 7.6, "PaintMaroon")
        p.box(-11.5, 11.5, -0.3, 6.4, 3.5, 3.95, "PaintWhite")
        for a in (-10.5, 10.5):
            p.tube((a, 6, 0), (a, 6, 3.5), 0.12, "MetalWhite", sides=10)
        with p.moved(0, 4):
            civic.glazing(p, -8, 8, 0.05, 3.2, 1.5, bars=(2.5,))
            civic.doors(p, 0, 4)
            p.text("PINE LAKE LANES", 0, 0.05, 5.8, 1.9, "PaintGold", 0.1)
        # The pin, turned on a lathe
        shape = ((0, 0.62), (0.9, 1.05), (2.6, 1.3), (4.4, 1.0), (5.9, 0.52), (6.9, 0.50), (7.9, 0.72), (8.7, 0.62), (9.2, 0.18))
        for (z0, r0), (z1, r1) in zip(shape, shape[1:]):
            p.tube((14.5, 3, 0.4 + z0), (14.5, 3, 0.4 + z1), r0, "CarWhite", r1, 24)
        for z in (6.2, 6.65):
            p.tube((14.5, 3, 0.4 + z), (14.5, 3, 0.4 + z + 0.22), 0.56, "PaintRed", sides=24)
        p.tube((14.5, 3, 0), (14.5, 3, 0.4), 1.4, "Concrete", sides=20)
        p.ball((17.6, 3.4, 1.3), 1.3, "PaintNavy", detail=3)
    roof_grid(p, w.pts, h - 0.6)
    w.done()


MAKERS = (barn, yard, plaza, foods, outfitter, den, lanes)


def build(Site, put):
    for make in MAKERS:
        make(Site, put)
