"""The insides of the courthouse and the hospital. Outlines follow the real buildings; the rooms are made up.

The courthouse is drawn here, inside and out. The hospital's outside is in antigo_civic.py, which leaves its walls open where people walk in.
Its middle, where the game says the hospital is, lies between the beds of the ward.
"""
import math

from shapely.geometry import Polygon

import antigo_civic as civic
import antigo_jobs
from antigo import profile
from antigo_jobs import Place, chalkboard, counter, egg, lockers, room, shell
from antigo_town import pane, side_windows

COURTHOUSE = (-98.3, 389.2, -90)  # x, y, and which way it faces
HOSPITAL = (1145.0, 180.0, 0.0)
TILT = -19  # the hospital's main block


def materials(textured, plain):
    textured("WardFloor", "Concrete", 1.6, (1.02, 1.10, 1.14))
    plain("WardCurtain", (0.22, 0.42, 0.46), 0.85)
    plain("Sheet", (0.80, 0.84, 0.86), 0.8)
    plain("Scrubs", (0.10, 0.33, 0.34), 0.8)
    plain("WardVinyl", (0.07, 0.16, 0.27), 0.45)
    plain("SurgeryLamp", (0.95, 0.95, 0.9), 0.3, glow=4.0)


# ---------- loose things ----------
def bed(Part):
    p = Part("BlocksBed")  # the head is at y = 0, against a wall. Feet towards +Y
    p.box(-0.42, 0.42, 0.12, 2.12, 0.42, 0.52, "MetalSteel", 0.01)
    p.box(-0.44, 0.44, 0.10, 2.14, 0.52, 0.68, "Sheet", 0.05)
    p.box(-0.46, 0.46, 0.85, 2.15, 0.60, 0.71, "WardCurtain", 0.03)
    p.box(-0.32, 0.32, 0.16, 0.56, 0.68, 0.78, "PaintWhite", 0.05)
    p.box(-0.47, 0.47, 0.04, 0.09, 0.40, 1.10, "PaintCream", 0.02)
    p.box(-0.47, 0.47, 2.16, 2.21, 0.40, 0.95, "PaintCream", 0.02)
    for s in (-1, 1):
        for z in (0.78, 0.92):
            p.tube((s * 0.47, 0.35, z), (s * 0.47, 1.25, z), 0.014, "Chrome", sides=8)
        for y in (0.35, 0.8, 1.25):
            p.tube((s * 0.47, y, 0.45), (s * 0.47, y, 0.92), 0.012, "Chrome", sides=8)
        for y in (0.25, 2.0):
            p.tube((s * 0.36, y, 0.10), (s * 0.36, y, 0.42), 0.025, "MetalSteel", sides=8)
            p.tube((s * 0.36 - 0.025, y, 0.06), (s * 0.36 + 0.025, y, 0.06), 0.06, "Rubber", sides=12)
    p.done()


def drip(Part):
    p = Part("ShopDrip")  # a drip on a stand, with a screen that shows the heart
    for i in range(5):
        a = math.tau * i / 5
        p.tube((0, 0, 0.08), (math.cos(a) * 0.28, math.sin(a) * 0.28, 0.05), 0.014, "Chrome", sides=6)
    p.tube((0, 0, 0.05), (0, 0, 1.95), 0.013, "Chrome", sides=8)
    p.tube((-0.14, 0, 1.93), (0.14, 0, 1.93), 0.009, "Chrome", sides=6)
    p.box(0.08, 0.19, -0.025, 0.025, 1.62, 1.88, "GlassBlue", 0.02)
    p.tube((0.135, 0, 1.62), (0.03, 0.02, 1.0), 0.004, "PaintWhite", sides=5)
    p.box(-0.17, 0.17, -0.10, 0.04, 1.18, 1.44, "PaintWhite", 0.02)
    p.box(-0.14, 0.14, 0.04, 0.045, 1.21, 1.41, "PaintBlack")
    for z, mat in ((1.36, "GlassGreen"), (1.28, "GlassAmber")):
        for i in range(12):
            h = (0, 0, 0.004, 0, -0.008, 0.035, -0.014, 0, 0, 0.007, 0, 0)[i]
            p.box(-0.13 + i * 0.021, -0.112 + i * 0.021, 0.045, 0.047, z + min(0, h), z + max(0, h) + 0.004, mat)
    p.done()


def curtain(Part):
    p = Part("ShopCurtain")  # hangs along Y from y = 0 to 2.4, half drawn
    p.tube((0, 0, 2.2), (0, 2.4, 2.2), 0.014, "Chrome", sides=8)
    p.tube((0, 2.4, 2.2), (0, 2.4, 3.0), 0.01, "Chrome", sides=6)
    for i in range(16):
        y = 0.05 + i * 0.09
        s = 0.035 if i % 2 else -0.035
        p.box(s - 0.022, s + 0.022, y, y + 0.1, 0.38, 2.18, "WardCurtain", 0.012)
    p.done()


def cart(Part):
    p = Part("ShopCart")  # drawers on wheels, front faces +Y
    p.box(-0.36, 0.36, -0.24, 0.24, 0.14, 0.92, "PaintRed", 0.02)
    for i in range(5):
        p.box(-0.32, 0.32, 0.24, 0.25, 0.18 + i * 0.145, 0.305 + i * 0.145, "PaintWhite", 0.006)
        p.box(-0.12, 0.12, 0.25, 0.268, 0.24 + i * 0.145, 0.255 + i * 0.145, "Chrome")
    p.box(-0.38, 0.38, -0.26, 0.26, 0.92, 0.95, "MetalSteel", 0.01)
    p.box(-0.28, 0.02, -0.16, 0.1, 0.95, 1.13, "MetalSteel", 0.02)
    p.box(0.1, 0.3, -0.1, 0.12, 0.95, 1.05, "Cardboard", 0.01)
    for x in (-0.28, 0.28):
        for y in (-0.17, 0.17):
            p.tube((x - 0.02, y, 0.07), (x + 0.02, y, 0.07), 0.07, "Rubber", sides=12)
    p.done()


def pew(p, x, y0, y1):
    """A wooden bench. You sit facing -X."""
    p.box(x - 0.22, x + 0.22, y0, y1, 0.42, 0.47, "Wood", 0.01)
    p.box(x + 0.20, x + 0.25, y0, y1, 0.47, 0.98, "Wood", 0.01)
    for y in (y0, y1 - 0.06, (y0 + y1) / 2):
        p.box(x - 0.22, x + 0.27, y, y + 0.06, 0.03, 0.62, "Wood", 0.01)


def bench(p, x, y, turn, wide=2.2):
    """Against a wall at y = 0. You sit facing +Y."""
    with p.moved(x, y, turn):
        p.box(-wide / 2, wide / 2, 0.06, 0.5, 0.41, 0.46, "Wood", 0.01)
        p.box(-wide / 2, wide / 2, 0.02, 0.07, 0.46, 0.92, "Wood", 0.01)
        for s in (-wide / 2 + 0.15, wide / 2 - 0.21):
            p.box(s, s + 0.06, 0.06, 0.48, 0.03, 0.41, "MetalDark")


def flag(p, x, y, cloth):
    p.tube((x, y, 0.03), (x, y, 0.08), 0.16, "GraniteDark", sides=16)
    p.tube((x, y, 0.08), (x, y, 2.3), 0.016, "Wood", sides=8)
    for i in range(4):
        p.box(x - 0.05, x + 0.05, y + 0.02 + i * 0.07, y + 0.1 + i * 0.07, 0.95 + i * 0.1, 2.22 - i * 0.05, cloth, 0.02)


def shelves(p, x, y, turn, wide, goods, high=2.1, rows=5, seed=0):
    """Shelves with their back at y = 0. goods is a list of materials for what stands on them."""
    with p.moved(x, y, turn):
        for a in (-wide / 2, wide / 2 - 0.04):
            p.box(a, a + 0.04, 0, 0.36, 0.03, high, "Wood" if goods[0] == "PaintMaroon" else "PaintWhite")
        p.box(-wide / 2, wide / 2, 0, 0.02, 0.03, high, "Wood" if goods[0] == "PaintMaroon" else "PaintWhite")
        for i in range(rows + 1):
            z = 0.1 + i * (high - 0.13) / rows
            p.box(-wide / 2, wide / 2, 0, 0.36, z, z + 0.03, "Wood" if goods[0] == "PaintMaroon" else "PaintWhite")
            if i == rows:
                break
            a, n = -wide / 2 + 0.07, seed + i * 7
            while a < wide / 2 - 0.2:
                n += 1
                w = (0.07, 0.12, 0.05, 0.16, 0.09)[n % 5] if goods[0] != "PaintMaroon" else (0.22, 0.30, 0.17, 0.26)[n % 4]
                h = (0.16, 0.22, 0.12, 0.26, 0.19)[(n * 3) % 5]
                p.box(a, a + w, 0.05, 0.28, z + 0.03, z + 0.03 + h, goods[n % len(goods)], 0.004)
                a += w + (0.03 if n % 4 else 0.12)


# ---------- the courthouse ----------
def courthouse(Site, put):
    """Red brick on the square. Front faces +Y. The main floor is up the steps, at 1.6 m; the floors above it are closed."""
    w = Place(Site, put, "Courthouse", COURTHOUSE)
    p, up, top = w.p, 1.6, 5.7
    p.box(-14, 14, -10, 10, 0, up, "StoneTan")
    p.box(-4.5, 4.5, 10, 12, 0, up, "StoneTan")
    p.box(-14, 14, -10, 10, top, 12.5, "BrickRed")
    p.box(-4.5, 4.5, 10, 12, top, 13.2, "BrickRed")
    p.box(-14.4, 14.4, -10.4, 10.4, 12.5, 13.1, "StuccoLime")
    p.box(-4.9, 4.9, 9, 12.4, 13.2, 13.7, "StuccoLime")
    profile(p, [(-4.9, 13.7), (4.9, 13.7), (0, 16)], 9, 12.4, "BrickRed")
    p.box(-13.5, 13.5, -9.5, 9.5, 13.1, 13.2, "Lot")
    for z, h in ((6.0, 2.3), (9.4, 1.9)):
        for a in (-12, -9.5, -7, 7, 9.5, 12):
            pane(p, a, z, 1.2, h, 10)
        for a in (-12, -8, -4, 0, 4, 8, 12):
            pane(p, a, z, 1.2, h, -10.07)
        side_windows(p, -14, 14, (-7, -3.5, 0, 3.5, 7), z, 1.2, h)
        for a in (-2.6, 0, 2.6):
            pane(p, a, z, 1.3, h, 12)
    for i in range(8):
        p.box(-3.4, 3.4, 12 + i * 0.35, 12.35 + i * 0.35, 0, up - (i + 1) * 0.19, "Concrete")
    for s in (-1, 1):  # a rail on each side of the steps
        for a, z in ((12.2, up), (14.6, 0.25)):
            p.tube((s * 3.2, a, z - 0.3), (s * 3.2, a, z + 0.9), 0.025, "PaintBlack", sides=8)
        p.tube((s * 3.2, 12.2, up + 0.9), (s * 3.2, 14.6, 1.15), 0.025, "PaintBlack", sides=8)
    p.box(-2.6, 2.6, 2.4, 7.6, 13.2, 22.0, "BrickRed")
    p.box(-2.9, 2.9, 2.1, 7.9, 22.0, 22.5, "StuccoLime")
    p.tube((0, 5, 22.5), (0, 5, 28.5), 3.9, "RoofDark", 0.1, 4)
    p.tube((0, 7.6, 19.6), (0, 7.7, 19.6), 1.2, "PaintWhite", sides=28)
    p.box(-0.05, 0.05, 7.7, 7.74, 19.6, 20.5, "PaintBlack")
    p.box(0, 0.6, 7.7, 7.74, 19.55, 19.65, "PaintBlack")

    outs = [(a, b, 1.2, 1.0, 3.1, "glass") for a, b in [(a, 10) for a in (-12, -9.5, -7, 7, 9.5, 12)] + [(a, -10) for a in (-12, -8.4, -4, 0, 4, 8, 12)] + [(s * 14, b) for s in (-1, 1) for b in (-7, -3.5, 0, 6)]]
    outs += [(0, 12, 2.4, 0.0, 2.6, "door"), (0, 12, 2.4, 2.75, 3.6, "glass")]
    ins = [(0, 9.7, 6.0, 0.0, 3.0, "open"), (12.4, 3.1, 1.8, 0.0, 2.4, "door"), (-6.3, -7.6, 1.1, 0.0, 2.2, "door"), (-6.3, 2.1, 1.1, 0.0, 2.2, "door"), (-9.0, 3.1, 1.1, 0.0, 2.2, "door")]
    g = Polygon([(-14, -10), (14, -10), (14, 10), (4.5, 10), (4.5, 12), (-4.5, 12), (-4.5, 10), (-14, 10)])
    with p.moved(0, 0, 0, up):
        shell(p, g, top - up, "BrickRed", "StoneTan", outs, None, (), "StuccoLime", frame="PaintWhite")
        for s in (-1, 1):
            p.box(*sorted((s * 1.2, s * 1.55)), 12, 12.12, 0, 3.75, "StoneTan")
        p.box(-1.7, 1.7, 12, 12.16, 3.65, 3.95, "StoneTan")
        cream, h = "DrywallCream", 3.4
        room(w, -4.1, 4.1, 9.8, 11.6, 3.7, cream, "Lino", "DrywallWhite", outs + ins, None, (1, 1))
        room(w, -13.6, 13.6, 3.2, 9.6, h, cream, "Lino", "DrywallWhite", outs + ins, "Wood", (5, 2))         # lobby and clerk of court
        room(w, -6.2, 13.6, -9.6, 3.0, h, cream, "CarpetGrey", "DrywallWhite", outs + ins, "Wood", (4, 3))   # courtroom
        room(w, -13.6, -6.4, -9.6, -4.2, h, cream, "CarpetGrey", "DrywallWhite", outs + ins, "Wood", (2, 1))  # judge
        room(w, -13.6, -6.4, -4.0, 3.0, h, "JailBlockwork", "JailFloor", "DrywallWhite", outs[:-2] + ins, "JailStripe", (2, 2))  # holding

        # Lobby: a metal detector, the clerk behind glass, benches, a lift that is out of order
        for s in (-1, 1):
            p.box(s * 0.55 - 0.09, s * 0.55 + 0.09, 8.0, 8.6, 0.03, 2.2, "PaintWhite", 0.02)
        p.box(-0.64, 0.64, 8.0, 8.6, 2.2, 2.4, "PaintWhite", 0.02)
        p.box(-0.2, 0.2, 8.6, 8.61, 2.25, 2.35, "GlassGreen")
        p.box(1.1, 2.9, 7.9, 8.6, 0.72, 0.78, "MetalSteel", 0.01)
        for a in (1.2, 2.75):
            p.box(a, a + 0.05, 7.95, 8.55, 0.03, 0.72, "MetalSteel")
        for a in (1.4, 2.1):
            p.box(a, a + 0.5, 8.05, 8.45, 0.78, 0.88, "PaintBlack", 0.03)
        counter(p, -7.4, -6.7, 4.8, 9.4, "Wood", "GraniteDark", 1.08)
        p.box(-7.07, -7.05, 4.8, 9.4, 1.35, 2.3, "Glass")
        for b in (4.8, 6.3, 7.85, 9.34):
            p.box(-7.1, -7.02, b, b + 0.06, 1.08, 2.36, "MetalSteel")
        for b in (5.6, 7.1, 8.6):
            p.box(-7.62 + 0.3, -7.62 + 0.35, b - 0.25, b + 0.25, 1.1, 1.42, "PaintBlack", 0.01)
            w.put("ShopChair", -8.3, b, -90)
        lockers(p, -13.6, 7.8, 7, -90, "MetalGreen")
        w.put("ShopDesk", -11.4, 5.2, 180)
        w.put("ShopChair", -11.4, 6.05, 180)
        for a in (-2.6, 1.4, 5.4):
            bench(p, a, 3.2, 0, 2.6)
        chalkboard(p, 8.9, 3.2, 0, 2.6, "Cardboard")
        for i in range(9):
            a, z = 7.9 + (i % 5) * 0.45, 1.25 + (i // 5) * 0.42
            p.box(a, a + 0.22, 3.235, 3.24, z, z + 0.3, ("PaintWhite", "PaintCream", "PaintWhite")[i % 3])
        p.box(13.5, 13.6, 7.2, 8.8, 0.03, 2.3, "MetalSteel", 0.01)
        p.box(13.48, 13.5, 7.3, 7.98, 0.05, 2.2, "Chrome")
        p.box(13.48, 13.5, 8.02, 8.7, 0.05, 2.2, "Chrome")
        for a, b in ((-5.6, 4.2), (13.0, 4.4), (4.8, 9.1)):
            w.put("ShopPlant", a, b)

        # Courtroom. The judge sits at the west end and looks east
        p.box(-6.1, -2.5, -6.3, -0.7, 0.03, 0.33, "Wood")
        p.box(-2.5, -2.1, -6.3, -5.4, 0.03, 0.18, "Wood")
        p.box(-3.5, -2.7, -5.6, -1.4, 0.33, 1.42, "Wood", 0.01)
        p.box(-3.65, -2.55, -5.75, -1.25, 1.42, 1.47, "GraniteDark", 0.01)
        for b in (-5.1, -3.9, -2.7):  # raised panels
            p.box(-2.7, -2.67, b, b + 0.8, 0.5, 1.25, "Wood", 0.012)
        w.put("ShopArmchair", -4.6, -3.5, -90, 0.33)
        p.tube((-3.1, -4.3, 1.47), (-3.1, -4.3, 1.5), 0.07, "Wood", sides=16)
        p.tube((-3.12, -4.12, 1.52), (-3.08, -3.94, 1.52), 0.035, "Wood", sides=12)  # the gavel
        p.tube((-6.2, -3.5, 2.55), (-6.16, -3.5, 2.55), 0.55, "GoldMetal", sides=32)
        p.tube((-6.17, -3.5, 2.55), (-6.14, -3.5, 2.55), 0.46, "PaintNavy", sides=32)
        flag(p, -5.7, -5.7, "PaintNavy")
        flag(p, -5.7, -1.5, "PaintRed")
        p.box(-3.7, -2.1, -0.2, 1.3, 0.03, 0.2, "Wood")  # witness stand
        p.box(-2.2, -2.1, -0.2, 1.3, 0.2, 1.0, "Wood", 0.01)
        p.box(-3.7, -2.1, -0.2, -0.1, 0.2, 1.0, "Wood", 0.01)
        w.put("ShopChair", -2.95, 0.6, -90, 0.2)
        p.box(-1.7, -1.1, -4.4, -2.6, 0.70, 0.75, "Wood", 0.01)  # court reporter
        for b in (-4.35, -2.7):
            p.box(-1.65, -1.15, b, b + 0.05, 0.03, 0.70, "Wood")
        p.box(-1.55, -1.25, -3.7, -3.3, 0.75, 0.83, "PaintBlack", 0.01)
        w.put("ShopChair", -0.6, -3.5, 90)
        p.box(-1.7, 4.2, -9.6, -8.5, 0.03, 0.23, "Wood")  # jury
        for i in range(6):
            w.put("ShopChair", -1.1 + i * 0.92, -9.0, 0, 0.23)
            w.put("ShopChair", -1.1 + i * 0.92, -7.9, 0)
        p.box(-1.7, 3.3, -7.2, -7.12, 0.03, 0.85, "Wood", 0.01)
        p.box(-1.75, 3.35, -7.26, -7.06, 0.85, 0.9, "Wood", 0.01)
        p.box(-1.75, -1.67, -9.6, -7.12, 0.03, 0.85, "Wood", 0.01)
        for b in (-5.1, -1.5):  # the lawyers' tables
            p.box(1.6, 2.5, b - 1.0, b + 1.0, 0.71, 0.76, "Wood", 0.01)
            p.box(1.65, 1.69, b - 0.95, b + 0.95, 0.25, 0.71, "Wood")
            for c in (b - 0.95, b + 0.89):
                p.box(1.65, 2.45, c, c + 0.06, 0.03, 0.71, "Wood")
            for c in (-0.45, 0.45):
                w.put("ShopChair", 3.05, b + c, 90)
            p.box(1.85, 2.1, b + 0.25, b + 0.6, 0.76, 0.79, "PaintCream", 0.004, spin=8)
            p.box(1.95, 2.3, b - 0.75, b - 0.35, 0.76, 0.86, "PaintMaroon", 0.01)
        for a, b in ((-7.1, -4.1), (-2.5, 1.5)):  # the bar
            p.box(4.55, 4.65, a, b, 0.78, 0.86, "Wood", 0.01)
            p.box(4.57, 4.63, a, b, 0.12, 0.18, "Wood")
            for i in range(round((b - a) / 0.16) + 1):
                p.box(4.58, 4.62, a + i * 0.16 - 0.02, a + i * 0.16 + 0.02, 0.03, 0.78, "Wood")
        for i in range(6):
            pew(p, 5.8 + i * 1.1, -9.1, -4.1)
            pew(p, 5.8 + i * 1.1, -2.5, 1.4)

        # The judge's room, and two cells for people waiting for their turn
        w.put("ShopDesk", -10.6, -6.6, 0)
        w.put("ShopArmchair", -10.6, -7.7, 0)
        for a in (-11.3, -9.9):
            w.put("ShopChair", a, -5.4, 180)
        books = ("PaintMaroon", "PaintNavy", "PaintBrown", "PaintGreen")
        shelves(p, -13.6, -8.2, -90, 1.9, books)
        shelves(p, -8.2, -4.2, 180, 1.8, books, seed=3)
        flag(p, -13.1, -5.2, "PaintNavy")
        for a in (-12.2, -9.4):
            w.put("JailCell", a, -0.4)
            p.box(a - 1.3, a + 1.3, -0.45, -0.35, 2.85, h, "JailBlockwork")
        p.box(-10.9, -10.7, -4.0, -0.4, 0.03, h, "JailBlockwork")
        p.box(-8.1, -7.9, -4.0, -0.4, 0.03, h, "JailBlockwork")
        w.put("ShopChair", -12.4, 2.3, 180)
    w.clear(-4, 4, 12, 20)
    for name, a, b in (("front steps", 0, 15.6), ("clerk, visitor side", -5.9, 7.1), ("clerk, staff side", -8.0, 6.4), ("judge", -4.3, -3.5), ("witness stand", -2.9, 0.9), ("defense table", 3.7, -5.1), ("prosecution table", 3.7, -1.5),
                       ("before the judge", -0.2, -1.6), ("gallery aisle", 8.5, -3.3), ("holding cells", -10.8, 1.2), ("judge's room", -9.0, -8.4), ("lobby", 6.0, 6.5)):
        w.work(name, a, b)
    w.done()


# ---------- the hospital ----------
def glazed(p, x0, x1, z0, z1, step, bars, way):
    """See-through glass in a grid, with a way through: (left, right, top)."""
    for a, b, c, d in ((x0, way[0], z0, z1), (way[1], x1, z0, z1), (way[0], way[1], way[2], z1)):
        p.box(a, b, 0.02, 0.04, c, d, "Glass")
    n = round((x1 - x0) / step)
    for i in range(n + 1):
        a = x0 + (x1 - x0) * i / n
        p.box(a - 0.04, a + 0.04, 0, 0.12, way[2] if way[0] < a - 0.05 and a + 0.05 < way[1] else z0, z1, "MetalDark")
    for z in (z0, *bars, z1):
        for a, b in ((x0, x1),) if z >= way[2] else ((x0, way[0]), (way[1], x1)):
            p.box(a, b, 0, 0.10, z - 0.04, z + 0.04, "MetalDark")


def bay(w, x, y, turn, seed=0):
    """A bed against the wall at y = 0, with its screen and a curtain."""
    p = w.p
    with p.moved(x, y, turn):
        w.put("BlocksBed", 0, 0)
        w.put("ShopDrip", -0.85, 0.45)
        w.put("ShopCurtain", 1.55, 0.05)
        p.box(-1.0, 1.0, 0, 0.05, 1.35, 1.6, "PaintCream", 0.01)  # sockets and oxygen over the bed
        for i in range(5):
            p.box(-0.7 + i * 0.3, -0.62 + i * 0.3, 0.05, 0.06, 1.43, 1.51, ("PaintBlack", "GlassGreen", "PaintBlack", "GlassAmber", "PaintRed")[i])
        p.box(0.72, 1.16, 0.04, 0.44, 0.03, 0.68, "PaintCream", 0.02)
        p.box(0.72, 1.16, 0.44, 0.455, 0.40, 0.64, "PaintWhite", 0.01)
        p.tube((0.88, 0.22, 0.68), (0.88, 0.22, 0.79), 0.035, ("GlassBlue", "PaintWhite")[seed % 2], sides=10)


def hospital(Site, put):
    w = Place(Site, put, "HospitalInside", HOSPITAL)
    p = w.p
    white, tile = "DrywallWhite", "WardFloor"
    ins = [(18.5, -29.8, 13.0, 0.0, 3.0, "open"), (18.5, -16.9, 2.4, 0.0, 2.5, "open"), (11.0, -16.9, 3.6, 1.1, 2.3, "open"), (17.0, -13.0, 1.1, 0.0, 2.2, "open"),
           (17.0, -2.0, 1.8, 0.0, 2.4, "open"), (20.0, -12.0, 1.8, 0.0, 2.4, "open"), (20.0, -2.0, 1.8, 0.0, 2.4, "open"), (18.5, 6.1, 2.4, 0.0, 2.5, "open"), (53.8, 13.0, 4.2, 0.0, 2.9, "open")]
    with p.moved(0, 0, TILT):
        room(w, 8.0, 29.4, -29.6, -17.0, 3.1, white, tile, white, ins, "PaintCream", (5, 3))    # waiting room
        room(w, 17.1, 19.9, -16.8, 6.0, 2.6, white, tile, white, ins, "WardVinyl", (1, 6))          # hallway
        room(w, 2.0, 16.9, -16.8, -8.0, 3.0, white, tile, white, ins, None, (3, 2))             # pharmacy
        room(w, -6.0, 16.9, -7.8, 3.8, 3.0, white, tile, white, ins, "WardCurtain", (5, 2))         # ward
        room(w, 20.1, 32.0, -16.8, -6.6, 3.0, "PaintWhite", tile, white, ins, "Scrubs", (3, 2))  # surgery
        room(w, 20.1, 32.0, -6.4, 3.8, 3.0, white, "CarpetGrey", white, ins, None, (3, 2))      # physical therapy
        room(w, 13.4, 53.6, 6.2, 21.6, 3.0, white, tile, white, ins, "WardVinyl", (8, 3))           # emergency

        with p.moved(18.5, -30, 180):  # the glass hall in front of the waiting room
            p.box(-8.6, 8.6, -0.32, 3.2, 0.0, 0.03, tile)
            with p.moved(0, 3.2):
                glazed(p, -7, 7, 0.1, 9.6, 1.4, (2.9, 4.6, 6.3, 8.0), (-2.8, 2.8, 2.9))
                for i in range(10):
                    for j in range(2):
                        a, z = -7 + 1.4 * i, 6.36 + 1.7 * j
                        p.box(a + 0.08, a + 1.32, 0.05, 0.07, z, z + 1.58, ("GlassBlue", "GlassAmber", "GlassRuby", "GlassGreen", "GlassAmber")[(i * 2 + j * 3) % 5])
            p.box(-2.6, 2.6, 0.9, 2.9, 0.03, 0.04, "Rubber")
            for a in (-7.6, 7.6):
                w.put("ShopPlant", a, 1.6)

        p.box(53.6, 54.1, 10.9, 15.1, 0, 0.028, "Concrete")  # ambulance doorstep

        # Waiting room
        counter(p, 22.4, 28.4, -20.0, -19.2, "Wood", "GraniteDark", 1.08)
        for a in (24.0, 26.8):
            p.box(a - 0.27, a + 0.27, -19.45, -19.4, 1.1, 1.45, "PaintBlack", 0.01)
            w.put("ShopChair", a, -18.3, 180)
        for b in (-27.4, -25.2, -23.0):
            for i in range(6):
                w.put("ShopChair", 9.4 + i * 0.68, b, 0 if b < -24 else 180)
        for i in range(6):
            w.put("ShopChair", 28.8, -27.8 + i * 0.7, 90)
        for a, b in ((14.2, -21.2), (25.6, -26.2)):
            w.put("ShopCoffeeTable", a, b)
        w.put("ShopTV", 8.0, -24.6, -90, 1.0)
        for a, b in ((8.6, -28.9), (28.8, -22.6), (15.4, -17.6)):
            w.put("ShopPlant", a, b)
        # Pharmacy, with a window to the waiting room
        p.box(9.1, 12.9, -17.35, -16.5, 1.05, 1.1, "GraniteDark", 0.01)
        pills = ("PaintWhite", "PaintCream", "GlassAmber", "PaintNavy", "PaintWhite", "PaintRed", "GlassGreen")
        for i, a in enumerate((3.4, 5.6, 7.8, 10.0, 12.2, 14.4)):
            shelves(p, a, -8.0, 180, 2.1, pills, seed=i * 5)
        for i, b in enumerate((-14.8, -12.4, -10.0)):
            shelves(p, 2.0, b, -90, 2.2, pills, seed=i * 3 + 1)
        counter(p, 6.2, 12.4, -12.7, -11.9, "PaintWhite", "MetalSteel", 0.95)
        for a in (7.0, 9.2, 11.4):
            p.box(a, a + 0.4, -12.5, -12.1, 0.95, 1.12, "Cardboard", 0.01)
        w.put("ShopCart", 14.6, -12.4, 90)
        # Ward: nine beds, with a clear floor down the middle
        for i, a in enumerate((-4.2, 0.0, 4.2, 8.4, 12.6)):
            bay(w, a, 3.8, 180, i)
        for i, a in enumerate((-4.2, 0.0, 4.2, 8.4)):
            bay(w, a, -7.8, 0, i)
        w.put("ShopDesk", 13.4, -5.6, 0)
        w.put("ShopChair", 13.4, -6.45, 0)
        w.put("ShopCart", 16.4, -4.6, 90)
        # Surgery
        p.box(25.2, 26.8, -11.9, -11.5, 0.03, 0.12, "MetalSteel", 0.02)
        p.box(25.8, 26.2, -11.9, -11.5, 0.12, 0.82, "Chrome", 0.02)
        p.box(25.0, 27.1, -11.99, -11.41, 0.82, 0.90, "MetalSteel", 0.02)
        p.box(25.02, 27.08, -11.97, -11.43, 0.90, 1.00, "WardVinyl", 0.04)
        p.box(25.9, 27.09, -12.02, -11.38, 0.97, 1.03, "Scrubs", 0.02)
        p.tube((26.0, -10.4, 3.0), (26.0, -10.4, 2.5), 0.05, "PaintWhite", sides=10)
        for a, b in ((25.6, -11.6), (26.6, -11.9)):
            p.tube((26.0, -10.4, 2.5), (a, b, 2.35), 0.03, "PaintWhite", sides=8)
            p.tube((a, b, 2.36), (a, b, 2.22), 0.12, "PaintWhite", 0.36, 24)
            p.tube((a, b, 2.22), (a, b, 2.20), 0.33, "SurgeryLamp", sides=24)
        for a, b in ((24.4, -12.9), (27.6, -13.0)):  # trays of instruments
            p.box(a - 0.35, a + 0.35, b - 0.22, b + 0.22, 0.92, 0.94, "MetalSteel", 0.008)
            p.tube((a, b, 0.05), (a, b, 0.92), 0.02, "Chrome", sides=8)
            p.box(a - 0.28, a + 0.28, b - 0.2, b + 0.2, 0.03, 0.06, "MetalSteel", 0.01)
            p.box(a - 0.32, a + 0.32, b - 0.19, b + 0.19, 0.94, 0.945, "Scrubs")
            for i in range(7):
                p.box(a - 0.28 + i * 0.085, a - 0.265 + i * 0.085, b - 0.13, b + 0.1 - (i % 3) * 0.05, 0.945, 0.955, "Chrome")
        w.put("ShopDrip", 24.2, -11.2)
        w.put("ShopCart", 30.9, -15.9)
        shelves(p, 32.0, -9.6, 90, 2.4, ("PaintWhite", "Scrubs", "PaintCream"), seed=4)
        counter(p, 21.2, 23.6, -16.75, -16.2, "MetalSteel", "MetalSteel", 0.9)
        for a in (21.8, 23.0):
            p.box(a - 0.25, a + 0.25, -16.65, -16.3, 0.9, 0.905, "PaintBlack")
            p.tube((a, -16.68, 0.9), (a, -16.68, 1.15), 0.014, "Chrome", sides=8)
            p.tube((a, -16.68, 1.15), (a, -16.48, 1.1), 0.014, "Chrome", sides=8)
        # Physical therapy: bars to walk between, a mat, balls, weights
        for b in (-2.6, -1.8):
            p.tube((23.6, b, 0.92), (27.6, b, 0.92), 0.022, "Wood", sides=10)
            for a in (23.8, 25.6, 27.4):
                p.tube((a, b, 0.03), (a, b, 0.92), 0.02, "MetalSteel", sides=8)
        p.box(29.6, 31.8, -5.9, -3.9, 0.03, 0.42, "Wood", 0.02)
        p.box(29.6, 31.8, -5.9, -3.9, 0.42, 0.52, "WardVinyl", 0.04)
        egg(p, (22.6, 2.9, 0.38), (0.36, 0.36, 0.36), "PaintRed", detail=3)
        egg(p, (23.6, 3.1, 0.33), (0.31, 0.31, 0.31), "PaintNavy", detail=3)
        w.put("ShopTreadmill", 30.6, 1.6, -90)
        w.put("ShopTreadmill", 30.6, 0.0, -90)
        w.put("ShopDumbbells", 26.4, 3.4, 180)
        w.put("ShopDesk", 21.6, -5.0, 0)
        w.put("ShopChair", 21.6, -5.85, 0)
        # Emergency: eight bays along the far wall, a desk in the middle, a crash room by the ambulance doors
        for i in range(8):
            bay(w, 15.6 + i * 3.6, 21.6, 180, i)
        for a, b, c, d in ((26.0, 34.0, 11.0, 11.7), (26.0, 34.0, 14.3, 15.0), (26.0, 26.7, 11.0, 13.0), (33.3, 34.0, 11.0, 15.0)):
            counter(p, a, b, c, d, "Wood", "GraniteDark", 1.05)
        for a, b, t in ((28.0, 12.5, 180), (31.0, 12.5, 180), (28.6, 13.5, 0), (31.4, 13.5, 0)):
            w.put("ShopChair", a, b, t)
            p.box(a - 0.27, a + 0.27, b + (1.05 if t == 0 else -1.05) - 0.02, b + (1.05 if t == 0 else -1.05) + 0.02, 1.07, 1.42, "PaintBlack", 0.01)
        for i in range(2):  # crash beds, out in the open
            w.put("BlocksBed", 45.0 + i * 4.0, 6.25, 0)
            w.put("ShopDrip", 44.1 + i * 4.0, 6.9)
            w.put("ShopCart", 46.4 + i * 4.0, 6.6)
            p.tube((45.0 + i * 4.0, 7.4, 3.0), (45.0 + i * 4.0, 7.4, 2.45), 0.04, "PaintWhite", sides=8)
            p.tube((45.0 + i * 4.0, 7.4, 2.45), (45.0 + i * 4.0, 7.4, 2.32), 0.1, "PaintWhite", 0.3, 20)
            p.tube((45.0 + i * 4.0, 7.4, 2.32), (45.0 + i * 4.0, 7.4, 2.30), 0.27, "SurgeryLamp", sides=20)
        p.box(42.4, 42.5, 6.2, 10.0, 0.03, 3.0, white)
        p.box(38.0, 40.2, 6.2, 6.26, 1.2, 2.1, "MetalSteel", 0.01)  # X-rays on a light box
        for i in range(3):
            a = 38.1 + i * 0.7
            p.box(a, a + 0.6, 6.26, 6.27, 1.25, 2.05, "Screen")
            for j in range(6):
                p.box(a + 0.1, a + 0.5, 6.27, 6.272, 1.4 + j * 0.09, 1.43 + j * 0.09, "PaintWhite")
            p.box(a + 0.28, a + 0.32, 6.27, 6.274, 1.32, 1.98, "PaintWhite")
        for i in range(8):
            w.put("ShopChair", 21.4 + i * 0.68, 6.7, 0)
        w.put("ShopCart", 36.2, 13.0, -90)
        w.put("ShopPlant", 14.0, 7.0)
        for name, a, b in (("front doors", 18.5, -34.6), ("reception", 25.4, -20.9), ("pharmacy window", 11.0, -18.1), ("pharmacy, staff side", 11.0, -15.6), ("ward", 0.0, 0.0), ("ward desk", 13.4, -4.4), ("surgery", 26.0, -13.2),
                           ("physical therapy", 25.6, 0.6), ("emergency desk", 30.0, 16.0), ("crash beds", 47.0, 9.4), ("ambulance doors", 56.5, 13.0)):
            w.work(name, a, b)
    w.done()


def build(Part, put):
    Site = civic.site_class(Part)
    for make in (bed, drip, curtain, cart):
        make(Part)
    courthouse(Site, put)
    hospital(Site, put)
    for name, (x, y) in antigo_jobs.WORK.items():
        if name.startswith(("Courthouse", "Hospital")):
            print(f"work spot, Unreal units: {name}: X={x * 100:.0f} Y={-y * 100:.0f}")
