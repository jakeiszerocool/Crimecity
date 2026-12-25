"""Hand-built public buildings: the hospital, the schools, the churches, the library, the post office,
the fairgrounds and the playing fields.

Positions, footprints and rough massing follow the mapped outlines. Where a public description of a building
exists, its style and main material follow it. Fronts, colors, windows and every name are made up.

A building is a Site: a Part that can be moved and turned while drawing, so each wing is drawn as if it sat at
0,0 with its front facing +Y. Mesh names start with "Blocks" because the game gives those their real shape as collision.
"""
import math

from mathutils import Matrix
from shapely.geometry import LineString, Point, Polygon

import antigo_town
from antigo import profile, quad, window

CURB = 0.12
CLEAR = []  # no trees, cars or lamps here: canopies, drives and steps
T = 0.3     # wall thickness


def site_class(Part):
    class Site(Part):
        def __init__(self, name):
            super().__init__(name)
            self.at = Matrix.Identity(4)

        def _take(self, *a, **k):
            n = len(self.bm.verts)
            super()._take(*a, **k)  # texture coordinates are set before turning, so bricks stay level and even
            self.bm.verts.ensure_lookup_table()
            for v in self.bm.verts[n:]:
                v.co = self.at @ v.co

        def moved(self, x, y, turn=0.0, z=0.0):
            return Moved(self, Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(turn), 4, "Z"))

    class Moved:
        def __init__(self, site, m):
            self.site, self.m = site, m

        def __enter__(self):
            self.old, self.site.at = self.site.at, self.site.at @ self.m

        def __exit__(self, *_):
            self.site.at = self.old

    return Site


# ---------- walls and openings. All of these draw on the plane y = 0, facing +Y ----------
def row(w, z, ww, h, gap, style="pair", skip=(), lo=None, hi=None):
    """Evenly spaced windows, as (x, z, width, height, style)."""
    a, b = -w / 2 + 1.0 if lo is None else lo, w / 2 - 1.0 if hi is None else hi
    n = max(1, int((b - a) // gap))
    xs = [a + (b - a) * (i + 0.5) / n for i in range(n)]
    return [(x, z, ww, h, style) for x in xs if not any(c < x + ww / 2 + 0.2 and x - ww / 2 - 0.2 < d for c, d in skip)]


def face(p, w, h, wall, openings=(), frame="PaintBlack", trim=None, bands=()):
    """One outside wall with real recessed windows. bands are (z0, z1, material) strips."""
    p.wall(-w / 2, w / 2, 0, h, -T, 0, [(x - a / 2, x + a / 2, z, z + b) for x, z, a, b, _ in openings], wall)
    for x, z, a, b, style in openings:
        window(p, x, z, a, b, frame, trim, style)
    for z0, z1, mat in bands:
        cuts = sorted((x - a / 2 - 0.02, x + a / 2 + 0.02) for x, z, a, b, _ in openings if z < z1 and z + b > z0)
        at = -w / 2 - 0.05
        for c, d in cuts + [(w / 2 + 0.05, None)]:
            if c - at > 0.05:
                p.box(at, c, -0.02, 0.05, z0, z1, mat)
            at = d


def mass(p, x0, x1, y0, y1, h, wall, front=(), back=(), left=(), right=(), frame="PaintBlack", trim=None, bands=(), cap="Concrete", roof="Lot"):
    """A flat-roofed wing with a low wall around the roof. Each side takes a list of windows."""
    w, d = x1 - x0, y1 - y0
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    for x, y, turn, across, holes in ((mx, y1, 0, w, front), (mx, y0, 180, w, back), (x0, my, 90, d - 2 * T, left), (x1, my, -90, d - 2 * T, right)):
        with p.moved(x, y, turn):
            face(p, across, h, wall, holes, frame, trim, bands)
    p.box(x0 + T, x1 - T, y0 + T, y1 - T, h - 0.75, h - 0.6, roof)
    for a, b, c, e in ((x0 - 0.07, x1 + 0.07, y1 - T - 0.05, y1 + 0.07), (x0 - 0.07, x1 + 0.07, y0 - 0.07, y0 + T + 0.05), (x0 - 0.07, x0 + T + 0.05, y0 + T + 0.05, y1 - T - 0.05), (x1 - T - 0.05, x1 + 0.07, y0 + T + 0.05, y1 - T - 0.05)):
        p.box(a, b, c, e, h, h + 0.14, cap)


def vents(p, spots, z):
    for x, y, w, d, h in spots:
        p.box(x - w / 2, x + w / 2, y - d / 2, y + d / 2, z, z + h, "MetalSteel")
        p.box(x - w / 2 + 0.2, x + w / 2 - 0.2, y + d / 2, y + d / 2 + 0.03, z + 0.3, z + h - 0.3, "MetalDark")


def glazing(p, x0, x1, z0, z1, step=1.5, y=0.0, bars=(), frame="MetalDark"):
    """A wall of glass with a metal grid."""
    p.box(x0, x1, y, y + 0.04, z0, z1, "PaneDark")
    n = max(1, round((x1 - x0) / step))
    for i in range(n + 1):
        x = x0 + (x1 - x0) * i / n
        p.box(x - 0.04, x + 0.04, y, y + 0.12, z0, z1, frame)
    for z in (z0, *bars, z1):
        p.box(x0, x1, y, y + 0.10, z - 0.04, z + 0.04, frame)


def doors(p, x, n=2, h=2.4, z=0.0, frame="MetalDark"):
    """A row of glass doors with push bars."""
    w = 1.0
    for i in range(n):
        a = x + (i - n / 2) * w
        p.box(a + 0.05, a + w - 0.05, 0.05, 0.13, z + 0.02, z + h, "PaneDark")
        for c, d, e, g in ((a, a + 0.08, 0, h), (a + w - 0.08, a + w, 0, h), (a, a + w, 0, 0.22), (a, a + w, h - 0.08, h)):
            p.box(c, d, 0.05, 0.16, z + e, z + g, frame)
        p.box(a + 0.12, a + w - 0.12, 0.16, 0.20, z + 1.02, z + 1.08, "Chrome")


def canopy(p, x0, x1, reach, z, posts, mat="PaintWhite", edge=None, thick=0.5, post="MetalWhite"):
    p.box(x0, x1, 0, reach, z, z + thick, mat)
    if edge:
        p.box(x0 - 0.03, x1 + 0.03, -0.02, reach + 0.03, z + 0.12, z + thick - 0.12, edge)
    for x in posts:
        p.box(x - 0.45, x + 0.45, reach - 1.25, reach - 0.35, 0, 0.9, "StoneTan")
        p.box(x - 0.16, x + 0.16, reach - 0.96, reach - 0.64, 0.9, z, post)


def monument(p, words, w=5.0, wall="StoneTan", ink="PaintBlack", sub=None):
    """Low sign by the road, lettered on both sides."""
    p.box(-w / 2 - 0.3, w / 2 + 0.3, -0.35, 0.35, 0, 0.5, wall)
    p.box(-w / 2, w / 2, -0.2, 0.2, 0.5, 2.0, "PaintCream")
    p.box(-w / 2 - 0.1, w / 2 + 0.1, -0.28, 0.28, 2.0, 2.14, "Concrete")
    size = min(0.62, 1.75 * w / len(words))
    for turn in (0, 180):
        with p.moved(0, 0, turn):
            p.text(words, 0, 0.21, 1.42 if sub else 1.25, size, ink, 0.02)
            if sub:
                p.text(sub, 0, 0.21, 0.82, size * 0.55, ink, 0.02)


# ---------- church pieces ----------
def pointed(x, z, w, h, n=6):
    """Outline of a Gothic window: straight sides and two arcs meeting at a point."""
    spring, top = z + h - w * 0.87, []
    for i in range(1, n):
        a = math.pi / 3 * i / n
        top.append((x - w / 2 + w * math.cos(a), spring + w * math.sin(a)))
    left = [(2 * x - q, r) for q, r in reversed(top)]
    return [(x - w / 2, z), (x + w / 2, z), (x + w / 2, spring), *top, (x, z + h), *left, (x - w / 2, spring)]


def lancet(p, x, z, w, h, ring="Concrete", glass=True):
    """Pointed window with a stone surround and stained glass."""
    profile(p, pointed(x, z - 0.14, w + 0.4, h + 0.42), -0.05, 0.06, ring)
    profile(p, pointed(x, z, w, h), -0.05, 0.075, "GlassBlue" if glass else "PaneDark")
    if not glass:
        return
    pane, rise = w / 2 - 0.10, h - w * 0.87
    k = max(2, round(rise / 0.7))
    for i in range(k):
        for s in (-1, 1):
            mat = ("GlassRuby", "GlassAmber", "GlassGreen")[(i + (s > 0)) % 3]
            c, e = x + s * w / 4, z + (i + 0.5) * rise / k
            profile(p, [(c - pane * 0.36, e), (c, e - rise / k * 0.4), (c + pane * 0.36, e), (c, e + rise / k * 0.4)], 0.07, 0.085, mat)
    p.tube((x, 0.07, z + h - w * 0.62), (x, 0.09, z + h - w * 0.62), w * 0.2, "GlassAmber", sides=14)
    p.box(x - 0.03, x + 0.03, 0.07, 0.11, z, z + rise + 0.1, ring)
    for i in range(1, k):
        p.box(x - w / 2, x + w / 2, 0.07, 0.10, z + rise * i / k - 0.02, z + rise * i / k + 0.02, "PaintBlack")


def rose(p, x, z, r, ring="Concrete"):
    """Round window with stone petals."""
    p.tube((x, -0.05, z), (x, 0.08, z), r + 0.24, ring, sides=32)
    p.tube((x, 0.07, z), (x, 0.10, z), r, "GlassBlue", sides=32)
    for i in range(8):
        a = math.tau * i / 8
        p.tube((x + math.cos(a) * r * 0.66, 0.09, z + math.sin(a) * r * 0.66), (x + math.cos(a) * r * 0.66, 0.115, z + math.sin(a) * r * 0.66), r * 0.22, ("GlassRuby", "GlassAmber")[i % 2], sides=14)
        a += math.tau / 16
        p.tube((x + math.cos(a) * r * 0.25, 0.11, z + math.sin(a) * r * 0.25), (x + math.cos(a) * r, 0.11, z + math.sin(a) * r), 0.04, ring, sides=6)
    p.tube((x, 0.09, z), (x, 0.13, z), r * 0.26, "GlassAmber", sides=16)


def portal(p, x, w, h, ring="Concrete", door="PaintMaroon"):
    """Pointed church doorway with a pair of plank doors and glass above."""
    profile(p, pointed(x, 0, w + 0.9, h + 0.55), -0.05, 0.14, ring)
    profile(p, pointed(x, 0, w + 0.4, h + 0.25), -0.05, 0.20, "StoneTan")
    profile(p, pointed(x, 0, w, h), -0.05, 0.215, "GlassBlue")
    top = h - w * 0.87
    p.box(x - w / 2, x + w / 2, 0.2, 0.25, 0, top, door)
    p.box(x - w / 2, x + w / 2, 0.2, 0.28, top - 0.05, top + 0.1, ring)
    p.box(x - 0.02, x + 0.02, 0.2, 0.255, 0, top, "PaintBlack")
    for s in (-1, 1):
        for z in (0.45, top - 0.5):  # strap hinges
            a, b = sorted((x + s * w / 2, x + s * w * 0.14))
            p.box(a, b, 0.24, 0.265, z, z + 0.07, "PaintBlack")
        p.tube((x + s * 0.12, 0.29, 1.0), (x + s * 0.12, 0.29, 1.25), 0.02, "Chrome", sides=8)


def cross(p, x, y, z, h, mat="PaintGold", t=0.09):
    p.box(x - t, x + t, y - t, y + t, z, z + h, mat)
    p.box(x - h * 0.3, x + h * 0.3, y - t, y + t, z + h * 0.60, z + h * 0.60 + 2 * t, mat)


def steps(p, w, z, n, x=0.0, y=0.0):
    for i in range(n):
        p.box(x - w / 2, x + w / 2, y + i * 0.34, y + (i + 1) * 0.34, 0, z * (1 - (i + 1) / (n + 1)), "Concrete")


def nave(p, w, d, eave, rise, wall, roof, base="StoneGrey", over=0.4, gable_top=0.0, trim="Concrete"):
    """A pitched-roof hall. The ridge runs front to back; the front gable is at y = 0 and it goes back to y = -d."""
    for x in (-w / 2, w / 2 - T):
        p.box(x, x + T, -d + T, -T, 0, eave, wall)
    for y in (-T, -d):
        profile(p, [(-w / 2, 0), (w / 2, 0), (w / 2, eave), (0, eave + rise), (-w / 2, eave)], y, y + T, wall)
    p.box(-w / 2 - 0.08, w / 2 + 0.08, -d - 0.08, 0.08, 0, 0.7, base)
    edge = 0.05 if gable_top else over
    for s in (-1, 1):
        k = rise / (w / 2)
        q = [(s * (w / 2 + over), edge, eave - over * k), (0, edge, eave + rise), (0, -d - edge, eave + rise), (s * (w / 2 + over), -d - edge, eave - over * k)]
        quad(p, [(x, y, z + 0.14) for x, y, z in q][::s], roof, 0.14)
        if gable_top:  # a stone-capped wall standing above the roof
            for y in (-T - 0.1, -d - 0.1):
                quad(p, [(s * (w / 2 + 0.2), y, eave - 0.2 * k + gable_top), (0, y, eave + rise + gable_top), (0, y + T + 0.2, eave + rise + gable_top), (s * (w / 2 + 0.2), y + T + 0.2, eave - 0.2 * k + gable_top)][::s], trim, gable_top + 0.1)


def along(p, w, d, side, n, draw, start=0.0, end=0.0):
    """Calls draw(x) n times along a long side of a nave, facing out. side is -1 (left) or 1 (right)."""
    with p.moved(side * w / 2, -d / 2, -90 * side):
        a, b = -d / 2 + (end if side < 0 else start), d / 2 - (start if side < 0 else end)
        for i in range(n):
            draw(a + (b - a) * (i + 0.5) / n)


def buttress(p, x, h, mat, cap="Concrete", reach=0.7, w=0.6):
    p.box(x - w / 2, x + w / 2, 0, reach, 0, h * 0.6, mat)
    quad(p, [(x - w / 2 - 0.04, reach + 0.06, h * 0.6), (x + w / 2 + 0.04, reach + 0.06, h * 0.6), (x + w / 2 + 0.04, reach * 0.45, h * 0.72), (x - w / 2 - 0.04, reach * 0.45, h * 0.72)], cap, 0.1)
    p.box(x - w / 2, x + w / 2, 0, reach * 0.5, h * 0.6, h * 0.92, mat)
    quad(p, [(x - w / 2 - 0.04, reach * 0.55, h * 0.92), (x + w / 2 + 0.04, reach * 0.55, h * 0.92), (x + w / 2 + 0.04, 0, h), (x - w / 2 - 0.04, 0, h)], cap, 0.1)


def around(p, w, draw):
    """Draws the same thing on all four sides of a square tower centered on 0,0."""
    for turn in (0, 90, 180, 270):
        a = math.radians(turn)
        with p.moved(-math.sin(a) * w / 2, math.cos(a) * w / 2, turn):
            draw()


def louvers(p, x, z, w, h, ring="Concrete"):
    """Belfry opening."""
    lancet(p, x, z, w, h, ring, glass=False)
    for i in range(int((h - w * 0.87) / 0.28)):
        p.box(x - w / 2 + 0.03, x + w / 2 - 0.03, 0.07, 0.13, z + 0.08 + i * 0.28, z + 0.20 + i * 0.28, "Wood")


# ---------- the hospital ----------
def hospital(Site, put):
    x, y = 1145, 180
    p = Site("BlocksHospital")
    brick, stone, panel = "PaleTan", "StoneTan", "StuccoCream"
    bands = ((0, 1.0, stone), (4.35, 4.75, "Concrete"))
    two = lambda w, skip=(), lo=None, hi=None: row(w, 1.3, 2.0, 1.9, 4.2, "pair", skip, lo, hi) + row(w, 5.7, 2.0, 1.9, 4.2, "pair", (), lo, hi)
    one = lambda w, skip=(): row(w, 1.3, 1.8, 1.9, 4.0, "pair", skip)
    turn = -19
    with p.moved(0, 0, turn):
        # Drawn with +Y as north; the public front is the south side.
        mass(p, -46, 43, -30, 6, 9.4, brick, [], [q for q in two(89) if not -35 < q[0] < -2], two(35), two(35), "MetalDark", bands=bands)
        mass(p, -28, 13, 6, 41, 9.4, brick, two(41), [], two(35), two(35), "MetalDark", bands=bands)
        mass(p, 13, 54, 4, 22, 5.2, panel, one(41, ((-21, 6),)), [], [], [], "MetalDark", bands=((0, 1.0, stone),))
        mass(p, 39, 54, 22, 40, 5.2, panel, one(15), [], one(17), [], "MetalDark", bands=((0, 1.0, stone),))
        for z0, z1, a, b in ((9.54, 13.0, -24, 8), (9.54, 12.4, -20, 12)):  # plant rooms, clad in metal
            c, d = (-22, -8) if a == -24 else (18, 34)
            p.box(a, b, c, d, z0 - 0.8, z1, "SidingGrey")
            p.box(a - 0.1, b + 0.1, c - 0.1, d + 0.1, z1, z1 + 0.15, "MetalDark")
        vents(p, [(-36, -20, 4, 2.4, 1.7), (-36, -8, 4, 2.4, 1.7), (22, -18, 5, 2.6, 1.9), (32, -6, 3, 2.4, 1.6), (-20, 13, 3, 2.4, 1.6)], 8.8)
        vents(p, [(20, 14, 3, 2, 1.3), (33, 10, 3, 2, 1.3), (47, 30, 3, 2, 1.3)], 4.6)

        with p.moved(18.5, -30, 180):  # the entrance: a tall glass hall with a colored window, under a drive-through roof
            p.box(-9, 9, -2, 3.2, 0, 10.6, stone)
            p.box(-9.2, 9.2, -2.2, 3.4, 10.6, 10.85, "Concrete")
            with p.moved(0, 3.2):
                glazing(p, -7, 7, 0.1, 9.6, 1.4, bars=(2.9, 4.6, 6.3, 8.0))
                for i in range(10):
                    for j in range(2):
                        a, z = -7 + 1.4 * i, 6.36 + 1.7 * j
                        p.box(a + 0.08, a + 1.32, 0.03, 0.06, z, z + 1.58, ("GlassBlue", "GlassAmber", "GlassRuby", "GlassGreen", "GlassAmber")[(i * 2 + j * 3) % 5])
                doors(p, 0, 4)
                canopy(p, -8, 8, 10.5, 4.0, (-7.2, 7.2), "PaintWhite", "MetalDark", 0.8)
                p.text("PINE LAKE HOSPITAL", 0, 10.55, 5.35, 1.05, "PaintWhite", 0.08)
        with p.moved(-27, -30, 180):
            for a in (-9, -3, 3, 9):  # a second, smaller glass bay
                p.box(a - 0.35, a + 0.35, 0, 0.6, 0, 9.4, stone)
            for a in (-9, -3, 3):
                glazing(p, a + 0.35, a + 5.65, 0.9, 8.6, 1.3, bars=(3.4, 5.0, 6.8))
        with p.moved(54, 13, -90):  # ambulance side
            doors(p, 0, 4, 2.8)
            canopy(p, -7.5, 7.5, 8.5, 4.3, (-6.6, 6.6), "PaintWhite", "PaintRed", 0.95)
            p.text("EMERGENCY", 0, 8.56, 4.79, 0.72, "PaintWhite", 0.05)
        with p.moved(15, 41, 0):
            for a in (-9, -4.5, 0):
                p.box(a - 13, a - 9.6, 0, 0.06, 0, 3.4, "MetalSteel")  # loading doors
            p.box(-23, -8.5, 0, 1.8, 3.6, 3.8, "MetalDark")
    # The clinic wing runs straight north to south, one floor, around a courtyard.
    with p.moved(1096 - x, 106 - y):
        bands = ((0, 0.9, stone),)
        mass(p, -15, 14, -40, 41, 5.0, brick, [], one(29, ((-4, 4),)), one(80, ((-14, -6),)), one(80, ((-2, 8),)), "MetalDark", bands=bands)
        mass(p, -25, -15, 20, 41, 4.4, panel, one(10), one(10), one(20), [], "MetalDark", bands=bands)
        vents(p, [(-7, -28, 3, 2, 1.3), (6, -12, 3, 2, 1.3), (-7, 4, 4, 2.4, 1.5), (5, 24, 3, 2, 1.3)], 4.4)
        with p.moved(14, -3, -90):
            p.box(-5, 5, 0, 1.2, 0, 6.2, stone)
            p.box(-5.15, 5.15, -0.2, 1.35, 6.2, 6.4, "Concrete")
            with p.moved(0, 1.2):
                glazing(p, -4, 4, 0.1, 4.0, 1.33, bars=(2.6,))
                doors(p, 0, 2)
                canopy(p, -4.6, 4.6, 3.6, 4.2, (-3.9, 3.9), "PaintWhite", None, 0.35)
                p.text("CLINIC", 0, 0.06, 5.3, 0.8, "PaintNavy", 0.05)
    with p.moved(1180 - x, 64 - y, 69):
        monument(p, "PINE LAKE HOSPITAL", 7.5, sub="EMERGENCY  -  CLINIC")
    p.done()
    put("BlocksHospital", x, y, CURB)
    clear(x, y, turn, 8, 29, -47, -30)
    clear(x, y, turn, 53, 65, 4, 22)
    clear(1096, 106, 0, 13, 20, -9, 3)


# ---------- the high school ----------
def high_school(Site, put):
    x, y = -1690, -772
    p = Site("BlocksHighSchool")
    brick, dark, stone = "BrickRed", "BrickBrown", "PaleCream"
    bands = ((0, 0.8, "Concrete"), (4.0, 4.4, stone))
    strips = lambda w, skip=(): row(w, 1.2, 3.4, 2.0, 5.0, "triple", skip) + row(w, 5.2, 3.4, 2.0, 5.0, "triple", ())
    low = lambda w, skip=(): row(w, 1.2, 3.0, 2.0, 5.0, "triple", skip)
    turn = -30
    with p.moved(0, 0, turn):
        mass(p, -88, -25, -52, 2, 8.6, brick, strips(63), strips(63), strips(53), strips(53), bands=bands, cap=stone)  # classrooms
        mass(p, -25, 28, -38, 40, 5.6, brick, low(53), low(53, ((-14.5, 14.5),)), low(77), [], bands=bands[:1], cap=stone)  # commons, shops, music
        mass(p, 28, 82, 7, 79, 11.5, brick, row(54, 8.2, 4.2, 1.6, 7.5, "triple"), [], row(71, 8.2, 4.2, 1.6, 7.5, "triple"), row(71, 8.2, 4.2, 1.6, 7.5, "triple"), bands=((0, 3.0, dark), (7.2, 7.5, stone)), cap=stone)  # gym
        mass(p, 28, 60, -9, 7, 5.6, dark, [], low(32, ((-4, 4),)), [], low(15), bands=bands[:1], cap=stone)  # gym lobby
        mass(p, -14, 14, 2, 30, 12.5, dark, cap=stone)  # the auditorium stands above the rest
        for a in (28, 40, 52, 64, 76, 82):  # piers on the gym wall
            p.box(a - 0.4, a + 0.4, 78.9, 79.5, 0, 11.4, brick)
        vents(p, [(-70, -34, 5, 2.6, 1.8), (-42, -34, 5, 2.6, 1.8), (-70, -12, 5, 2.6, 1.8), (-42, -12, 5, 2.6, 1.8)], 8.0)
        vents(p, [(-18, -24, 4, 2.4, 1.6), (20, -8, 4, 2.4, 1.6), (21, 24, 4, 2.4, 1.6), (0, 35, 5, 2.4, 1.6)], 5.0)
        vents(p, [(42, 30, 5, 3, 1.8), (68, 30, 5, 3, 1.8), (42, 58, 5, 3, 1.8), (68, 58, 5, 3, 1.8)], 10.9)

        with p.moved(1.5, -38, 180):  # main entrance, facing the road
            p.box(-13, 13, -4, 2.0, 0, 8.4, dark)
            p.box(-13.2, 13.2, -4.2, 2.2, 8.4, 8.65, stone)
            with p.moved(0, 2.0):
                glazing(p, -10.5, 10.5, 0.1, 5.4, 1.5, bars=(2.6, 4.0))
                doors(p, 0, 6)
                canopy(p, -7.5, 7.5, 7.0, 3.4, (-6.6, 0, 6.6), "PaintWhite", "PaintRed", 0.6)
                p.text("PINE LAKE HIGH SCHOOL", 0, 0.03, 7.0, 1.25, "PaintWhite", 0.10)
        with p.moved(44, -9, 180):
            p.box(-4, 4, 0, 0.8, 0, 6.6, brick)
            with p.moved(0, 0.8):
                glazing(p, -3, 3, 0.1, 4.0, 1.5, bars=(2.6,))
                doors(p, 0, 4)
                p.box(-4.2, 4.2, 0, 2.6, 4.2, 4.5, "PaintWhite")
                p.text("GYM", 0, 0.03, 5.5, 1.1, "PaintWhite", 0.08)
        with p.moved(82, 43, -90):
            p.text("LUMBERJACKS", 0, 0.03, 5.2, 2.6, "PaintWhite", 0.10)
    with p.moved(-1738 - x, -848 - y, 5):
        monument(p, "PINE LAKE HIGH SCHOOL", 7.5, "BrickRed", "PaintRed", "HOME OF THE LUMBERJACKS")
    p.done()
    put("BlocksHighSchool", x, y, CURB)
    clear(x, y, turn, -13, 16, -56, -38)
    clear(x, y, turn, 38, 50, -16, -9)

    # The second building on the campus: a long, low block of shops and a practice gym.
    x, y = -1844, -751
    p = Site("BlocksSchoolAnnex")
    mass(p, -34, 32, -14, 24, 5.4, brick, low(66), low(66, ((-22, 20),)), low(37), low(37), bands=bands[:1], cap=stone)
    mass(p, -20, 24, -26, 6, 8.8, dark, [], row(44, 5.8, 3.0, 1.4, 6, "triple"), row(31, 5.8, 3.0, 1.4, 6, "triple"), row(31, 5.8, 3.0, 1.4, 6, "triple"), bands=((0, 0.8, "Concrete"),), cap=stone)
    with p.moved(2, -26, 180):
        for a in (-14, 14):
            p.box(a - 2, a + 2, 0, 0.08, 0, 3.8, "MetalSteel")
            for z in (0.95, 1.9, 2.85):
                p.box(a - 2, a + 2, 0.08, 0.10, z, z + 0.05, "MetalDark")
        glazing(p, -4, 4, 0.1, 3.4, 1.6, bars=(2.6,))
        doors(p, 0, 2)
        p.box(-5, 5, 0, 2.4, 3.7, 4.0, "PaintWhite")
    vents(p, [(-26, 14, 4, 2.4, 1.6), (-6, 15, 4, 2.4, 1.6), (18, 15, 4, 2.4, 1.6)], 4.8)
    vents(p, [(-8, -12, 4, 2.6, 1.7), (12, -12, 4, 2.6, 1.7)], 8.2)
    p.done()
    put("BlocksSchoolAnnex", x, y, CURB)


# ---------- the churches ----------
def stone_church(Site, put):
    """Granite and Gothic, with a stout square tower, on the corner a block south of 5th Avenue."""
    x, y = -46.5, -130
    p = Site("BlocksChurchStone")
    wall = "StoneGrey"
    with p.moved(13.5, 0, -90):  # the front gable faces east, to the cross street
        nave(p, 11, 27, 5.2, 6.4, wall, "ShingleGrey", "StoneTan", 0.3, 0.35)
        rose(p, 0, 7.6, 1.15)
        for a in (-3.4, 3.4):
            lancet(p, a, 1.5, 1.0, 3.2)
        portal(p, 0, 2.0, 3.7)
        for a in (-5.3, 5.3):
            buttress(p, a, 5.4, wall)
        steps(p, 4.2, 0.3, 2, y=0.2)
        cross(p, 0, -0.15, 11.9, 1.5, "Concrete", 0.12)
        for side, n in ((-1, 5), (1, 3)):
            end = 0 if side < 0 else 8
            along(p, 11, 27, side, n, lambda a: lancet(p, a, 1.5, 1.05, 3.1), 1.2, end + 1)
            along(p, 11, 27, side, n + 1, lambda a: buttress(p, a, 4.8, wall), -1.6, end - 1.4)
        with p.moved(5.0, -23.5):  # tower on the northwest corner
            p.box(-3.1, 3.1, -3.1, 3.1, 0, 13.2, wall)
            for z in (0.0, 4.6, 8.6, 12.9):
                p.box(-3.22, 3.22, -3.22, 3.22, z, z + (0.7 if z == 0 else 0.3), "Concrete")

            def stage():
                for a in (-2.6, 2.6):
                    buttress(p, a, 11.5, wall, reach=0.6, w=0.8)
                lancet(p, 0, 5.2, 0.8, 2.4)
                for a in (-0.85, 0.85):
                    louvers(p, a, 9.3, 1.0, 2.9)
                for a in (-2.6, -0.87, 0.87, 2.6):  # battlements
                    p.box(a - 0.5, a + 0.5, -0.45, 0.1, 13.2, 14.5, wall)
                    p.box(a - 0.56, a + 0.56, -0.5, 0.16, 14.5, 14.65, "Concrete")
            around(p, 6.2, stage)
    with p.moved(18, -15, 0):
        monument(p, "ALL SAINTS ON THE HILL", 4.4, "StoneGrey")
    p.done()
    put("BlocksChurchStone", x, y, CURB)
    clear(x, y, 0, 13, 27, -4, 4)


def wood_church(Site, put):
    """White clapboard below, shingles above, a big round window and a corner tower."""
    x, y = 730, 451
    p = Site("BlocksChurchWood")
    with p.moved(11, 0, -90):  # faces east
        nave(p, 11.6, 22, 4.6, 6.6, "SidingWhite", "RoofDark", "StoneGrey", 0.5)
        profile(p, [(-5.75, 4.65), (5.75, 4.65), (0, 11.15)], -0.02, 0.05, "ShingleBrown")
        p.box(-5.85, 5.85, -0.02, 0.14, 4.45, 4.7, "PaintWhite")
        with p.moved(0, 0.05):
            rose(p, 0, 6.7, 1.35, "PaintWhite")
        for a in (-1.6, 0, 1.6):
            lancet(p, a, 1.4, 1.1, 2.7, "PaintWhite")
        for side in (-1, 1):
            along(p, 11.6, 22, side, 5 if side < 0 else 4, lambda a: lancet(p, a, 1.3, 1.1, 2.8, "PaintWhite"), 1 if side < 0 else 5, 1)
        with p.moved(5.4, -1.6):  # corner tower
            p.box(-2.2, 2.2, -2.2, 2.2, 0, 11.4, "SidingWhite")
            p.box(-2.3, 2.3, -2.3, 2.3, 0, 0.7, "StoneGrey")
            p.box(-2.26, 2.26, -2.26, 2.26, 7.2, 11.0, "ShingleBrown")
            for z in (4.5, 7.0, 11.0):
                p.box(-2.4, 2.4, -2.4, 2.4, z, z + 0.25, "PaintWhite")
            around(p, 4.52, lambda: louvers(p, 0, 7.9, 1.5, 2.8, "PaintWhite"))
            for a in (-2.2, 2.2):
                for b in (-2.2, 2.2):
                    p.tube((a, b, 0.7), (a, b, 11.2), 0.18, "PaintWhite", sides=10)
            with p.moved(0, 0, 45):
                p.tube((0, 0, 11.25), (0, 0, 12.4), 3.6, "RoofDark", 2.2, 4)
                p.tube((0, 0, 12.4), (0, 0, 19.0), 2.2, "RoofDark", 0.05, 4)
            cross(p, 0, 0, 18.8, 1.5)
            with p.moved(0, 2.2):
                portal(p, 0, 1.7, 3.3, "PaintWhite", "PaintGreen")
                steps(p, 3.0, 0.45, 3, y=0.2)
    with p.moved(16.5, 11, 45):
        monument(p, "GRACE ON THE CORNER", 4.0, "StoneGrey")
    p.done()
    put("BlocksChurchWood", x, y, CURB)
    clear(x, y, 0, 10, 24, -9, -2)


def brick_church(Site, put):
    """The tall one: red brick, stone trim, side chapels and a spire you can see across town."""
    x, y = 532, -192.5
    p = Site("BlocksChurchBrick")
    wall, trim = "BrickRed", "PaleCream"
    with p.moved(0, 17):  # faces 6th Avenue, to the north
        nave(p, 12.4, 39, 9.4, 7.4, wall, "ShingleGrey", "StoneTan", 0.4, 0.3, trim)
        for side in (-1, 1):
            along(p, 12.4, 39, side, 7, lambda a: lancet(p, a, 2.4, 1.6, 5.6, trim), 3)
            along(p, 12.4, 39, side, 8, lambda a: buttress(p, a, 8.6, wall, trim, 0.9), 0.5, -2.2)
            for z in (1.5,):
                along(p, 12.4, 39, side, 1, lambda a: p.box(a - 19.4, a + 19.4, 0, 0.07, z, z + 0.2, trim))
        for s in (-1, 1):  # side chapels
            with p.moved(s * 6.2, -26, -90 * s):
                with p.moved(0, 4.4):
                    nave(p, 8.6, 4.6, 7.6, 5.2, wall, "ShingleGrey", "StoneTan", 0.3, 0.3, trim)
                    lancet(p, 0, 2.2, 2.2, 6.6, trim)
                    for a in (-3.0, 3.0):
                        lancet(p, a, 2.2, 0.9, 4.2, trim)
        for a in (-4.7, 4.7):
            lancet(p, a, 2.2, 1.1, 4.4, trim)
            buttress(p, a + math.copysign(1.35, a), 9.0, wall, trim, 0.9)
        with p.moved(0, 1.6):  # tower, half in front of the gable
            p.box(-3.3, 3.3, -3.3, 3.3, 0, 21.5, wall)
            for z, t in ((0, 1.1), (6.6, 0.35), (13.6, 0.35), (21.1, 0.5)):
                p.box(-3.45, 3.45, -3.45, 3.45, z, z + t, trim if z else "StoneTan")

            def stage():
                for a in (-2.85, 2.85):
                    buttress(p, a, 19.5, wall, trim, 0.7, 0.9)
                for a in (-1.05, 1.05):
                    louvers(p, a, 14.6, 1.35, 5.4, trim)
                profile(p, [(-1.5, 21.6), (1.5, 21.6), (0, 24.4)], -0.35, 0.05, wall)
            around(p, 6.6, stage)
            with p.moved(0, 3.3):
                portal(p, 0, 2.5, 5.2, trim)
                rose(p, 0, 10.2, 1.5, trim)
                steps(p, 5.0, 0.6, 4, y=0.3)
            for a in (-3.0, 3.0):
                for b in (-3.0, 3.0):
                    p.tube((a, b, 21.6), (a, b, 23.0), 0.45, trim, sides=8)
                    p.tube((a, b, 23.0), (a, b, 25.2), 0.5, "RoofDark", 0.03, 8)
            p.tube((0, 0, 21.6), (0, 0, 38), 3.25, "RoofDark", 0.06, 8)
            cross(p, 0, 0, 37.7, 2.2, t=0.07)
        with p.moved(0, -39):  # rounded end behind the altar
            p.tube((0, 0, 0), (0, 0, 7.6), 4.6, wall, sides=16)
            p.tube((0, 0, 7.6), (0, 0, 7.9), 4.8, trim, sides=16)
            p.tube((0, 0, 7.9), (0, 0, 11.2), 4.8, "ShingleGrey", 0.1, 16)
    with p.moved(8.5, 33, 0):
        monument(p, "ST. ALDER CHURCH", 4.4, "StoneTan")
    p.done()
    put("BlocksChurchBrick", x, y, CURB)
    clear(x, y, 0, -4, 4, 20, 36)

    x, y = 554, -193
    p = Site("BlocksParishHall")
    wins = lambda w, skip=(): row(w, 1.3, 1.3, 1.9, 2.9, "hung", skip) + row(w, 5.0, 1.3, 1.8, 2.9, "hung")
    kw = dict(frame="PaintWhite", trim=trim, bands=((0, 0.9, "StoneTan"), (8.1, 8.4, trim)), cap=trim)
    mass(p, -6, 6, -21.5, 21.5, 8.8, "BrickOrange", wins(12, ((-1.8, 1.8),)), wins(12), wins(42), wins(42), **kw)
    mass(p, 6, 33, -24.5, -12, 5.4, "BrickOrange", row(27, 1.3, 1.8, 2.2, 3.4), row(27, 1.3, 1.8, 2.2, 3.4), [], row(11, 1.3, 1.8, 2.2, 3.4), frame="PaintWhite", trim=trim, bands=((0, 0.9, "StoneTan"),), cap=trim)
    with p.moved(0, 21.5):
        p.box(-1.9, 1.9, 0, 0.3, 0, 4.1, trim)
        with p.moved(0, 0.3):
            doors(p, 0, 2)
            p.box(-1.0, 1.0, 0.0, 0.06, 2.5, 3.2, "PaneDark")
            p.text("PARISH HALL", 0, 0.02, 3.65, 0.5, "PaintBlack", 0.03)
        steps(p, 3.6, 0.3, 2, y=0.3)
    p.done()
    put("BlocksParishHall", x, y, CURB)


def aframe_church(Site, put):
    """1960s: a steep roof that comes almost to the ground, glass in the gable, low wings on both sides."""
    x, y = 330, 1414
    p = Site("BlocksChurchAframe")
    with p.moved(-4, -9, 180):  # faces the parking lot, to the south
        w, d, top = 16, 27, 14.5
        for s in (-1, 1):
            q = [(s * (w / 2 + 0.8), 1.6, 0.6), (0, 2.6, top), (0, -d, top), (s * (w / 2 + 0.8), -d, 0.6)]
            quad(p, q[::s], "ShingleBrown", 0.35)
            for i in range(5):  # laminated wood beams carried down past the eaves
                b = 1.0 - i * (d / 4.4)
                quad(p, [(s * (w / 2 + 1.6), b, 0), (s * (w / 2 + 1.0), b, 1.1), (s * (w / 2 + 1.0), b - 0.3, 1.1), (s * (w / 2 + 1.6), b - 0.3, 0)][::s], "Wood", 0.3)
        profile(p, [(-7.7, 0), (7.7, 0), (7.7, 1.0), (0, top - 0.4), (-7.7, 1.0)], -d + 0.2, -d + 0.5, "PaleTan")
        profile(p, [(-7.7, 0), (7.7, 0), (7.7, 1.0), (0, top - 0.4), (-7.7, 1.0)], -0.6, -0.4, "PaneDark")
        height = lambda a: 1.0 + (top - 1.4) * (1 - abs(a) / 7.7)
        for a in (-6, -4, -2, 0, 2, 4, 6):
            p.box(a - 0.08, a + 0.08, -0.42, -0.2, 0, height(a), "Wood")
        for z in (2.7, 5.2, 7.7, 10.2):
            r = 7.7 * (1 - (z - 1.0) / (top - 1.4))
            p.box(-r, r, -0.42, -0.24, z - 0.07, z + 0.07, "Wood")
        for i, (a, z, mat) in enumerate(((-3, 5.4, "Ruby"), (-1, 5.4, "Amber"), (1, 5.4, "Blue"), (3, 5.4, "Green"), (-1, 7.9, "Blue"), (1, 7.9, "Ruby"), (-5, 2.9, "Blue"), (5, 2.9, "Amber"), (-3, 2.9, "Green"), (3, 2.9, "Ruby"))):
            p.box(a - 0.85, a + 0.85, -0.41, -0.36, z, z + (2.1 if abs(a) < 4 else 1.1), "Glass" + mat)
        with p.moved(0, -0.4):
            doors(p, 0, 4)
        p.box(-3.4, 3.4, -0.2, 2.6, 2.75, 2.95, "Wood")
    glass = lambda w: row(w, 1.0, 1.6, 1.8, 3.4)
    mass(p, 4.5, 23, -9, 7, 4.0, "PaleTan", glass(18), glass(18), [], glass(15), "Wood", bands=((0, 0.6, "StoneTan"),), cap="Wood")
    mass(p, -24, -12.5, -8, 6, 3.8, "PaleTan", glass(11), glass(11), glass(13), [], "Wood", bands=((0, 0.6, "StoneTan"),), cap="Wood")
    p.box(-16.4, -14.6, -14.0, -13.4, 0, 13, "StoneTan")  # free-standing bell wall
    p.box(-16.5, -14.5, -14.1, -13.3, 13, 13.2, "Concrete")
    cross(p, -15.5, -14.25, 9.0, 3.2, "PaintWhite", 0.14)
    with p.moved(8, -17, 180):
        monument(p, "LAKE STREET FELLOWSHIP", 5.0)
    p.done()
    put("BlocksChurchAframe", x, y, CURB)
    clear(x, y, 0, -12, 4, -16, -8)


def country_church(Site, put):
    """A wide, plain modern hall by the fields at the west edge of town."""
    x, y = -1773, -44
    p = Site("BlocksChurchCountry")
    with p.moved(-4, -10, 180):  # faces the road, to the south
        nave(p, 19, 23, 5.0, 4.8, "PaleTaupe", "RoofDark", "StoneTan", 0.9)
        glazing(p, -4.2, 4.2, 0.1, 3.0, 1.4, bars=(2.5,))
        for i, a in enumerate((-3.5, -2.1, -0.7, 0.7, 2.1, 3.5)):
            p.box(a - 0.6, a + 0.6, 0, 0.06, 3.7, 8.4 - abs(a) * 0.5, ("GlassBlue", "GlassAmber", "GlassGreen")[i % 3])
            p.box(a - 0.68, a + 0.68, 0, 0.03, 3.6, 8.5 - abs(a) * 0.5, "PaintWhite")
        doors(p, 0, 4)
        with p.moved(0, 6.2):  # porch gable on stone posts
            for s in (-1, 1):
                quad(p, [(s * 5.4, 0.5, 3.1), (0, 0.5, 5.6), (0, -6.2, 5.6), (s * 5.4, -6.2, 3.1)][::s], "RoofDark", 0.16)
                p.box(s * 4.4 - 0.45, s * 4.4 + 0.45, -0.9, 0, 0, 1.3, "StoneTan")
                p.box(s * 4.4 - 0.18, s * 4.4 + 0.18, -0.65, -0.25, 1.3, 3.5, "PaintWhite")
            profile(p, [(-4.7, 3.3), (4.7, 3.3), (0, 5.4)], -0.1, 0.05, "SidingWhite")
        for s in (-1, 1):
            along(p, 19, 23, s, 5, lambda a: window(p, a, 1.2, 1.3, 2.4, "PaintWhite", None, "pair", 0.2), 2, 2)
    glass = lambda w: row(w, 1.1, 1.5, 1.6, 3.6)
    mass(p, 5.5, 24, -7, 10, 4.2, "PaleTaupe", glass(18), glass(18), [], glass(16), "PaintWhite", bands=((0, 0.8, "StoneTan"),))
    mass(p, -24, -13.5, -6, 9, 4.2, "PaleTaupe", glass(10), glass(10), glass(14), [], "PaintWhite", bands=((0, 0.8, "StoneTan"),))
    for a in (-0.7, 0.7):  # tall open bell frame
        p.box(13.5 + a - 0.2, 13.5 + a + 0.2, -13.2, -12.8, 0, 14, "MetalWhite")
    for z in (9.5, 12.0, 13.8):
        p.box(12.7, 14.3, -13.1, -12.9, z, z + 0.2, "MetalWhite")
    p.tube((13.5, -13, 10.2), (13.5, -13, 11.4), 0.55, "PaintGold", 0.25, 14)
    cross(p, 13.5, -13, 14.0, 2.6, "PaintWhite", 0.1)
    with p.moved(-10, -40, 180):
        monument(p, "WEST FIELDS CHURCH", 5.0)
    p.done()
    put("BlocksChurchCountry", x, y, CURB)
    clear(x, y, 0, -10, 2, -22, -10)


def fifties_church(Site, put):
    """1950s buff brick: a tall plain nave, a slab bell tower and a low school wing."""
    x, y = 86, -1140
    p = Site("BlocksChurchSlab")
    wall, trim = "PaleGold", "Concrete"
    with p.moved(-7, -18.5, 180):  # faces the avenue, to the south
        nave(p, 13.4, 37, 7.2, 4.6, wall, "ShingleGrey", "StoneTan", 0.4, 0.25)
        p.box(-1.7, 1.7, 0, 0.12, 3.6, 9.6, trim)  # tall window over the doors
        for i in range(6):
            for j in range(2):
                a, z = -1.5 + 1.55 * j, 3.8 + i * 0.95
                p.box(a, a + 1.45, 0.1, 0.16, z, z + 0.86, ("GlassBlue", "GlassRuby", "GlassBlue", "GlassAmber", "GlassGreen")[(i * 2 + j) % 5])
        p.box(-2.3, 2.3, 0, 0.3, 0, 3.4, trim)
        with p.moved(0, 0.3):
            doors(p, 0, 4)
        p.box(-3.2, 3.2, 0, 2.4, 3.3, 3.6, trim)
        steps(p, 5.0, 0.3, 2, y=0.5)
        for s in (-1, 1):
            along(p, 13.4, 37, s, 7 if s > 0 else 2, lambda a: window(p, a, 1.8, 1.5, 4.4, "PaintWhite", trim, "pair", 0.2), 2, 1 if s > 0 else 26)
        p.box(-9.6, -7.0, -4.4, 0.6, 0, 18.5, wall)  # slab tower
        p.box(-9.75, -6.85, -4.55, 0.75, 18.5, 18.8, trim)
        for z in (12.5, 14.4, 16.3):
            p.box(-9.0, -7.6, 0.6, 0.66, z, z + 1.4, "MetalDark")
        cross(p, -8.3, 0.75, 7.2, 4.2, "PaintWhite", 0.13)
    glass = lambda w, skip=(): row(w, 1.1, 2.4, 1.9, 3.6, "triple", skip)
    mass(p, -0.3, 17, -12, 11, 4.4, wall, glass(17), glass(17), [], glass(22, ((-2, 2),)), "PaintWhite", bands=((0, 0.6, "StoneTan"),))
    with p.moved(17, -0.5, -90):
        doors(p, 0, 2)
        p.box(-2, 2, 0, 1.8, 2.8, 3.0, trim)
    with p.moved(8, -34, 180):
        monument(p, "HARVEST HILL CHURCH", 5.0)
    p.done()
    put("BlocksChurchSlab", x, y, CURB)
    clear(x, y, 0, -14, 0, -27, -18)


# ---------- the other schools ----------
def low_school(Site, put, name, words, x, y, wings, gym, door, sign, wall, trim, accent):
    """A one-floor neighborhood school: classroom wings, a taller gym and a covered front door. The front faces south."""
    p = Site("Blocks" + name)
    bands = ((0, 0.8, "Concrete"), (3.5, 3.75, trim))
    glass = lambda w, skip=(): row(w, 1.05, 3.6, 2.1, 5.2, "triple", skip)
    for x0, x1, y0, y1 in wings:
        w, d = x1 - x0, y1 - y0
        gap = door - (x0 + x1) / 2
        mass(p, x0, x1, y0, y1, 4.4, wall, glass(w), glass(w, ((-gap - 5.4, -gap + 5.4),)) if abs(gap) < w / 2 else glass(w), glass(d), glass(d), bands=bands, cap=trim)
        vents(p, [(x0 + w * f, (y0 + y1) / 2, 3.2, 2, 1.3) for f in (0.2, 0.5, 0.8)], 3.8)
    x0, x1, y0, y1 = gym
    high = lambda w: row(w, 5.4, 3.0, 1.3, 6.0, "triple")
    mass(p, x0, x1, y0, y1, 7.8, wall, high(x1 - x0), high(x1 - x0), high(y1 - y0), high(y1 - y0), bands=((0, 0.8, "Concrete"), (4.7, 4.95, trim)), cap=trim)
    vents(p, [((x0 + x1) / 2, (y0 + y1) / 2, 4.5, 2.6, 1.7)], 7.2)
    front = min(q[2] for q in wings if q[0] <= door <= q[1])
    with p.moved(door, front, 180):
        p.box(-5, 5, -1, 1.0, 0, 5.6, trim)
        p.box(-5.15, 5.15, -1.1, 1.15, 5.6, 5.8, "Concrete")
        with p.moved(0, 1.0):
            glazing(p, -3.8, 3.8, 0.1, 3.3, 1.27, bars=(2.5,))
            doors(p, 0, 4)
            canopy(p, -4.4, 4.4, 4.5, 3.4, (-3.7, 3.7), "PaintWhite", accent, 0.4)
            p.text(words, 0, 0.03, 4.8, min(0.8, 15.5 / len(words)), "PaintNavy", 0.05)
    with p.moved(*sign, 180):
        monument(p, words, 5.0, sub="HAVE A SAFE SUMMER")
    playground(p, (x0 + x1) / 2, max(q[3] for q in (*wings, gym)) + 12)
    p.done()
    put("Blocks" + name, x, y, CURB)
    clear(x, y, 0, door - 6, door + 6, front - 12, front)
    clear(x, y, 0, (x0 + x1) / 2 - 11, (x0 + x1) / 2 + 11, max(q[3] for q in (*wings, gym)) + 4, max(q[3] for q in (*wings, gym)) + 20)


def playground(p, x, y):
    """Swings, a tower with a slide, and monkey bars on wood chips."""
    p.box(x - 10, x + 10, y - 6.5, y + 6.5, 0, 0.06, "Mulch")
    for a in (-8.5, -4.5):
        for s in (-1, 1):
            p.tube((x + a, y + s * 1.3, 0), (x + a, y, 2.7), 0.05, "PaintBlue", sides=8)
    p.tube((x - 8.5, y, 2.7), (x - 4.5, y, 2.7), 0.05, "PaintBlue", sides=8)
    for a in (-7.6, -6.5, -5.4):
        for s in (-0.22, 0.22):
            p.tube((x + a + s, y, 0.55), (x + a + s, y, 2.7), 0.012, "MetalSteel", sides=5)
        p.box(x + a - 0.25, x + a + 0.25, y - 0.1, y + 0.1, 0.5, 0.55, "Rubber")
    for a in (0, 1.8):
        for b in (-0.9, 0.9):
            p.box(x + a - 0.06, x + a + 0.06, y + b - 0.06, y + b + 0.06, 0, 3.0, "PaintGreen")
    p.box(x - 0.1, x + 1.9, y - 1.0, y + 1.0, 1.45, 1.55, "Wood")
    for b, c in ((-1.2, 0), (0, 1.2)):
        z0, z1 = (3.0, 3.8) if b < 0 else (3.8, 3.0)
        quad(p, [(x - 0.3, y + b, z0), (x + 2.1, y + b, z0), (x + 2.1, y + c, z1), (x - 0.3, y + c, z1)], "PaintRed", 0.05)
    quad(p, [(x + 1.9, y - 0.35, 1.5), (x + 4.6, y - 0.35, 0.25), (x + 4.6, y + 0.35, 0.25), (x + 1.9, y + 0.35, 1.5)], "PaintGold", 0.06)
    for b in (-0.38, 0.38):
        quad(p, [(x + 1.9, y + b, 1.5), (x + 4.6, y + b, 0.25), (x + 4.6, y + b, 0.5), (x + 1.9, y + b, 1.75)], "PaintGold", 0.04)
    for a in (6.2, 9.2):
        for b in (-0.5, 0.5):
            p.tube((x + a, y + b, 0), (x + a, y + b, 2.1), 0.04, "PaintRed", sides=7)
    for b in (-0.5, 0.5):
        p.tube((x + 6.2, y + b, 2.1), (x + 9.2, y + b, 2.1), 0.04, "PaintRed", sides=7)
    for i in range(9):
        p.tube((x + 6.4 + i * 0.33, y - 0.5, 2.1), (x + 6.4 + i * 0.33, y + 0.5, 2.1), 0.02, "MetalSteel", sides=6)


def middle_school(Site, put):
    """An old three-floor brick school by the street, with newer wings and a big gym behind it."""
    x, y = -100, -400
    p = Site("BlocksMiddleSchool")
    brick, trim = "BrickBrown", "PaleCream"
    old = lambda w, skip=(): [q for f in (1.3, 5.2, 9.1) for q in row(w, f, 2.6, 2.4, 3.7, "triple", skip if f < 2 else ())]
    kw = dict(frame="PaintWhite", trim=trim)
    mass(p, 42, 63, -52, 26, 13.2, "BrickRed", old(21), old(21), old(77), old(77, ((-5.5, 5.5),)), bands=((0, 1.0, "StoneTan"), (4.3, 4.6, trim), (12.2, 12.5, trim)), cap=trim, **kw)
    with p.moved(63, -13, -90):  # the old front door, facing the street
        p.box(-5, 5, -0.3, 1.2, 0, 14.4, "BrickRed")
        p.box(-5.2, 5.2, -0.5, 1.4, 14.4, 14.8, trim)
        profile(p, [(-3.2, 14.8), (3.2, 14.8), (0, 16.6)], 0.4, 1.2, trim)
        with p.moved(0, 1.2):
            p.box(-3.2, 3.2, 0, 0.25, 0, 4.6, trim)
            for a in (-2.6, 2.6):
                p.tube((a, 0.75, 0.9), (a, 0.75, 4.1), 0.28, trim, 0.24, 14)
                p.box(a - 0.4, a + 0.4, 0.3, 1.15, 0, 0.9, "StoneTan")
            p.box(-3.4, 3.4, 0, 1.25, 4.1, 4.7, trim)
            with p.moved(0, 0.25):
                doors(p, 0, 3)
            for z in (5.6, 9.4):
                for a in (-2.2, 0, 2.2):
                    p.box(a - 0.8, a + 0.8, 0, 0.05, z - 0.1, z + 2.5, trim)
                    p.box(a - 0.7, a + 0.7, 0.05, 0.07, z, z + 2.4, "PaneDark")
                    p.box(a - 0.7, a + 0.7, 0.07, 0.09, z + 1.15, z + 1.22, "PaintWhite")
            p.text("PINE LAKE MIDDLE SCHOOL", 0, 0.02, 13.2, 0.62, trim, 0.05)
            steps(p, 6.0, 0.6, 4, y=1.2)
    new = lambda w, skip=(): row(w, 1.2, 3.2, 2.0, 5.0, "triple", skip) + row(w, 5.1, 3.2, 2.0, 5.0, "triple")
    bands = ((0, 0.8, "Concrete"), (4.0, 4.3, trim))
    mass(p, -31, 9, -30, 30, 8.4, brick, new(40), [], new(60), new(60, ((-14, 14),)), bands=bands, cap=trim)
    mass(p, -20, 32, -59, -30, 8.4, brick, [], new(52), new(29), new(29), bands=bands, cap=trim)
    mass(p, 9, 42, -8, -2, 4.0, brick, row(33, 1.0, 2.2, 1.8, 3.4), row(33, 1.0, 2.2, 1.8, 3.4), bands=bands[:1], cap=trim)  # glassed-in link
    high = lambda w: row(w, 7.4, 4.0, 1.5, 7.5, "triple")
    mass(p, -57, -6, 30, 68, 10.8, brick, high(51), high(51), high(38), high(38), bands=((0, 0.8, "Concrete"), (6.6, 6.9, trim)), cap=trim)  # gym
    vents(p, [(-20, 0, 4, 2.4, 1.6), (0, 0, 4, 2.4, 1.6), (-20, 18, 4, 2.4, 1.6), (-8, -44, 4, 2.4, 1.6), (18, -44, 4, 2.4, 1.6)], 7.8)
    vents(p, [(-44, 49, 5, 3, 1.8), (-20, 49, 5, 3, 1.8)], 10.2)
    vents(p, [(52, -34, 4, 2.4, 1.6), (52, 10, 4, 2.4, 1.6)], 12.6)
    with p.moved(-31, -10, 90):
        glazing(p, -4, 4, 0.1, 3.4, 1.6, bars=(2.5,))
        doors(p, 0, 4)
        canopy(p, -4.6, 4.6, 4, 3.5, (-4, 4), "PaintWhite", "PaintNavy", 0.4)
    with p.moved(70, 6, -90):
        monument(p, "PINE LAKE MIDDLE SCHOOL", 5.4)
    p.done()
    put("BlocksMiddleSchool", x, y, CURB)
    clear(x, y, 0, 63, 80, -18, -8)
    clear(x, y, 0, -37, -31, -15, -5)


def schools(Site, put):
    low_school(Site, put, "SchoolTamarack", "TAMARACK SCHOOL", 417, 762, ((-47, 24, -14, 12),), (22, 47, -13, 14), -8, (12, -22), "PaleGold", "PaleWhite", "PaintGreen")
    low_school(Site, put, "SchoolBirch", "BIRCH GROVE SCHOOL", -819, -270, ((-43, 17, -22, 3),), (16, 43, -20, 22), -14, (6, -33), "BrickOrange", "PaleCream", "PaintBlue")
    low_school(Site, put, "SchoolMill", "MILL STREET SCHOOL", 814, -279, ((-13, 40, -10, 5),), (-39, -13, -10, 15), 2, (18, -20), "PaleTaupe", "PaleWhite", "PaintRed")
    middle_school(Site, put)


# ---------- downtown civic buildings ----------
def library(Site, put):
    """A low modern library around a tall reading room, facing the street to the west."""
    x, y = 15, 94
    p = Site("BlocksLibrary")
    wall, trim = "BrickOrange", "Concrete"
    tall = lambda w, skip=(): row(w, 0.9, 1.5, 3.0, 3.0, "pair", skip)
    mass(p, -23, 23, -21, 21, 5.2, wall, tall(46), tall(46), tall(41.4, ((-7, 7),)), tall(41.4), bands=((0, 0.6, "StoneTan"), (4.4, 4.6, trim)), cap="MetalDark")
    for a in (-8, 8):  # reading room: a glass box under a four-sided roof
        p.box(-10.5, 10.5, a - 0.2, a + 0.2, 4.6, 8.4, wall)
    for a in (-10.5, 10.5):
        with p.moved(a, 0, 90 if a < 0 else -90):
            glazing(p, -7.6, 7.6, 5.2, 8.2, 1.9, bars=(6.7,))
    for turn, reach, half in ((0, 9.4, 12.0), (180, 9.4, 12.0), (90, 12.0, 9.4), (-90, 12.0, 9.4)):
        with p.moved(0, 0, turn):
            k = 2.6 if reach == 9.4 else 0.0
            quad(p, [(half, reach, 8.4), (-half, reach, 8.4), (-k, 0, 12.2), (k, 0, 12.2)][::-1], "RoofDark", 0.15)
    p.box(-11.9, 11.9, -9.3, 9.3, 8.15, 8.35, "PaintWhite")
    with p.moved(-23, 0, 90):
        p.box(-6.5, 6.5, -1, 1.6, 0, 6.4, "StoneTan")
        p.box(-6.7, 6.7, -1.1, 1.8, 6.4, 6.6, trim)
        with p.moved(0, 1.6):
            glazing(p, -4.5, 4.5, 0.1, 4.4, 1.5, bars=(2.6,))
            doors(p, 0, 2)
            p.text("PUBLIC LIBRARY", 0, 0.03, 5.45, 0.95, "PaintBlack", 0.06)
            canopy(p, -3.2, 3.2, 2.4, 2.8, (), "MetalDark", None, 0.2)
        p.box(-9.6, -8.6, 2.2, 3.0, 0.06, 1.35, "PaintNavy", 0.04)  # book drop
        for a in (7.6, 8.4, 9.2):
            p.tube((a, 2.4, 0), (a, 2.4, 0.85), 0.025, "MetalSteel", sides=7)  # bike rack
            p.tube((a, 3.4, 0), (a, 3.4, 0.85), 0.025, "MetalSteel", sides=7)
            p.tube((a, 2.4, 0.85), (a, 3.4, 0.85), 0.025, "MetalSteel", sides=7)
    vents(p, [(-17, -15, 3, 2, 1.3), (17, 15, 3, 2, 1.3), (17, -15, 3, 2, 1.3)], 4.6)
    p.done()
    put("BlocksLibrary", x, y, CURB)
    clear(x, y, 0, -33, -23, -8, 8)


def post_office(Site, put):
    """1930s public building: buff stone below, brick above, tall windows and a plain stone front."""
    x, y = 8, -127
    p = Site("BlocksPostOffice")
    wall, stone = "BrickRed", "PaleCream"
    tall = lambda w, skip=(): row(w, 1.9, 1.5, 3.3, 3.2, "pair", skip)
    kw = dict(frame="PaintWhite", trim=stone, cap=stone, bands=((0, 1.2, "StoneTan"), (6.2, 6.7, stone)))
    mass(p, -15, 8, -14, 14, 7.4, wall, tall(23), tall(23), tall(27.4, ((-3, 3),)), tall(27.4), **kw)
    mass(p, 8, 18, -9, 7, 4.6, wall, [], [], [], [], cap=stone, bands=((0, 1.2, "StoneTan"),))
    with p.moved(-15, 0, 90):
        p.box(-3.4, 3.4, 0, 0.45, 0, 8.2, stone)
        p.box(-3.7, 3.7, -0.3, 0.6, 8.2, 8.5, stone)
        with p.moved(0, 0.45):
            doors(p, 0, 2, z=0.45)
            glazing(p, -1.2, 1.2, 3.0, 5.0, 1.2, frame="PaintGold")
            for a in (-2.0, 2.0):
                p.box(a - 0.35, a + 0.35, 0, 0.14, 0.5, 5.6, stone)
                p.box(a - 0.12, a + 0.12, 0.14, 0.34, 2.6, 3.1, "LampGlow")
            p.text("POST OFFICE", 0, 0.02, 6.5, 0.8, "PaintBlack", 0.05)
        steps(p, 4.4, 0.55, 4, y=0.45)
        for a in (-5.0, -5.9):  # mailboxes at the curb
            p.box(a - 0.3, a + 0.3, 3.2, 3.8, 0.2, 1.1, "PaintBlue", 0.03)
            p.tube((a - 0.3, 3.5, 1.1), (a + 0.3, 3.5, 1.1), 0.3, "PaintBlue", sides=16)
    with p.moved(18, -1, -90):  # loading dock
        p.box(-5, 5, 0, 1.8, 0, 1.1, "Concrete")
        for a in (-2.6, 2.6):
            p.box(a - 1.5, a + 1.5, 0, 0.05, 1.1, 3.9, "MetalSteel")
        p.box(-5.2, 5.2, 0, 2.6, 4.0, 4.15, "MetalDark")
    vents(p, [(-6, -6, 3, 2, 1.3), (0, 6, 3, 2, 1.3)], 6.8)
    p.done()
    put("BlocksPostOffice", x, y, CURB)
    clear(x, y, 0, -27, -15, -6, 7)


# ---------- the fairgrounds ----------
def fairgrounds(Site, put):
    x, y = 610, 1510
    p = Site("BlocksFairgrounds")
    # The big hall: a metal arena with a low shingled front.
    with p.moved(34, -34, 180):
        nave(p, 62, 60, 7.0, 6.2, "SidingWhite", "MetalSteel", "Concrete", 0.6)
        p.box(-22, 22, 0, 4.5, 0, 4.0, "StoneTan")
        quad(p, [(-23, 5.4, 3.7), (23, 5.4, 3.7), (23, -0.2, 5.8), (-23, -0.2, 5.8)], "MetalGreen", 0.15)
        with p.moved(0, 4.5):
            glazing(p, -6, 6, 0.1, 3.0, 1.5, bars=(2.45,))
            doors(p, 0, 6)
            for q in row(44, 1.0, 2.0, 1.4, 5, "pair", ((-7.5, 7.5),)):
                p.box(q[0] - 1.1, q[0] + 1.1, 0, 0.05, 0.95, 2.6, "PaintWhite")
                p.box(q[0] - 1.0, q[0] + 1.0, 0.05, 0.07, 1.05, 2.5, "PaneDark")
        p.text("COUNTY FAIR ARENA", 0, 0.03, 8.3, 1.9, "PaintGreen", 0.10)
        for s in (-1, 1):
            def bay(a):
                p.box(a - 2.2, a + 2.2, 0, 0.08, 0, 4.4, "MetalWhite")
                for z in (1.1, 2.2, 3.3):
                    p.box(a - 2.2, a + 2.2, 0.08, 0.1, z, z + 0.05, "MetalDark")
            along(p, 62, 60, s, 3, bay, 6, 6)
    # Show barns: long, white and open along the sides.
    for bx, by, turn, w, d, words in ((-51, 6, -28, 15, 44, "CATTLE"), (-79, -45, -30, 12, 52, "HORSES"), (8, 60, 60, 17, 40, "POULTRY & RABBITS")):
        with p.moved(bx, by, turn):
            with p.moved(0, d / 2):
                for a in (-w / 2, w / 2 - 0.2):
                    p.box(a, a + 0.2, -d, 0, 0, 1.2, "SidingWhite")
                    for i in range(int(d // 4) + 1):
                        b = -d + 0.1 + i * (d - 0.2) / int(d // 4)
                        p.box(a, a + 0.2, b - 0.1, b + 0.1, 1.2, 3.7, "PaintWhite")
                for b in (-d, -0.15):
                    p.wall(-w / 2, w / 2, 0, 3.6, b, b + 0.15, [(-2, 2, 0, 3.2)], "SidingWhite")
                    profile(p, [(-w / 2, 3.6), (w / 2, 3.6), (0, 3.6 + w * 0.24)], b, b + 0.15, "SidingWhite")
                for s in (-1, 1):
                    k = 0.48
                    quad(p, [(s * (w / 2 + 0.7), 0.7, 3.6 - 0.7 * k), (0, 0.7, 3.6 + w * 0.24), (0, -d - 0.7, 3.6 + w * 0.24), (s * (w / 2 + 0.7), -d - 0.7, 3.6 - 0.7 * k)][::s], "MetalGreen", 0.08)
                p.text(words, 0, 0.02, 4.6, min(1.0, 11 / len(words)), "PaintGreen", 0.05)
    for a, b, turn, words, c in ((62, 62, 90, "CHEESE CURDS", "PaintGold"), (62, 76, 90, "LEMONADE", "PaintRed"), (5, 76, 180, "TICKETS", "PaintBlue")):  # stands
        with p.moved(a, b, turn):
            p.box(-3, 3, -3, 0, 0, 1.1, "SidingWhite")
            p.box(-3, 3, -3, -2.8, 1.1, 2.9, "SidingWhite")
            for s in (-3, 2.85):
                p.box(s, s + 0.15, -3, 0, 1.1, 2.9, "SidingWhite")
            p.box(-3.2, 3.2, -3.2, 0.2, 2.9, 3.1, "PaintWhite")
            p.box(-2.9, 2.9, 0.1, 0.2, 3.1, 4.0, c)
            p.text(words, 0, 0.21, 3.55, 0.55, "PaintWhite", 0.02)
            for i in range(8):
                quad(p, [(-3 + i * 0.75, 0, 2.9), (-2.25 + i * 0.75, 0, 2.9), (-2.25 + i * 0.75, 1.3, 2.35), (-3 + i * 0.75, 1.3, 2.35)][::-1], c if i % 2 else "PaintWhite", 0.03)
    p.done()
    put("BlocksFairgrounds", x, y, CURB)
    clear(x, y, 0, 0, 68, -52, 32)


# ---------- sports ----------
def oval(cx, cy, straight, r, n=24):
    out = []
    for s in (1, -1):
        for i in range(n + 1):
            a = math.pi * i / n + (0 if s > 0 else math.pi)
            out.append((cx + math.cos(a) * r, cy + s * straight / 2 + math.sin(a) * r))
    return Polygon(out)


def stadium(Site, put, KIT, MATS):
    """Football field inside a running track, south of the high school. Runs north to south."""
    x, y = -1744, -1006
    r = antigo_town.Raw("BlocksTrack", MATS)
    field = oval(0, 0, 84.4, 34.5)
    r.flat(oval(0, 0, 84.4, 43.5).difference(field), 0.03, "TrackRed")
    line = lambda x0, x1, y0, y1: r.face([(x0, y0, 0.045), (x1, y0, 0.045), (x1, y1, 0.045), (x0, y1, 0.045)], [(0, 0)] * 4, "PaintWhite")
    for i in range(1, 8):  # lanes
        q = oval(0, 0, 84.4, 34.5 + i * 1.12)
        r.flat(q.difference(oval(0, 0, 84.4, 34.44 + i * 1.12)), 0.045, "PaintWhite")
    w, half = 24.4, 45.7
    for i in range(21):
        b = -half + i * 4.572
        line(-w, w, b - 0.06, b + 0.06)
    for b in (-half - 9.14, half + 9.14):
        line(-w, w, b - 0.12, b + 0.12)
    for a in (-w, w):
        line(a - 0.12, a + 0.12, -half - 9.14, half + 9.14)
    for i in range(100):
        for a in (-w + 0.3, -8.5, 7.9, w - 0.9):
            line(a, a + 0.6, -half + i * 0.9144 - 0.05, -half + i * 0.9144 + 0.05)
    r.done(KIT, (0, 0))
    put("BlocksTrack", x, y, CURB)

    p = Site("BlocksStadium")
    for s in (-1, 1):  # goalposts
        b = s * (half + 9.14)
        p.tube((0, b + s * 1.8, 0), (0, b + s * 1.8, 3.05), 0.1, "PaintGold", sides=10)
        p.tube((0, b + s * 1.8, 3.05), (0, b, 3.05), 0.08, "PaintGold", sides=8)
        p.tube((-3.55, b, 3.05), (3.55, b, 3.05), 0.08, "PaintGold", sides=8)
        for a in (-3.55, 3.55):
            p.tube((a, b, 3.05), (a, b, 9.1), 0.06, "PaintGold", sides=8)
    for s, rows, wide in ((-1, 14, 62), (1, 7, 40)):  # stands: home on the west side
        for i in range(rows):
            a = s * (46.5 + i * 0.78)
            z = 0.9 + i * 0.36
            q = sorted((a, a + s * 0.30))
            p.box(*q, -wide / 2, wide / 2, z, z + 0.05, "MetalSteel")
            q = sorted((a + s * 0.30, a + s * 0.78))
            p.box(*q, -wide / 2, wide / 2, z - 0.40, z - 0.36, "MetalSteel")
        top, z = s * (46.5 + rows * 0.78), 0.9 + rows * 0.36
        for i in range(int(wide // 6) + 1):
            b = -wide / 2 + i * wide / int(wide // 6)
            p.tube((s * 46.5, b, 0.45), (top, b, z - 0.45), 0.05, "MetalDark", sides=6)
            p.tube((top, b, 0), (top, b, z + 0.7), 0.05, "MetalDark", sides=6)
            p.tube((s * (46.5 + rows * 0.39), b, 0), (s * (46.5 + rows * 0.39), b, z / 2 - 0.1), 0.05, "MetalDark", sides=6)
        for h in (0.25, 0.7):
            p.tube((top, -wide / 2, z + h), (top, wide / 2, z + h), 0.03, "MetalDark", sides=6)
    p.box(-62.5, -58.5, -8, 8, 6.0, 8.8, "SidingWhite")  # press box
    p.box(-62.8, -58.0, -8.3, 8.3, 8.8, 9.0, "PaintRed")
    p.box(-58.5, -58.44, -7.6, 7.6, 7.1, 8.2, "PaneDark")
    for b in (-7, 0, 7):
        p.tube((-61.8, b, 0), (-61.8, b, 6.0), 0.1, "MetalDark", sides=8)
    for a in (-56, 56):
        for b in (-38, 38):  # floodlights
            p.tube((a * 1.16, b, 0), (a * 1.16, b, 22), 0.22, "MetalSteel", 0.13, 10)
            e = a * 1.16 - math.copysign(0.25, a)
            for z in (20.6, 21.6):
                p.box(e - 0.06, e + 0.06, b - 2.2, b + 2.2, z - 0.05, z + 0.05, "MetalDark")
                for c in (-1.9, -1.1, -0.3, 0.5, 1.3):
                    p.box(e - 0.2, e + 0.2, b + c, b + c + 0.55, z + 0.06, z + 0.55, "MetalWhite")
    with p.moved(0, 82, 180):  # scoreboard at the north end, facing the field
        for a in (-3, 3):
            p.box(a - 0.15, a + 0.15, -0.3, 0, 0, 3.2, "MetalDark")
        p.box(-4.6, 4.6, -0.4, 0, 3.0, 7.0, "PaintBlack")
        p.text("LUMBERJACKS", 0, 0.01, 6.3, 0.95, "PaintWhite", 0.02)
        p.text("HOME", -2.9, 0.01, 5.2, 0.45, "PaintWhite", 0.02)
        p.text("GUEST", 2.9, 0.01, 5.2, 0.45, "PaintWhite", 0.02)
        for a, words in ((-2.9, "21"), (0, "4:32"), (2.9, "14")):
            p.text(words, a, 0.01, 4.2, 0.95, "PaintGold", 0.02)
    p.done()
    put("BlocksStadium", x, y, CURB)
    clear(x, y, 0, -68, 68, -88, 86)


def ballfields(Site, put, KIT, MATS):
    """One baseball diamond, used on several of the mapped fields. Home plate is at 0,0 and the field opens toward +Y."""
    r = antigo_town.Raw("BlocksInfield", MATS)
    dirt = Polygon([(0, -3.5), (24, 20)] + [(29 * math.sin(a), 18.4 + 29 * math.cos(a)) for a in [math.radians(80 - i * 8) for i in range(21)]] + [(-24, 20)])
    grass = Polygon([(0, 3.5), (15.9, 19.4), (0, 35.3), (-15.9, 19.4)]).difference(Polygon([(2.6 * math.cos(math.tau * i / 16), 18.4 + 2.6 * math.sin(math.tau * i / 16)) for i in range(16)]))
    r.flat(dirt.difference(grass), 0.03, "Infield")
    for a, b in ((0, 0), (19.4, 19.4), (0, 38.8), (-19.4, 19.4), (0, 18.4)):
        r.face([(a - 0.25, b, 0.05), (a, b - 0.25, 0.05), (a + 0.25, b, 0.05), (a, b + 0.25, 0.05)], [(0, 0)] * 4, "PaintWhite")
    for s in (-1, 1):
        q = [(s * 0.3, 0.3), (s * 0.3 + 0.08, 0.3), (s * 48 + 0.08, 48), (s * 48, 48)]
        r.face([(*v, 0.045) for v in q], [(0, 0)] * 4, "PaintWhite")
    r.done(KIT, (0, 0))
    p = Site("BlocksBackstop")
    for turn in (-50, 0, 50):
        with p.moved(-8.5 * math.sin(math.radians(turn)) * -1, -8.5 * math.cos(math.radians(turn)), turn):
            for a in (-4, 0, 4):
                p.tube((a, 0, 0), (a, 0, 5.5), 0.05, "MetalSteel", sides=7)
            for i in range(12):
                p.box(-4, 4, -0.012, 0.012, 0.05 + i * 0.49, 0.075 + i * 0.49, "MetalSteel")
            for i in range(17):
                p.box(-4 + i * 0.5 - 0.012, -4 + i * 0.5 + 0.012, -0.012, 0.012, 0, 5.5, "MetalSteel")
    for s in (-1, 1):  # dugouts
        with p.moved(s * 15, 4, 45 * s):
            p.box(-4.5, 4.5, -1.2, -1.0, 0, 2.3, "Concrete")
            for a in (-4.5, 4.3):
                p.box(a, a + 0.2, -1.0, 1.0, 0, 2.3, "Concrete")
            p.box(-4.8, 4.8, -1.5, 1.4, 2.3, 2.45, "PaintGreen")
            p.box(-4, 4, -0.9, -0.5, 0.42, 0.48, "Wood")
    p.done()
    for x, y, turn in ((847, 208, 0), (786, 346, -45), (-1530, -1146, 45), (-311, 814, 0), (-251, 918, 0)):
        for n in ("BlocksInfield", "BlocksBackstop"):
            put(n, x, y, CURB, turn)


# ---------- putting it in the town ----------
def clear(x, y, turn, x0, x1, y0, y1):
    a, b = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    CLEAR.append(Polygon([(x + u * a - v * b, y + u * b + v * a) for u, v in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]))


# Middle and reach of the mapped outlines that these buildings replace.
SITES = ((1130, 150, 75), (-1690, -772, 75), (-1844, -751, 20), (-46.5, -130, 16), (730, 451, 14), (532, -193, 12), (565, -200, 14), (331, 1416, 16), (-1773, -44, 16), (86, -1140, 16),
         (418, 761, 12), (-813, -276, 12), (807, -279, 12), (837, -259, 6), (-112, -393, 15), (-48, -412, 12), (15, 97, 12), (6, -126, 10),
         (644, 1508, 15), (559, 1516, 12), (531, 1466, 12), (622, 1571, 9), (608, 1587, 8), (677, 1565, 8), (681, 1587, 8))


def replaces(g):
    c = g.centroid
    return any(math.dist((c.x, c.y), (x, y)) < r for x, y, r in SITES)


def materials(textured, plain):
    textured("TrackRed", "Asphalt", 6.0, (0.62, 0.17, 0.12))
    textured("Infield", "Soil", 4.0, (1.0, 0.72, 0.50))
    for n, c in {"Blue": (0.015, 0.05, 0.22), "Ruby": (0.22, 0.01, 0.02), "Amber": (0.42, 0.20, 0.03), "Green": (0.02, 0.13, 0.06)}.items():
        plain("Glass" + n, c, 0.12)


def walks():
    """Paths and drives, laid before the ground is cut: (material, shape)."""
    s = antigo_town.strip
    bend = lambda *pts, wide: LineString(pts).buffer(wide / 2, cap_style="flat", join_style="mitre")
    return (("Concrete", s((-33, -130), (-20, -130), 2.4)), ("Concrete", s((741, 445.6), (755, 445.6), 2.0)), ("Concrete", s((532, -175), (532, -151), 3.4)),
            ("Concrete", s((554, -172), (554, -151), 2.0)), ("Concrete", s((79, -1158), (79, -1181), 2.6)), ("Concrete", s((326, 1408), (326, 1398), 4.0)),
            ("Concrete", s((-1777, -54), (-1777, -104), 3.0)), ("Lot", s((-1790, -72), (-1764, -72), 16)),
            ("Concrete", s((-10, 94), (-21, 94), 5.0)), ("Concrete", s((-9, -127), (-20, -127), 4.0)), ("Concrete", s((-36, -413), (-21, -413), 5.0)),
            ("Concrete", s((409, 748), (409, 735), 6.0)), ("Concrete", s((-833, -292), (-833, -310), 6.0)), ("Concrete", s((816, -289), (816, -305), 6.0)),
            ("Lot", bend((1126, 138), (1137, 142), (1163, 133), (1184, 130), wide=9)), ("Lot", bend((1206, 178), (1203, 168), (1196, 150), wide=10)),  # hospital doors
            ("Concrete", s((-1710, -810), (-1717, -864), 5.0)), ("Concrete", s((-1657, -802), (-1662, -860), 3.0)),
            ("Gravel", s((585, 1466), (695, 1466), 16)), ("Gravel", s((598, 1470), (598, 1592), 7)), ("Gravel", s((600, 1550), (668, 1590), 8)))


def build(Part, put, KIT, MATS):
    Site = site_class(Part)
    for make in (hospital, high_school, stone_church, wood_church, brick_church, aframe_church, country_church, fifties_church, schools, library, post_office, fairgrounds):
        make(Site, put)
    stadium(Site, put, KIT, MATS)
    ballfields(Site, put, KIT, MATS)


def tidy_spots(spots):
    """Takes away trees, cars and lamps that would stand in a doorway or drive."""
    movable = ("Tree", "Pine", "RedPine", "Shrub", "Car", "LotLight")
    return [q for q in spots if not (q[0].startswith(movable) and any(g.distance(Point(q[1], q[2])) < 1.2 for g in CLEAR))]
