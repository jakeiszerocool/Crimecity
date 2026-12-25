"""Hand-built factories, mills and warehouses, plus the trucks at their docks.

Each keeps its mapped outline. What it makes, its name, its fronts, stacks and tanks are made up.
Drawn the same way as antigo_civic.py: a wall is drawn at y = 0 facing +Y, then moved into place.
"""
import math

import bmesh
import mapbox_earcut
import numpy as np
from shapely.geometry import Polygon

import antigo_civic as civic
from antigo import profile, quad

# name: middle of the mapped outline
WHERE = {"glove": (532, 344), "potato": (-114, 1443), "freight": (35, 2652), "millwork": (-206, 1789), "castings": (-386, 1557), "packaging": (143, 2689),
         "feed": (-145, -746), "truss": (-1442, 1633), "dairy": (-708, 1315), "cellar": (-829, 1450), "machine": (976, 2543)}
OUTLINE = {}  # name: corner points, counterclockwise, measured from the middle


def claims(g):
    """True if this mapped building is hand-built here. Remembers its outline."""
    c = g.centroid
    for name, at in WHERE.items():
        if math.dist((c.x, c.y), at) < 6:
            q = [(x - at[0], y - at[1]) for x, y in g.simplify(0.8).exterior.coords[:-1]]
            OUTLINE[name] = q if g.exterior.is_ccw else q[::-1]
            return True
    return False


# ---------- the shell ----------
def sides(pts):
    """Every wall as (length, middle x, middle y, turn)."""
    out = []
    for a, b in zip(pts, pts[1:] + pts[:1]):
        L = math.dist(a, b)
        out.append((L, (a[0] + b[0]) / 2, (a[1] + b[1]) / 2, math.degrees(math.atan2(-(b[0] - a[0]), b[1] - a[1])) - 90))
    return out


FACING = {"N": 0, "W": 90, "S": 180, "E": -90}


def facing(pts, way):
    """The walls that look north, south, east or west, longest first."""
    return sorted((s for s in sides(pts) if abs((s[3] - FACING[way] + 180) % 360 - 180) < 40), reverse=True)


def deck(p, shape, z, mat):
    """A flat roof or slab of any outline."""
    for g in getattr(shape, "geoms", [shape]):
        rings = [np.array(r.coords)[:-1, :2] for r in (g.exterior, *g.interiors)]
        pts = np.vstack(rings)
        t = bmesh.new()
        v = [t.verts.new((x, y, z)) for x, y in pts]
        for i, j, k in mapbox_earcut.triangulate_float64(pts, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3):
            a, b, c = pts[i], pts[j], pts[k]
            up = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            if abs(up) > 1e-6:
                t.faces.new((v[i], v[j], v[k]) if up > 0 else (v[i], v[k], v[j]))
        for q in [q for q in t.verts if not q.link_faces]:
            t.verts.remove(q)
        p._take(t, mat)


def shell(p, pts, h, wall, base="Concrete", base_h=0.9, bands=(), cap="Concrete", roof="Lot", each=None):
    """Outside walls, a flat roof with a low edge, and each(length) drawn on every wall."""
    g = Polygon(pts)
    deck(p, g.buffer(-0.2, join_style="mitre"), h - 0.6, roof)
    deck(p, g.buffer(0.14, join_style="mitre").difference(g.buffer(-0.4, join_style="mitre")), h + 0.12, cap)
    for L, x, y, turn in sides(pts):
        with p.moved(x, y, turn):
            p.box(-L / 2 + 0.004, L / 2 - 0.004, -0.3, 0, 0, h, wall)  # a hair short, so two walls never share a face at a corner
            p.box(-L / 2 - 0.1, L / 2 + 0.1, -0.05, 0.12, h - 0.18, h + 0.12, cap)
            p.box(-L / 2 - 0.06, L / 2 + 0.06, -0.05, 0.07, 0, base_h, base)
            for z0, z1, mat in bands:
                p.box(-L / 2 - 0.05, L / 2 + 0.05, -0.05, 0.05, z0, z1, mat)
            if each and L > 4:
                each(L)


# ---------- things on walls ----------
def spread(L, gap, edge=1.5):
    n = max(1, int((L - 2 * edge) // gap))
    return [(-L / 2 + edge) + (L - 2 * edge) * (i + 0.5) / n for i in range(n)]


def sash(p, x, z, w, h, frame="MetalDark", sill="Concrete", cols=4, rows=3):
    """Factory window: small panes in a steel grid."""
    p.box(x - w / 2, x + w / 2, 0, 0.03, z, z + h, "PaneDark")
    for i in range(cols + 1):
        a = x - w / 2 + w * i / cols
        p.box(a - 0.03, a + 0.03, 0, 0.07, z, z + h, frame)
    for i in range(rows + 1):
        b = z + h * i / rows
        p.box(x - w / 2, x + w / 2, 0, 0.06, b - 0.03, b + 0.03, frame)
    p.box(x - w / 2 - 0.15, x + w / 2 + 0.15, 0, 0.14, z - 0.16, z - 0.03, sill)


def roll(p, x, w=3.8, h=4.2, mat="MetalSteel", frame="MetalDark"):
    p.box(x - w / 2 - 0.14, x + w / 2 + 0.14, 0, 0.12, 0, h + 0.14, frame)
    p.box(x - w / 2, x + w / 2, 0.1, 0.14, 0.03, h, mat)
    for i in range(1, 7):
        p.box(x - w / 2, x + w / 2, 0.14, 0.155, h * i / 7 - 0.02, h * i / 7 + 0.02, frame)
    for s in (-1, 1):
        a = x + s * (w / 2 + 0.45)
        p.tube((a, 0.7, 0), (a, 0.7, 1.05), 0.09, "PaintGold", sides=10)


def entry(p, x, frame="MetalDark"):
    """A plain steel door with a lamp and a little roof."""
    p.box(x - 0.6, x + 0.6, 0, 0.09, 0, 2.3, frame)
    p.box(x - 0.5, x + 0.5, 0.08, 0.12, 0.03, 2.2, "MetalSteel")
    p.box(x + 0.32, x + 0.4, 0.12, 0.2, 1.0, 1.06, "Chrome")
    p.box(x - 0.9, x + 0.9, 0, 1.0, 2.5, 2.6, frame)
    p.box(x - 0.12, x + 0.12, 0, 0.18, 2.75, 2.95, "LampGlow")


def dock(p, x, number, seal="Rubber"):
    """A loading dock with its door at truck-bed height."""
    p.box(x - 1.3, x + 1.3, 0.02, 0.05, 1.25, 4.0, "MetalWhite")
    for z in (1.9, 2.6, 3.3):
        p.box(x - 1.3, x + 1.3, 0.05, 0.065, z, z + 0.03, "MetalDark")
    for a, b in ((x - 1.75, x - 1.3), (x + 1.3, x + 1.75)):
        p.box(a, b, 0, 0.5, 1.2, 4.0, seal)
    p.box(x - 1.75, x + 1.75, 0, 0.5, 4.0, 4.55, seal)
    p.box(x - 1.3, x + 1.3, 0.0, 0.16, 0.95, 1.25, "MetalSteel")
    for s in (-1, 1):
        p.box(x + s * 1.0 - 0.13, x + s * 1.0 + 0.13, 0, 0.28, 0.55, 1.05, "Rubber")
    p.box(x - 0.35, x + 0.35, 0, 0.06, 4.75, 5.35, "PaintWhite")
    p.text(str(number), x, 0.065, 5.05, 0.5, "PaintBlack", 0.01)


def piers(p, L, h, mat, gap=6.0, w=0.7, out=0.22):
    n = max(1, round(L / gap))
    for i in range(n + 1):
        x = -L / 2 + L * i / n
        p.box(max(-L / 2, x - w / 2), min(L / 2, x + w / 2), 0, out, 0, h - 0.35, mat)


def name_board(p, words, x, z, size, ink="PaintWhite", board=None):
    if board:
        w = len(words) * size * 0.24 + size * 0.7
        p.box(x - w, x + w, 0, 0.1, z - size * 0.72, z + size * 0.72, board)
    p.text(words, x, 0.12, z, size, ink, 0.05)


# ---------- things on roofs and in yards ----------
def stack(p, x, y, z, h, r, mat="MetalSteel", bands=0):
    p.tube((x, y, z), (x, y, z + h), r, mat, r * 0.78, 18)
    p.tube((x, y, z + h - 0.4), (x, y, z + h), r * 0.92, "MetalDark", sides=18)
    for i in range(bands):
        q = z + h * (i + 1) / (bands + 1)
        p.tube((x, y, q), (x, y, q + 0.12), r * (1.03 - 0.22 * (i + 1) / (bands + 1)), "MetalDark", sides=18)


def silo(p, x, y, r, h, mat="MetalSteel", hopper=0.0):
    """A ribbed bin with a cone roof. hopper lifts it on legs over a truck lane."""
    if hopper:
        p.tube((x, y, hopper * 0.45), (x, y, hopper), 0.35, mat, r, 20)
        for i in range(8):
            a = math.tau * i / 8
            p.tube((x + math.cos(a) * r * 0.95, y + math.sin(a) * r * 0.95, 0), (x + math.cos(a) * r * 0.95, y + math.sin(a) * r * 0.95, hopper + 0.4), 0.1, "MetalDark", sides=6)
    else:
        p.tube((x, y, 0), (x, y, 0.35), r + 0.25, "Concrete", sides=24)
    p.tube((x, y, hopper), (x, y, hopper + h), r, mat, sides=24)
    for i in range(1, int(h / 1.4)):
        p.tube((x, y, hopper + i * 1.4), (x, y, hopper + i * 1.4 + 0.07), r + 0.04, "MetalDark", sides=24)
    top = hopper + h
    p.tube((x, y, top), (x, y, top + r * 0.5), r + 0.12, mat, 0.35, 24)
    p.tube((x, y, top + r * 0.5), (x, y, top + r * 0.5 + 0.5), 0.35, "MetalDark", sides=12)
    for s in (-0.22, 0.22):  # ladder on the south side
        p.box(x + s - 0.03, x + s + 0.03, y - r - 0.22, y - r - 0.16, 0.6, top + 0.3, "MetalDark")
    for i in range(int((top - 0.6) / 0.6)):
        p.box(x - 0.22, x + 0.22, y - r - 0.21, y - r - 0.17, 0.8 + i * 0.6, 0.84 + i * 0.6, "MetalDark")


def cyclone(p, x, y, z=0.0, r=1.5):
    """Dust collector: a cone on legs with a duct to the roof."""
    for a in range(4):
        c, s = math.cos(math.tau * (a + 0.5) / 4), math.sin(math.tau * (a + 0.5) / 4)
        p.tube((x + c * r, y + s * r, z), (x + c * r, y + s * r, z + 6.5), 0.09, "MetalDark", sides=6)
    p.tube((x, y, z + 2.6), (x, y, z + 6), 0.3, "MetalSteel", r, 18)
    p.tube((x, y, z + 6), (x, y, z + 8.6), r, "MetalSteel", sides=18)
    p.tube((x, y, z + 8.6), (x, y, z + 9.6), r * 0.5, "MetalSteel", sides=14)


def pipe(p, pts, r=0.3, mat="MetalSteel"):
    for a, b in zip(pts, pts[1:]):
        p.tube(a, b, r, mat, sides=12)
    for a in pts[1:-1]:
        p.ball(a, r * 1.08, mat)


def sawtooth(p, x0, x1, y0, y1, z, n, mat="MetalDark", rise=2.6):
    """North-light roof: glass on the north face of each tooth."""
    d = (y1 - y0) / n
    for i in range(n):
        a, b = y0 + i * d, y0 + (i + 1) * d - 0.25
        quad(p, [(x0, a, z), (x1, a, z), (x1, b, z + rise), (x0, b, z + rise)], mat, 0.12)
        for x in (x0, x1):
            quad(p, [(x, a, z - 0.05), (x, b, z - 0.05), (x, b, z + rise - 0.06), (x, a, z)], "BrickRed", 0.15)
        with p.moved((x0 + x1) / 2, b, 0, z):
            w = x1 - x0
            civic.glazing(p, -w / 2, w / 2, 0.35, rise - 0.15, 2.2, bars=(rise * 0.55,))
            p.box(-w / 2, w / 2, -0.1, 0.08, 0, 0.35, "BrickRed")


def monitor(p, x0, x1, y0, y1, z, h=1.9):
    """A raised strip of windows along the roof."""
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    for x, y, turn, L in ((mx, y1, 0, x1 - x0), (mx, y0, 180, x1 - x0), (x0, my, 90, y1 - y0), (x1, my, -90, y1 - y0)):
        with p.moved(x, y, turn, z):
            p.box(-L / 2, L / 2, -0.15, 0, 0, h, "MetalSteel")
            civic.glazing(p, -L / 2 + 0.3, L / 2 - 0.3, 0.5, h - 0.2, 2.0)
    p.box(x0 - 0.5, x1 + 0.5, y0 - 0.5, y1 + 0.5, z + h, z + h + 0.18, "MetalDark")


def roof_kit(p, spots, z):
    """Air handlers with ducts."""
    for i, (x, y) in enumerate(spots):
        p.box(x - 1.5, x + 1.5, y - 1.0, y + 1.0, z + 0.25, z + 1.9, "MetalSteel")
        p.box(x - 1.3, x + 1.3, y + 1.0, y + 1.04, z + 0.5, z + 1.6, "MetalDark")
        p.box(x - 1.6, x + 1.6, y - 1.1, y + 1.1, z, z + 0.25, "MetalDark")
        p.tube((x - 0.6, y, z + 1.9), (x - 0.6, y, z + 2.1), 0.5, "MetalDark", sides=14)
        if i % 2:
            pipe(p, [(x + 1.5, y, z + 1.1), (x + 3.4, y, z + 1.1), (x + 3.4, y, z - 0.1)], 0.35)


def pitched(p, x, y, w, d, turn, eave, rise, wall, roof="MetalSteel", seams=True):
    """A steel building with a low gable roof and standing seams. Its front gable faces the turn."""
    with p.moved(x, y, turn):
        with p.moved(0, d / 2):
            civic.nave(p, w, d, eave, rise, wall, roof, "Concrete", 0.35)
            for s in (-1, 1):
                k = rise / (w / 2)
                for i in range(int(d // 3)) if seams else ():
                    b = -1.5 - i * 3.0
                    quad(p, [(s * (w / 2 + 0.3), b, eave - 0.3 * k + 0.2), (0.0, b, eave + rise + 0.2), (0.0, b - 0.08, eave + rise + 0.2), (s * (w / 2 + 0.3), b - 0.08, eave - 0.3 * k + 0.2)][::s], "MetalDark", 0.06)
        for i in range(int(d // 9)):  # ridge vents
            b = -d / 2 + 5 + i * 9
            p.tube((0, b, eave + rise), (0, b, eave + rise + 0.8), 0.45, "MetalSteel", sides=14)
            p.tube((0, b, eave + rise + 0.8), (0, b, eave + rise + 1.05), 0.7, "MetalDark", 0.2, 14)


def lumber(p, x, y, turn, rows=3, tall=3):
    with p.moved(x, y, turn):
        for i in range(rows):
            for k in range(tall):
                z = 0.12 + k * 1.05
                p.box(i * 1.5 - 0.6, i * 1.5 + 0.6, -2.4, 2.4, z, z + 0.9, "Wood" if (i + k) % 3 else "PoleWood")
                for b in (-1.6, 1.6):
                    p.box(i * 1.5 - 0.6, i * 1.5 + 0.6, b - 0.05, b + 0.05, z - 0.12, z, "PoleWood")


def pallets(p, x, y, n=5, load="Cardboard"):
    for i in range(n):
        a, b = x + (i % 3) * 1.6, y + (i // 3) * 1.5
        p.box(a - 0.6, a + 0.6, b - 0.5, b + 0.5, 0, 0.14, "Wood")
        if i % 4 != 3:
            p.box(a - 0.55, a + 0.55, b - 0.46, b + 0.46, 0.14, 1.1 + 0.35 * (i % 3), load)


def trucks(Site, put):
    """A box trailer and a semi, each with its back at 0,0 and its nose toward +Y."""
    for name, cab in (("BlocksTrailer", False), ("BlocksSemi", True)):
        p = Site(name)
        p.box(-1.28, 1.28, 0, 14.2, 1.15, 4.0, "CarWhite")
        p.box(-1.3, 1.3, 0, 14.2, 1.05, 1.2, "MetalSteel")
        p.box(-1.22, 1.22, -0.03, 0, 1.25, 3.9, "MetalWhite")
        for x in (-0.6, 0.6):
            p.tube((x, -0.05, 1.3), (x, -0.05, 3.85), 0.025, "Chrome", sides=6)
        p.box(-1.29, 1.29, 1.5, 12.7, 1.55, 1.7, "PaintBlue" if cab else "PaintRed")
        wheels = [1.6, 2.9]
        if cab:
            p.box(-0.5, 0.5, 12, 20.4, 0.75, 1.05, "MetalDark")
            p.box(-1.2, 1.2, 15.2, 17.6, 0.95, 3.5, "CarBlue")
            quad(p, [(-1.2, 15.0, 4.0), (1.2, 15.0, 4.0), (1.2, 17.3, 3.5), (-1.2, 17.3, 3.5)][::-1], "CarBlue", 0.1)
            p.box(-1.05, 1.05, 17.6, 20.2, 0.95, 2.2, "CarBlue", 0.12)
            p.box(-1.08, 1.08, 17.58, 17.66, 2.3, 3.3, "CarGlass")
            for s in (-1.22, 1.17):
                p.box(s, s + 0.05, 16.5, 17.4, 2.3, 3.2, "CarGlass")
                p.box(s - 0.05, s + 0.1, 15.3, 16.9, 0.55, 0.95, "Chrome")
            p.box(-0.75, 0.75, 20.2, 20.25, 1.1, 2.1, "Chrome")
            p.box(-1.2, 1.2, 20.15, 20.45, 0.55, 0.95, "Chrome")
            for s in (-1, 1):
                p.tube((s * 1.1, 15.0, 1.0), (s * 1.1, 15.0, 4.5), 0.09, "Chrome", sides=10)
                p.box(s * 0.95 - 0.14, s * 0.95 + 0.14, 20.2, 20.26, 1.25, 1.5, "LampGlow")
            wheels += [13.4, 14.6, 19.3]
        else:
            for s in (-0.8, 0.8):  # landing legs
                p.box(s - 0.08, s + 0.08, 11.3, 11.5, 0, 1.1, "MetalDark")
        for y in wheels:
            for s in (-1, 1):
                p.tube((s * 0.62, y, 0.5), (s * 1.25, y, 0.5), 0.5, "Tire", sides=18)
                p.tube((s * 1.2, y, 0.5), (s * 1.27, y, 0.5), 0.26, "Chrome", sides=12)
        p.done()


# ---------- the buildings ----------
class Yard:
    """One factory: its Site, its outline, and help for parking trucks at a wall."""

    def __init__(self, Site, put, key):
        self.key, self.pts, (self.x, self.y) = key, OUTLINE[key], WHERE[key]
        self.p, self.put = Site("BlocksWorks" + key.title()), put

    def on(self, way, nth=0):
        L, x, y, turn = facing(self.pts, way)[nth]
        return L, self.p.moved(x, y, turn)

    def docks(self, way, spots, parked, nth=0):
        """Loading docks along a wall. parked is a string: t trailer, s semi, anything else empty."""
        L, x, y, turn = facing(self.pts, way)[nth]
        with self.p.moved(x, y, turn):
            for i, a in enumerate(spots):
                dock(self.p, a, i + 1)
        c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        for a, kind in zip(spots, parked):
            if kind in "ts":
                far = 0.55
                self.put("BlocksSemi" if kind == "s" else "BlocksTrailer", self.x + x + a * c - far * s, self.y + y + a * s + far * c, civic.CURB, turn)
        if spots:
            reach = 23 if "s" in parked else 17
            civic.clear(self.x + x, self.y + y, turn, min(spots) - 3, max(spots) + 3, 0, reach)

    def done(self):
        self.p.done()
        self.put(self.p.name, self.x, self.y, civic.CURB)


def glove(Site, put):
    """The old brick mill in the middle of town."""
    w = Yard(Site, put, "glove")
    p, h = w.p, 7.6

    def wall(L):
        piers(p, L, h, "BrickRed", 5.6)
        n = max(1, round(L / 5.6))
        for i in range(n):
            x = -L / 2 + L * (i + 0.5) / n
            if L / n > 3.4:
                sash(p, x, 1.3, min(3.7, L / n - 1.5), 1.9)
                sash(p, x, 4.4, min(3.7, L / n - 1.5), 1.9)
    shell(p, w.pts, h, "BrickRed", "StoneGrey", 0.9, ((3.75, 3.95, "Concrete"),), each=wall)
    sawtooth(p, -58, 40, -47, -17, h - 0.6, 5)
    monitor(p, -28, 44, 48, 56, h - 0.6)
    monitor(p, -28, 44, 26, 34, h - 0.6)
    roof_kit(p, ((48, -40), (48, -28), (-20, 41), (10, 41)), h - 0.6)
    p.tube((-57, -7, 0), (-57, -7, 31), 1.75, "BrickRed", 1.15, 24)  # chimney in the yard, lettered top to bottom
    p.tube((-57, -7, 29.6), (-57, -7, 31.3), 1.4, "BrickBrown", sides=24)
    p.box(-59.1, -54.9, -9.1, -4.9, 0, 2.6, "StoneGrey")
    for turn in (90, -90):
        for i, c in enumerate("GLOVES"):
            r = 1.72 - 0.6 * (26 - i * 2.1) / 31
            with p.moved(-57, -7, turn):
                p.text(c, 0, r, 26 - i * 2.1, 1.9, "PaintWhite", 0.10)
    for i in range(4):  # roof water tank
        a = math.tau * (i + 0.5) / 4
        p.tube((30 + 2 * math.cos(a), 42 + 2 * math.sin(a), h - 0.6), (30 + 1.7 * math.cos(a), 42 + 1.7 * math.sin(a), h + 5), 0.14, "MetalDark", sides=6)
    p.tube((30, 42, h + 5), (30, 42, h + 9), 2.3, "Wood", sides=20)
    for z in (5.4, 6.6, 7.8):
        p.tube((30, 42, h + z), (30, 42, h + z + 0.08), 2.34, "MetalDark", sides=20)
    p.tube((30, 42, h + 9), (30, 42, h + 10.6), 2.55, "RoofDark", 0.1, 20)
    L, at = w.on("E")
    with at:  # stone doorway to the street
        p.box(-3.4, 3.4, 0, 0.6, 0, h + 1.3, "StoneTan")
        p.box(-3.7, 3.7, -0.1, 0.75, h + 1.3, h + 1.6, "Concrete")
        with p.moved(0, 0.6):
            civic.glazing(p, -1.6, 1.6, 0.05, 3.3, 0.8, bars=(2.5,))
            civic.doors(p, 0, 2)
            sash(p, 0, 4.4, 3.2, 1.9)
            p.text("1909", 0, 0.03, h + 0.5, 0.8, "PaintBlack", 0.03)
        civic.steps(p, 5, 0.3, 1, 0, 0.6)
        name_board(p, "NORTH FORK GLOVE CO.", 0 if L < 40 else L / 4, h - 0.95, 1.0, "PaintWhite", "PaintBlack")
    L, at = w.on("W")
    with at:
        name_board(p, "NORTH FORK GLOVE CO.", 0, h - 0.95, 1.25, "PaintWhite", "PaintBlack")
    w.docks("N", (-14, -9, -4, 1, 6), "t sxt", 2)  # the two longer north walls face the yard
    w.done()


def potato(Site, put):
    """A very long potato warehouse beside the street."""
    w = Yard(Site, put, "potato")
    p, h = w.p, 7.0

    def wall(L):
        for x in spread(L, 8.5, 2):
            if L > 20:
                sash(p, x, h - 2.2, 3.0, 0.9, cols=5, rows=1, sill="MetalDark")
        for i in range(int(L // 4) + 1):  # siding joints
            x = -L / 2 + i * L / max(1, int(L // 4))
            p.box(x - 0.05, x + 0.05, 0, 0.06, 0.9, h - 0.2, "MetalWhite")
    shell(p, w.pts, h, "MetalWhite", "Concrete", 1.1, ((h - 1.0, h - 0.5, "MetalGreen"),), "MetalGreen", "MetalSteel", wall)
    for way in "EW":
        for L, x, y, turn in facing(w.pts, way):
            if L < 30:
                continue
            with p.moved(x, y, turn):
                for x in spread(L, 21, 6):
                    roll(p, x)
                    entry(p, x + 5)
                name_board(p, "NORTHSTAR POTATO CO.", spread(L, 21, 6)[0] + 9 if way == "E" else 0, 4.6 if way == "E" else h - 2.0, 1.7, "PaintGreen")
    for y in range(-70, 80, 14):
        for x in (-6, 8):
            p.tube((x, y, h - 0.6), (x, y, h + 0.9), 0.7, "MetalSteel", sides=14)
            p.tube((x, y, h + 0.9), (x, y, h + 1.2), 1.0, "MetalDark", 0.3, 14)
    w.docks("S", (-11, -6, -1, 4, 9), "ts tx")
    for i in range(6):  # stacked field crates
        for k in range(3):
            x, y = -14.5 + (i % 3) * 2.1, -88 - (i // 3) * 1.8
            p.box(x - 0.95, x + 0.95, y - 0.75, y + 0.75, k * 1.15, k * 1.15 + 1.05, "Wood")
    w.done()


def freight(Site, put):
    """A truck terminal, with docks down both ends."""
    w = Yard(Site, put, "freight")
    p, h = w.p, 6.6
    shell(p, w.pts, h, "MetalWhite", "Concrete", 1.1, ((h - 1.2, h - 0.35, "MetalBlue"),), "MetalBlue", "MetalSteel")
    w.docks("E", [-22 + i * 4.9 for i in range(10)], "tst tts xt")
    w.docks("W", [-20 + i * 4.9 for i in range(8)], "xt  t tt")
    L, at = w.on("N")
    with at:
        p.box(18, 38, 0, 1.2, 0, 8.2, "StoneTan")  # office on the corner
        with p.moved(28, 1.2):
            civic.glazing(p, -9, 9, 0.6, 7.2, 1.5, bars=(3.4, 4.2))
            civic.doors(p, 0, 2)
        p.box(24.5, 31.5, 1.2, 3.6, 3.1, 3.4, "MetalBlue")
        name_board(p, "CROSSCUT FREIGHT LINES", -8, 4.3, 1.9, "PaintNavy")
        for x in (-30, -22):
            roll(p, x, 3.8, 4.2)
        entry(p, 13)
    roof_kit(p, ((-25, 12), (-10, -8), (6, 12), (22, -8), (30, 14)), h - 0.6)
    for x in range(-32, 33, 8):
        p.box(x - 0.8, x + 0.8, -1.2, 1.2, h - 0.6, h - 0.2, "PaneDark")  # skylights
    w.done()


def millwork(Site, put):
    """Doors and trim: two joined steel sheds, dust collectors and a lumber yard."""
    w = Yard(Site, put, "millwork")
    p = w.p
    pitched(p, -9.2, 0, 18.6, 87, 0, 6.2, 2.2, "MetalSteel", "MetalGreen")
    pitched(p, 9.6, 0, 18.6, 87, 0, 6.2, 2.2, "MetalSteel", "MetalGreen")
    with p.moved(18.9, 0, -90):
        p.box(-43, 43, 0, 0.06, 0, 1.2, "StoneTan")
        for x in (-34, -26, 4, 12, 20):
            roll(p, x, 4.0, 4.4, "MetalWhite")
        p.box(-16, -3, 0, 4.5, 0, 4.0, "StoneTan")  # office
        p.box(-16.4, -2.6, -0.1, 5.0, 4.0, 4.35, "MetalGreen")
        with p.moved(-9.5, 4.5):
            civic.glazing(p, -5.5, 5.5, 0.6, 3.2, 1.4)
            civic.doors(p, 0, 2)
        name_board(p, "HEMLOCK MILLWORK", 12, 5.35, 1.1, "PaintWhite", "PaintGreen")
        entry(p, 30)
    for x, y in ((-22, 20), (-22, 12), (-22, -14)):
        cyclone(p, x, y)
        pipe(p, [(x, y, 9.4), (x + 6, y, 9.4), (x + 6, y, 6.8)], 0.35)
    p.box(-26, -20, -4, 4, 0, 3.2, "MetalDark")  # sawdust bin
    for i in range(4):
        lumber(p, -36, -34 + i * 9, 90 if i % 2 else 0)
    lumber(p, -30, 34, 0, 4, 2)
    w.done()


def castings(Site, put):
    """A foundry: brick, tall stacks and a crane bay."""
    w = Yard(Site, put, "castings")
    p, h = w.p, 7.2

    def wall(L):
        piers(p, L, h, "BrickBrown", 6)
        n = max(1, round(L / 6))
        for i in range(n):
            if L / n > 3.6:
                sash(p, -L / 2 + L * (i + 0.5) / n, 3.3, L / n - 1.6, 2.6, rows=4)
    shell(p, w.pts, h, "BrickBrown", "Concrete", 1.0, cap="MetalDark", roof="MetalSteel", each=wall)
    turn = 13
    with p.moved(2, 2, turn):
        pitched(p, 0, 0, 17, 50, 90, h + 4.5, 2.4, "MetalSteel", "MetalDark")  # tall casting hall
        for x in range(-20, 21, 5):
            for y, t in ((8.5, 0), (-8.5, 180)):
                with p.moved(x, y, t, h):
                    sash(p, 0, 0.8, 3.4, 2.0)
        for x, r, tall in ((-18, 0.9, 19), (-12, 0.9, 19), (8, 1.2, 23)):
            stack(p, x, 5, h + 4, tall - h, r, "MetalSteel", 3)
        roof_kit(p, ((-14, -16), (14, -16)), h - 0.6)
        pipe(p, [(18, 12, h - 0.6), (18, 12, h + 3), (18, 9, h + 3), (18, 7, h + 5.5)], 0.6)
    L, at = w.on("S")
    with at:
        for x in (-L / 4, L / 4):
            roll(p, x, 4.6, 2.9 + 1.6, "MetalDark")
        entry(p, 0)
        name_board(p, "RAVEN POINT CASTINGS", 0, h - 0.75, 1.0, "PaintWhite", "PaintBlack")
    for i, x in enumerate((8, 14, 20)):  # sand and scrap bins
        p.box(x - 2.8, x + 2.8, -38, -37.6, 0, 1.8, "Concrete")
        for s in (-2.8, 2.6):
            p.box(x + s, x + s + 0.2, -38, -33, 0, 1.8, "Concrete")
        p.ball((x, -35.8, 0), 2.1, ("Gravel", "MetalDark", "StuccoRust")[i], 0.7, 0.25)
    w.done()


def packaging(Site, put):
    """A modern plant with a glass office."""
    w = Yard(Site, put, "packaging")
    p, h = w.p, 9.0

    def wall(L):
        for x in np.arange(-L / 2, L / 2 + 0.1, L / max(1, round(L / 7.5))):  # concrete panel joints
            p.box(x - 0.04, x + 0.04, 0, 0.012, 0, h - 0.2, "MetalDark")
        if L > 40:
            for x in spread(L, 7.5, 0):
                p.box(x - 1.6, x + 1.6, 0, 0.05, h - 2.6, h - 1.4, "PaneDark")
    shell(p, w.pts, h, "PaleCream", "PaleTaupe", 2.2, ((2.2, 2.45, "PaintBlue"), (h - 1.0, h - 0.7, "PaintBlue")), "MetalWhite", each=wall)
    L, at = w.on("S")
    with at:
        p.box(-17, 3, 0, 5.5, 0, 7.4, "PaleTaupe")
        with p.moved(-7, 5.5):
            civic.glazing(p, -9, 9, 0.1, 6.6, 1.5, bars=(2.5, 3.3, 4.1))
            civic.doors(p, 0, 4)
            p.box(-4.5, 4.5, 0, 2.6, 2.75, 3.05, "PaintBlue")
        p.box(-17.3, 3.3, -0.1, 5.9, 7.4, 7.8, "MetalWhite")
        name_board(p, "LOON LAKE PACKAGING", 11, 4.7, 1.3, "PaintNavy")
    with p.moved(0, 0):
        roof_kit(p, ((-8, -20), (6, -20), (-8, 0), (6, 0), (-8, 20), (6, 20)), h - 0.6)
    w.docks("N", (-13, -8, -3, 2, 7), "ts t ")
    for x, y in ((26, 4), (26, 10), (26, 16)):
        silo(p, x, y, 1.9, 9, "MetalWhite", 3.2)  # resin silos
    pipe(p, [(26, 4, 14.0), (26, 16, 14.0)], 0.12)
    pipe(p, [(26, 10, 14.0), (18, 10, 14.0), (18, 10, h - 0.6)], 0.12)
    w.done()


def feed(Site, put):
    """A feed mill: a tall headhouse, grain bins and spouts."""
    w = Yard(Site, put, "feed")
    p = w.p

    def wall(L):
        for x in spread(L, 7, 2):
            sash(p, x, 3.9, 2.0, 1.2, cols=3, rows=2)
    shell(p, w.pts, 6.0, "SidingWhite", "Concrete", 1.1, cap="MetalGreen", roof="MetalSteel", each=wall)
    p.box(-14, -3, 8, 20, 5.4, 20, "MetalWhite")  # headhouse
    small_gable(p, -14, -3, 8, 20, 20, 2.4)
    p.box(-11, -6, 11, 17, 21.5, 25.5, "MetalWhite")
    small_gable(p, -11, -6, 11, 17, 25.5, 1.4)
    for x, y, turn, s in ((-14, 14, 90, 1.25), (-8.5, 20, 0, 1.15)):
        with p.moved(x, y, turn):
            p.text("OXBOW", 0, 0.03, 17.3, 2.5 * s, "PaintRed", 0.08)
            p.text("FEED & SEED", 0, 0.03, 14.9, 1.35 * s, "PaintGreen", 0.08)
            for z in (8.5, 11.5):
                sash(p, 0, z, 1.6, 1.5, cols=2, rows=2)
    for x, y, r, h in ((-9, -43, 5, 13), (3, -43, 5, 13), (-9, -55, 5, 13), (3, -55, 5, 13)):
        silo(p, x, y, r, h)
        pipe(p, [(-8.5, 14, 25), (x, y, h + 3.2)], 0.2)
    silo(p, 11, 25, 2.0, 6, hopper=4.6)
    L, at = w.on("W")
    with at:
        for x in (-20, 14):
            roll(p, x, 4.0, 3.6)
        entry(p, 8)
        p.box(-13, 3, 0, 1.6, 2.9, 3.1, "MetalGreen")  # loading porch, tight to the street
        name_board(p, "SEED  FEED  LAWN", -5, 5.3, 0.8, "PaintWhite", "PaintGreen")
    L, at = w.on("N")
    with at:
        civic.glazing(p, -5, 5, 0.7, 2.9, 1.6)
        civic.doors(p, 0, 2)
        slope_awning(p, -6, 6, 3.5, 3.0, 1.4, "MetalGreen")
    pallets(p, 20, -8, 6, "PaintCream")
    w.done()


def small_gable(p, x0, x1, y0, y1, eave, rise):
    """Pitched metal roof with the ridge running north and south."""
    m = (x0 + x1) / 2
    for y in (y0, y1 - 0.2):
        profile(p, [(x0, eave), (x1, eave), (m, eave + rise)], y, y + 0.2, "MetalWhite")
    for s, x in ((-1, x0 - 0.3), (1, x1 + 0.3)):
        low = eave - 0.3 * rise / (m - x0)
        quad(p, [(x, y1 + 0.3, low + 0.1), (m, y1 + 0.3, eave + rise + 0.1), (m, y0 - 0.3, eave + rise + 0.1), (x, y0 - 0.3, low + 0.1)][::s], "MetalGreen", 0.12)


def slope_awning(p, x0, x1, top, low, out, mat):
    quad(p, [(x0, 0, top), (x0, out, low), (x1, out, low), (x1, 0, top)], mat, 0.08)
    for x in (x0 + 0.2, x1 - 0.2):
        p.tube((x, 0.05, low - 0.6), (x, out - 0.1, low - 0.05), 0.04, "MetalDark", sides=6)


def truss(Site, put):
    """Roof trusses: a big shed with open bays and stacks of finished trusses."""
    w = Yard(Site, put, "truss")
    p = w.p
    with p.moved(0, 0, 6):
        pitched(p, 0, 0, 34, 55, 0, 6.4, 4.2, "SidingTan", "MetalRed")
        with p.moved(0, 27.5):
            for x in (-11, 11):
                roll(p, x, 5.4, 4.8)
            name_board(p, "RIDGEPOLE TRUSS CO.", 0, 7.3, 1.35, "PaintWhite", "PaintMaroon")
            p.box(-5, 5, 0, 5, 0, 3.3, "StoneTan")
            quad(p, [(-5.4, 0, 4.4), (-5.4, 5.6, 3.2), (5.4, 5.6, 3.2), (5.4, 0, 4.4)], "MetalRed", 0.12)
            with p.moved(0, 5):
                civic.glazing(p, -4, 4, 0.7, 2.7, 1.3)
                civic.doors(p, 0, 1)
        for s in (-1, 1):
            with p.moved(s * 17, 0, -90 * s):
                for a in (-18, -6, 6, 18):
                    roll(p, a, 5.2, 4.8, "MetalWhite")
        for x, y in ((26, 14), (26, 2), (26, -12)):  # trusses standing in the yard
            for k in range(6):
                a = x + k * 0.28
                n, r = 10.0, 2.3
                for q0, q1 in (((-n / 2, 0.2), (n / 2, 0.2)), ((-n / 2, 0.2), (0, r)), ((n / 2, 0.2), (0, r)), ((-n / 6, 0.2), (-n / 4, r / 2 + 0.1)), ((n / 6, 0.2), (n / 4, r / 2 + 0.1)), ((-n / 6, 0.2), (0, r)), ((n / 6, 0.2), (0, r))):
                    p.tube((a, y + q0[0], q0[1]), (a, y + q1[0], q1[1]), 0.05, "Wood", sides=4)
        for i in range(4):
            lumber(p, -28, -20 + i * 11, 0, 3, 3)
    w.done()


def dairy(Site, put):
    """A creamery with shining milk tanks."""
    w = Yard(Site, put, "dairy")
    p, h = w.p, 6.8

    def wall(L):
        for x in spread(L, 5, 2):
            p.box(x - 0.9, x + 0.9, 0, 0.05, 3.6, 4.9, "PaintWhite")
            p.box(x - 0.8, x + 0.8, 0.05, 0.07, 3.7, 4.8, "PaneDark")
    shell(p, w.pts, h, "BrickPale", "StoneGrey", 1.0, ((h - 1.3, h - 0.6, "PaintBlue"),), "MetalWhite", each=wall)
    L, at = w.on("E")
    with at:
        p.box(-7, 7, 0, 1.0, 0, h + 1.8, "PaintWhite")
        with p.moved(0, 1.0):
            civic.glazing(p, -5.5, 5.5, 0.1, 4.4, 1.4, bars=(2.5,))
            civic.doors(p, 0, 2)
            p.text("MUSKRAT CREEK", 0, 0.03, 7.3, 1.2, "PaintBlue", 0.08)
            p.text("DAIRY", 0, 0.03, 5.9, 1.2, "PaintBlue", 0.08)
        for x in (-15, 13):
            roll(p, x, 3.6, 3.2)
    for i, y in enumerate((-12, -6.5, -1)):  # upright milk tanks beside the west wall
        p.tube((-25, y, 0), (-25, y, 0.3), 2.5, "Concrete", sides=24)
        p.tube((-25, y, 0.3), (-25, y, 12), 2.2, "Chrome", sides=28)
        p.tube((-25, y, 12), (-25, y, 13), 2.2, "Chrome", 0.5, 28)
        p.tube((-25, y, 13), (-25, y, 13.5), 0.3, "MetalDark", sides=10)
    pipe(p, [(-25, -12, 13.3), (-25, -1, 13.3), (-18, -1, 13.3), (-18, -1, h - 0.6)], 0.1, "Chrome")
    w.docks("N", (-14, -9, -4), "ts ")
    roof_kit(p, ((-10, 8), (4, 8), (8, -8)), h - 0.6)
    stack(p, -12, -12, h - 0.6, 8, 0.5, "MetalSteel", 2)
    w.done()


def cellar(Site, put):
    """Potato cellars: long rounded steel roofs with fans."""
    w = Yard(Site, put, "cellar")
    p = w.p
    with p.moved(0, 0, 13):
        for y in (-5.9, 5.9):
            r, n = 5.9, 12
            arc = [(r * math.cos(math.pi * i / n), 1.6 + 4.6 * math.sin(math.pi * i / n)) for i in range(n + 1)]
            with p.moved(0, y, -90):
                profile(p, [(-r, 0), (r, 0), *arc], -28, 28, "MetalWhite")
                for b in range(-28, 29, 4):
                    profile(p, [(q * 1.012, z * 1.012) for q, z in [(-r, 0), (r, 0), *arc]], b - 0.06, b + 0.06, "MetalSteel")
                with p.moved(0, 28):
                    roll(p, 0, 4.4, 4.4, "MetalGreen")
                    p.box(-3.4, -2.6, 0, 0.1, 0, 2.2, "MetalDark")
                with p.moved(0, -28, 180):
                    for a in (-2.4, 0, 2.4):
                        p.box(a - 0.9, a + 0.9, 0, 0.25, 1.6, 3.4, "MetalDark")
        with p.moved(4, -11.8, 180):
            p.box(-9, 9, 0, 7, 0, 3.6, "PaleTan")
            quad(p, [(-9.5, 0, 5.2), (-9.5, 7.6, 3.5), (9.5, 7.6, 3.5), (9.5, 0, 5.2)], "MetalGreen", 0.12)
            with p.moved(0, 7):
                roll(p, 5.5, 3.6, 2.9)
                civic.glazing(p, -7, -0.5, 0.7, 2.6, 1.3)
                civic.doors(p, 1.6, 1)
        with p.moved(-22, -18, 180):
            civic.monument(p, "BIRCHBARK COLD STORAGE", 6.5, "StoneTan", "PaintGreen")
    w.done()


def machine(Site, put):
    """A machine shop with a newer front."""
    w = Yard(Site, put, "machine")
    p, h = w.p, 6.2

    def wall(L):
        for i in range(int(L // 1.2)):  # upright metal ribs
            x = -L / 2 + 0.6 + i * 1.2
            p.box(x - 0.04, x + 0.04, 0, 0.05, 1.2, h - 0.2, "MetalBlue")
        for x in spread(L, 8, 2):
            p.box(x - 1.3, x + 1.3, 0, 0.08, 3.9, 4.9, "PaintWhite")
            p.box(x - 1.2, x + 1.2, 0.08, 0.1, 4.0, 4.8, "PaneDark")
    shell(p, w.pts, h, "MetalBlue", "StoneTan", 1.2, cap="MetalWhite", roof="MetalSteel", each=wall)
    L, at = w.on("S")
    with at:
        p.box(-L / 2 + 0.3, 2, 0, 0.5, 0, h + 1.0, "BrickBrown")
        with p.moved(-L / 4 + 1, 0.5):
            civic.glazing(p, -L / 4 + 1.6, L / 4 - 1.6, 0.7, 2.9, 1.5)
            civic.doors(p, 0, 2)
            p.box(-2.5, 2.5, 0, 1.6, 3.1, 3.3, "MetalWhite")
        with p.moved(-L / 4 + 1, 0.42):
            name_board(p, "TRUEBORE MACHINE", 0, h - 0.7, 1.05, "PaintWhite")
        for x in np.arange(5, L / 2 - 2, 5.5):
            roll(p, x, 3.8, 3.5, "MetalWhite")
    L, at = w.on("E")
    with at:
        roll(p, 0, 4.4, 3.5, "MetalWhite")
        entry(p, 5)
    roof_kit(p, ((-6, 10), (8, 10), (0, -6)), h - 0.6)
    pallets(p, 28, 2, 7, "MetalSteel")
    p.tube((28, 14, 0.8), (33, 14, 0.8), 0.9, "MetalWhite", sides=20)  # gas tank on its cradle
    for x in (29, 32):
        p.box(x - 0.2, x + 0.2, 13.4, 14.6, 0, 0.5, "Concrete")
    w.done()


MAKERS = (glove, potato, freight, millwork, castings, packaging, feed, truss, dairy, cellar, machine)


def walks():
    """Truck aprons and drives, laid before the ground is cut: (material, shape)."""
    box = lambda x0, x1, y0, y1: Polygon([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    return (("Lot", box(536, 582, 412, 438)), ("Lot", box(574, 592, 412, 420)),  # glove
            ("Lot", box(-134, -94, 1334, 1361)), ("Lot", box(76, 104, 2622, 2684)), ("Lot", box(-32, -4, 2622, 2684)), ("Lot", box(-187, -155, 1744, 1833)),
            ("Lot", box(118, 168, 2725, 2752)), ("Lot", box(108, 166, 2616, 2655)), ("Lot", box(-728, -686, 1335, 1360)), ("Lot", box(-686, -654, 1296, 1335)), ("Lot", box(950, 1002, 2498, 2520)),
            ("Lot", box(-1463, -1422, 1662, 1692)))


def build(Site, put):
    trucks(Site, put)
    for make in MAKERS:
        make(Site, put)
