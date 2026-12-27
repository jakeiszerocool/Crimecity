"""Places to work or study: the fire station, the police station, the college, three farms and the saw shed by the lumber mill.

The first three stand on their real outlines, at their real spots and heights. The rest is made up: fronts, colors, rooms and the farms, which
stand in real open fields. Each one is drawn with its front facing +Y and then turned into place. Named Blocks..., so the game makes them solid
by their real shape, and you can walk in wherever a wall has an opening.
"""
import json
import math
import os

import bmesh
from mathutils import Matrix, Vector
from shapely.geometry import Point, Polygon, box

import antigo_civic as civic
import antigo_town
import antigo_works as works
from antigo import profile, quad

CURB = 0.12
SKIN = 0.1  # inside walls
# name: middle of the measured outline, and which way its front faces (0 is north, 90 west)
REAL = {"fire": (-210.4, 224.1, 180.0), "police": (-114.6, 436.3, 0.0), "college": (1486.0, -1356.0, 150.6)}
FARMS = {"dairy": (-1650.0, 1330.0, 0.0), "cattle": (-495.0, 2130.0, -90.0), "potatoes": (-1885.0, 975.0, 90.0)}
SAW = (-190.0, 1712.0, -90.0)
YARDS = (box(-236, 160, -186, 200), box(-242, 1660, -152, 1748))  # trucks turn here, so no parking stalls
# Empty lots where players build houses: middle x, y and turn. The same nine as Town::Lots() in TownProperty.cpp
LOTS = ((-57.5, 144.2, 90), (239.2, -133.3, -90), (-116.7, 298.2, 91), (336.9, -17.1, 90), (-95.7, -326.7, 90), (182.8, -326.4, 91), (-365.2, -95.1, 90), (-397.6, -213.9, -90), (351.1, 299.4, 90))
WORK = {}  # spots where someone stands to work: name -> x, y in meters. Written to the console for whoever writes the jobs


def _outline(x, y):
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "antigo_survey.json")) as f:
        return next(g for g in (Polygon(b[0]) for b in json.load(f)["buildings"]) if g.area > 1000 and g.contains(Point(x, y)))


SHAPE = {name: _outline(x, y) for name, (x, y, _) in REAL.items()}


def claims(g):
    """True if this mapped or measured building is hand-built here."""
    return any(shape.contains(g.centroid) or g.intersection(shape).area > 0.4 * g.area for shape in SHAPE.values())


def materials(textured, plain):
    textured("Hay", "Gravel", 1.6, (0.95, 0.70, 0.28))
    textured("Potatoes", "Gravel", 1.1, (0.80, 0.52, 0.26))
    textured("Sawdust", "Gravel", 0.7, (1.1, 0.80, 0.46))
    textured("LogEnd", "Wood", 0.5, (1.25, 1.05, 0.75))
    textured("Dirt", "Soil", 4.0, (0.75, 0.62, 0.50))
    plain("CowBlack", (0.018, 0.015, 0.014), 0.75)
    plain("CowWhite", (0.72, 0.69, 0.63), 0.8)
    plain("CowPink", (0.55, 0.28, 0.24), 0.7)
    plain("HoseTan", (0.42, 0.33, 0.19), 0.85)
    plain("FireRed", (0.50, 0.012, 0.012), 0.22)
    plain("LightRed", (0.9, 0.02, 0.02), 0.2, glow=0.6)
    plain("LightBlue", (0.02, 0.08, 0.9), 0.2, glow=0.6)


class Place:
    """One site: a mesh around its own middle, plus the loose things that stand in it."""

    def __init__(self, Site, put, name, at):
        self.p, self._put, self.name, (self.x, self.y, self.yaw) = Site("Blocks" + name), put, name, at

    def world(self, x, y):
        q = self.p.at @ Vector((x, y, 0))
        a = math.radians(self.yaw)
        return self.x + q.x * math.cos(a) - q.y * math.sin(a), self.y + q.x * math.sin(a) + q.y * math.cos(a)

    def put(self, name, x, y, yaw=0.0, z=0.03):
        turn = math.degrees(self.p.at.to_euler().z)
        self._put(name, *self.world(x, y), CURB + z + self.p.at.translation.z, self.yaw + turn + yaw)

    def work(self, name, x, y):
        WORK[f"{self.name}: {name}"] = self.world(x, y)

    def clear(self, x0, x1, y0, y1):
        """No trees, cars or lamps here."""
        x, y = self.world((x0 + x1) / 2, (y0 + y1) / 2)
        civic.clear(x, y, self.yaw + math.degrees(self.p.at.to_euler().z), (x0 - x1) / 2, (x1 - x0) / 2, (y0 - y1) / 2, (y1 - y0) / 2)

    def own(self, g):
        """A shape from the map, measured from this site's middle with its front facing +Y."""
        a = math.radians(-self.yaw)
        q = [(x - self.x, y - self.y) for x, y in g.simplify(0.8).exterior.coords[:-1]]
        return Polygon([(x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)) for x, y in q])

    def done(self):
        self.p.done()
        self._put(self.p.name, self.x, self.y, CURB, self.yaw)


def ring(g):
    q = list(g.exterior.coords)[:-1]
    return q if g.exterior.is_ccw else q[::-1]


# ---------- buildings with rooms ----------
# An opening is (x, y, width, bottom, top, kind). kind: "open" a way through, "door" the same with a steel frame, "glass" a window you see through.
def on_side(openings, x, y, turn, long, reach):
    """The openings that lie on this wall, as (left, right, bottom, top, kind) along it."""
    c, s, out = math.cos(math.radians(turn)), math.sin(math.radians(turn)), []
    for ox, oy, w, z0, z1, kind in openings:
        along, off = (ox - x) * c + (oy - y) * s, -(ox - x) * s + (oy - y) * c
        if abs(off) < reach and abs(along) + w / 2 < long / 2:
            out.append((along - w / 2, along + w / 2, z0, z1, kind))
    return out


def within(holes, z0, z1):
    """The part of each opening that crosses a strip of wall. wall() would otherwise fill the rest of the opening."""
    return [(a, b, max(c, z0), min(d, z1)) for a, b, c, d in holes if c < z1 and d > z0]


def shell(p, g, h, wall, base, openings=(), panes=None, bands=(), cap="Concrete", roof="Lot", frame="MetalDark"):
    """Outside walls with real openings, and a flat roof. panes is (gap, width, height, sill) for rows of dark windows into parts nobody can enter."""
    works.deck(p, g.buffer(-0.2, join_style="mitre"), h - 0.5, roof)
    works.deck(p, g.buffer(0.14, join_style="mitre").difference(g.buffer(-0.4, join_style="mitre")), h + 0.12, cap)
    for L, x, y, turn in works.sides(ring(g)):
        here = on_side(openings, x, y, turn, L, 0.7)
        with p.moved(x, y, turn):
            holes = [q[:4] for q in here]
            p.wall(-L / 2 + 0.004, L / 2 - 0.004, 0, h, -0.3, 0, holes, wall)
            p.box(-L / 2 - 0.1, L / 2 + 0.1, -0.05, 0.12, h - 0.18, h + 0.12, cap)
            for z0, z1, mat in ((0, 0.9, base), *bands):
                p.wall(-L / 2 - 0.05, L / 2 + 0.05, z0, z1, 0.0, 0.05, within(holes, z0, z1), mat)
            for a, b, z0, z1, kind in here:
                surround(p, a, b, z0, z1, kind, frame)
            if panes and L > panes[0]:
                gap, w, tall, sill = panes
                for a in works.spread(L, gap, 0.8):
                    if all(a + w / 2 + 0.3 < q[0] or a - w / 2 - 0.3 > q[1] for q in here):
                        p.box(a - w / 2 - 0.08, a + w / 2 + 0.08, 0, 0.09, sill - 0.08, sill + tall + 0.08, frame)
                        p.box(a - w / 2, a + w / 2, 0.09, 0.1, sill, sill + tall, "PaneDark")
                        p.box(a - 0.03, a + 0.03, 0.1, 0.12, sill, sill + tall, frame)


def surround(p, a, b, z0, z1, kind, frame):
    """The lining of an opening, and what fills it. It reaches through to the inside wall."""
    if kind == "open":
        frame, t = "Concrete", 0.12
    else:
        t = 0.06
    for u, v in ((a, a + t), (b - t, b)):
        p.box(u, v, -0.42, 0.07, z0, z1, frame)
    p.box(a, b, -0.42, 0.07, z1 - t, z1, frame)
    if z0 == 0:
        p.box(a, b, -0.6, 0.07, 0, 0.028, "Concrete")  # doorstep
    if kind == "glass":
        p.box(a, b, -0.42, 0.09, z0, z0 + 0.05, frame)
        p.box(a + t, b - t, -0.16, -0.14, z0 + 0.05, z1 - t, "Glass")
        n = max(1, round((b - a) / 1.5))
        for i in range(1, n):
            x = a + (b - a) * i / n
            p.box(x - 0.03, x + 0.03, -0.19, -0.11, z0, z1, frame)


def room(w, x0, x1, y0, y1, h, wall="DrywallWhite", floor="Lino", ceiling="DrywallWhite", openings=(), stripe=None, tubes=(2, 2)):
    """The inside of one room: floor, ceiling and four walls with the same openings as the outside."""
    p = w.p
    p.box(x0 - SKIN, x1 + SKIN, y0 - SKIN, y1 + SKIN, 0.0, 0.03, floor)  # out to the next room, so no ground shows in a doorway
    p.box(x0 - SKIN, x1 + SKIN, y0 - SKIN, y1 + SKIN, h, h + 0.08, ceiling)
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    for x, y, turn, L in ((mx, y0, 0, x1 - x0), (mx, y1, 180, x1 - x0), (x0, my, -90, y1 - y0), (x1, my, 90, y1 - y0)):  # each faces into the room
        holes = [q[:4] for q in on_side(openings, x, y, turn, L, 0.6)]
        with p.moved(x, y, turn):
            p.wall(-L / 2 - SKIN + 0.003, L / 2 + SKIN - 0.003, 0, h, -SKIN, 0, holes, wall)
            if stripe:
                p.wall(-L / 2, L / 2, 0.03, 1.1, 0, 0.008, within(holes, 0.03, 1.1), stripe)
            p.wall(-L / 2, L / 2, 0.03, 0.14, 0, 0.015, within(holes, 0.03, 0.14), "PaintBlack")
    for i in range(tubes[0]):
        for j in range(tubes[1]):
            w.put("ShopTube", x0 + (x1 - x0) * (i + 0.5) / tubes[0], y0 + (y1 - y0) * (j + 0.5) / tubes[1], 0, h)


def counter(p, x0, x1, y0, y1, front="Wood", top="PaintWhite", high=1.05):
    p.box(x0, x1, y0, y1, 0.03, high - 0.05, front, 0.008)
    p.box(x0 - 0.05, x1 + 0.05, y0 - 0.05, y1 + 0.05, high - 0.05, high, top, 0.012)


def lockers(p, x, y, n, turn=0, mat="MetalBlue"):
    """A row of steel lockers with their backs at y = 0."""
    with p.moved(x, y, turn):
        for i in range(n):
            a = (i - n / 2) * 0.42
            p.box(a + 0.01, a + 0.41, 0, 0.5, 0.06, 1.95, mat, 0.01)
            for z in (1.6, 1.68, 1.76):
                p.box(a + 0.12, a + 0.3, 0.5, 0.505, z, z + 0.03, "PaintBlack")
            p.box(a + 0.33, a + 0.36, 0.5, 0.52, 0.95, 1.1, "Chrome")


def chalkboard(p, x, y, turn, wide=4.0, mat="PaintWhite"):
    with p.moved(x, y, turn):
        p.box(-wide / 2, wide / 2, 0, 0.03, 0.95, 2.15, "MetalSteel")
        p.box(-wide / 2 + 0.05, wide / 2 - 0.05, 0.03, 0.035, 1.0, 2.1, mat)
        p.box(-wide / 2, wide / 2, 0.03, 0.1, 0.93, 0.96, "MetalSteel")


def big_door(p, x, y, wide, high, inside=1):
    """A garage door rolled up under the ceiling, with its tracks. inside is -1 if the room lies towards -Y."""
    for s in (-1, 1):
        a = x + s * (wide / 2 + 0.06)
        p.box(a - 0.04, a + 0.04, *sorted((y, y + inside * 0.1)), 0.03, high + 0.2, "MetalSteel")
        p.box(a - 0.04, a + 0.04, *sorted((y, y + inside * high)), high + 0.2, high + 0.27, "MetalSteel")
    for i in range(5):
        a = y + inside * (0.35 + i * (high - 0.4) / 5)
        p.box(x - wide / 2, x + wide / 2, *sorted((a, a + inside * ((high - 0.4) / 5 - 0.03))), high + 0.2, high + 0.25, "PaintWhite")


# ---------- vehicles and animals ----------
def wheel(p, x, y, r, wide, hub="Chrome", side=1):
    p.tube((x - wide / 2, y, r), (x + wide / 2, y, r), r, "Tire", sides=22)
    p.tube((x + side * (wide / 2 - 0.02), y, r), (x + side * (wide / 2 + 0.015), y, r), r * 0.56, hub, sides=16)


def light_bar(p, y, z, wide=1.3):
    p.box(-wide / 2, wide / 2, y - 0.14, y + 0.14, z, z + 0.05, "PaintBlack")
    for s, mat in ((-1, "LightRed"), (1, "LightBlue")):
        p.box(*sorted((s * 0.12, s * wide / 2)), y - 0.13, y + 0.13, z + 0.05, z + 0.17, mat, 0.03)
    p.box(-0.12, 0.12, y - 0.12, y + 0.12, z + 0.05, z + 0.15, "PaintWhite")


def engine(Part):
    """A fire engine, nose towards +Y, 9 m long."""
    p = Part("BlocksFireEngine")
    p.box(-1.15, 1.15, -4.4, 4.2, 0.55, 0.85, "MetalDark")
    p.box(-1.25, 1.25, 1.5, 4.4, 0.75, 1.65, "FireRed", 0.08)
    p.box(-1.22, 1.22, 1.5, 4.32, 1.65, 2.55, "CarGlass", 0.06)
    p.box(-1.25, 1.25, 1.5, 4.36, 2.5, 2.85, "FireRed", 0.08)
    for y in (1.55, 2.85, 4.22):
        for s in (-1, 1):
            p.box(*sorted((s * 1.18, s * 1.255)), y - 0.06, y + 0.10, 1.6, 2.55, "FireRed")
    for s in (-1, 1):
        for y in (2.2, 3.55):
            p.box(*sorted((s * 1.25, s * 1.28)), y - 0.1, y + 0.1, 1.42, 1.47, "Chrome")
            p.box(*sorted((s * 1.245, s * 1.256)), y - 0.62, y - 0.605, 0.8, 1.65, "PaintBlack")
        p.box(*sorted((s * 1.25, s * 1.5)), 4.15, 4.25, 1.75, 2.3, "PaintBlack", 0.02)
        p.box(*sorted((s * 0.62, s * 1.1)), 4.38, 4.44, 1.05, 1.32, "Chrome", 0.02)
        p.box(*sorted((s * 0.68, s * 1.04)), 4.44, 4.45, 1.1, 1.27, "LampGlow")
    p.box(-0.55, 0.55, 4.38, 4.45, 0.98, 1.5, "Chrome")
    for i in range(5):
        p.box(-0.5, 0.5, 4.45, 4.46, 1.04 + i * 0.09, 1.08 + i * 0.09, "PaintBlack")
    p.box(-1.25, 1.25, 4.35, 4.85, 0.5, 0.85, "Chrome", 0.03)
    light_bar(p, 3.9, 2.85, 2.0)
    p.box(-1.2, 1.2, 0.55, 1.42, 0.75, 2.45, "MetalSteel")  # the pump panel
    for s in (-1, 1):
        for i, z in enumerate((1.05, 1.05, 1.5, 1.5)):
            y = 0.8 + (i % 2) * 0.36
            p.tube((s * 1.2, y, z), (s * 1.34, y, z), 0.075, "Chrome", sides=14)
        for i in range(6):
            y, z = 0.74 + (i % 3) * 0.24, 1.86 + (i // 3) * 0.26
            p.tube((s * 1.2, y, z), (s * 1.225, y, z), 0.085, "PaintWhite", sides=16)
    p.box(-1.25, 1.25, -4.4, 0.5, 0.75, 2.45, "FireRed", 0.03)
    for s in (-1, 1):
        for y0, y1, z0 in ((-0.95, 0.4, 0.85), (-2.6, -1.05, 1.5), (-4.25, -2.7, 0.85)):  # roll-up lockers
            p.box(*sorted((s * 1.25, s * 1.27)), y0, y1, z0, 2.35, "MetalSteel")
            for i in range(int((2.3 - z0) / 0.12)):
                p.box(*sorted((s * 1.27, s * 1.275)), y0, y1, z0 + 0.03 + i * 0.12, z0 + 0.045 + i * 0.12, "MetalDark")
            p.box(*sorted((s * 1.27, s * 1.3)), y0 + 0.1, y1 - 0.1, z0 + 0.05, z0 + 0.08, "Chrome")
        p.box(*sorted((s * 1.25, s * 1.262)), 1.6, 4.3, 1.12, 1.24, "PaintWhite")
        p.box(*sorted((s * 1.0, s * 1.03)), -4.3, 0.5, 2.85, 2.9, "Chrome")
        for y in (-4.2, -2.6, -1.0, 0.4):
            p.box(*sorted((s * 1.0, s * 1.03)), y, y + 0.03, 2.45, 2.88, "Chrome")
    for s in (-0.62, -0.2):  # ladder
        p.box(s - 0.03, s + 0.03, -4.6, 0.6, 2.95, 3.03, "MetalSteel")
    for i in range(17):
        p.box(-0.62, -0.2, -4.5 + i * 0.3, -4.46 + i * 0.3, 2.97, 3.01, "MetalSteel")
    for i in range(5):  # folded hose
        p.box(0.05 + i * 0.17, 0.2 + i * 0.17, -4.3, 0.3, 2.42, 2.72 + 0.03 * (i % 2), "HoseTan" if i % 2 else "PaintGold", 0.03)
    p.box(-1.2, 1.2, -4.75, -4.4, 0.5, 0.62, "MetalSteel")
    for s in (-1, 1):
        p.box(s * 1.05 - 0.09, s * 1.05 + 0.09, -4.43, -4.4, 1.0, 1.5, "LightRed", 0.01)
        for y in (3.0, -1.85):
            wheel(p, s * 1.02, y, 0.52, 0.34, "Chrome", s)
    p.done()


def ambulance(Part):
    """Nose towards +Y, 6.6 m long. The back doors stand open, and there is a cot inside."""
    p = Part("BlocksAmbulance")
    p.box(-0.95, 0.95, -3.2, 3.1, 0.45, 0.7, "MetalDark")
    p.box(-0.98, 0.98, 1.0, 2.3, 0.65, 1.35, "CarWhite", 0.05)
    p.box(-0.92, 0.92, 2.2, 3.3, 0.65, 1.28, "CarWhite", 0.12)
    p.box(-0.93, 0.93, 1.0, 2.2, 1.35, 2.05, "CarGlass", 0.05)
    p.box(-0.96, 0.96, 1.0, 2.12, 2.0, 2.18, "CarWhite", 0.05)
    p.box(-0.7, 0.7, 3.28, 3.33, 0.8, 1.15, "PaintBlack")
    p.box(-1.0, 1.0, 3.25, 3.5, 0.45, 0.7, "Chrome", 0.03)
    # The box behind the cab is hollow
    p.box(-1.12, 1.12, -3.2, 1.0, 0.7, 0.8, "MetalSteel")
    for s in (-1, 1):
        p.box(*sorted((s * 1.06, s * 1.12)), -3.2, 1.0, 0.8, 2.75, "CarWhite")
        p.box(*sorted((s * 1.12, s * 1.13)), -3.2, 1.0, 1.35, 1.6, "PaintRed")
        p.box(*sorted((s * 1.12, s * 1.135)), -1.9, -0.6, 1.8, 2.4, "CarGlass")
        p.box(*sorted((s * 1.1, s * 1.16)), -4.2, -3.2, 0.8, 2.68, "CarWhite")  # open doors
        p.box(*sorted((s * 0.68, s * 1.02)), 3.3, 3.34, 0.95, 1.15, "LampGlow")
        p.box(s * 0.95 - 0.1, s * 0.95 + 0.1, -3.22, -3.2, 2.45, 2.65, "LightRed")
        for y in (2.35, -1.9):
            wheel(p, s * 0.88, y, 0.38, 0.26, "Chrome", s)
    p.box(-1.06, 1.06, 0.92, 1.0, 0.8, 2.75, "CarWhite")
    p.box(-1.14, 1.14, -3.24, 1.04, 2.75, 2.83, "CarWhite")
    light_bar(p, 0.8, 2.83, 1.7)
    p.box(0.5, 1.06, -2.9, 0.8, 0.8, 1.2, "PaintNavy", 0.02)  # bench, cabinets, cot
    p.box(-1.06, -0.72, -2.9, 0.9, 1.6, 2.6, "PaintWhite", 0.01)
    p.box(-0.55, 0.1, -2.7, -0.7, 1.12, 1.24, "PaintWhite", 0.04)
    for x in (-0.5, 0.05):
        for y in (-2.6, -0.8):
            p.tube((x, y, 0.8), (x, y, 1.12), 0.02, "Chrome", sides=6)
    p.done()


def egg(p, c, r, mat, tilt=0.0, detail=2):
    """A ball stretched to three sizes, tipped nose-down by tilt degrees."""
    t = bmesh.new()
    bmesh.ops.create_icosphere(t, subdivisions=detail, radius=1)
    turn = Matrix.Rotation(math.radians(-tilt), 3, "X")
    for v in t.verts:
        v.co = turn @ Vector((v.co.x * r[0], v.co.y * r[1], v.co.z * r[2])) + Vector(c)
    p._take(t, mat)


def cow(Part, name, coat, patch=None):
    """Standing, head towards +Y. 1.4 m at the shoulder."""
    p = Part(name)
    big = 1.0 if patch else 1.12  # beef cattle are thicker
    egg(p, (0, -0.05, 0.92), (0.37 * big, 0.88, 0.43), coat, 0, 3)
    egg(p, (0, 0.50, 0.93), (0.31 * big, 0.42, 0.45), coat)
    egg(p, (0, -0.62, 1.02), (0.35 * big, 0.38, 0.35), coat)
    p.box(-0.16, 0.16, -0.8, 0.6, 1.2, 1.36, coat, 0.07)
    p.tube((0, 0.62, 1.05), (0, 1.06, 1.17), 0.30 * big, coat, 0.17, 14)
    egg(p, (0, 0.92, 0.92), (0.07, 0.24, 0.17), coat)
    egg(p, (0, 1.20, 1.16), (0.135, 0.29, 0.16), coat, 32)
    egg(p, (0, 1.40, 1.01), (0.10, 0.10, 0.085), "CowPink" if patch else "CowBlack")
    for s in (-1, 1):
        egg(p, (s * 0.22, 1.02, 1.24), (0.13, 0.04, 0.06), coat, 0, 1)
        egg(p, (s * 0.12, 1.20, 1.22), (0.025, 0.03, 0.03), "PaintBlack", 0, 1)
        for y, hip in ((0.55, 0.17), (-0.68, 0.17)):
            p.tube((s * hip, y, 0.90), (s * hip, y + 0.02, 0.42), 0.145, coat, 0.065, 10)
            p.tube((s * hip, y + 0.02, 0.43), (s * hip, y, 0.09), 0.058, "CowWhite" if patch else coat, 0.048, 10)
            p.tube((s * hip, y, 0.0), (s * hip, y + 0.01, 0.1), 0.075, "PaintBlack", 0.055, 10)
    p.tube((0, -0.96, 1.18), (0, -1.02, 0.55), 0.028, coat, 0.018, 8)
    egg(p, (0, -1.02, 0.47), (0.045, 0.045, 0.12), "CowBlack", 0, 1)
    if patch:  # milk cow
        egg(p, (0, -0.42, 0.52), (0.20, 0.24, 0.15), "CowPink")
        for s in (-1, 1):
            for y in (-0.5, -0.34):
                p.tube((s * 0.08, y, 0.42), (s * 0.08, y, 0.33), 0.02, "CowPink", 0.014, 8)
        for c, r in (((0.1, -0.5, 1.08), (0.30, 0.36, 0.33)), ((-0.12, 0.12, 1.03), (0.28, 0.34, 0.37)), ((0.14, 0.52, 1.07), (0.21, 0.26, 0.34)), ((0, 1.10, 1.24), (0.14, 0.17, 0.115))):
            egg(p, c, r, patch)
    p.done()


def tractor(Part):
    """Nose towards +Y."""
    p = Part("BlocksTractor")
    p.box(-0.3, 0.3, -1.6, 1.9, 0.75, 1.0, "MetalDark")
    p.box(-0.4, 0.4, 0.2, 2.0, 1.0, 1.72, "PaintRed", 0.1)
    p.box(-0.34, 0.34, 2.0, 2.03, 1.08, 1.6, "PaintBlack")
    for s in (-1, 1):
        p.box(s * 0.24 - 0.08, s * 0.24 + 0.08, 2.03, 2.04, 1.44, 1.56, "LampGlow")
        p.box(*sorted((s * 0.4, s * 0.41)), 0.5, 1.7, 1.2, 1.5, "PaintBlack")
        p.box(*sorted((s * 0.62, s * 1.2)), -1.5, 0.05, 1.72, 1.8, "PaintRed", 0.03)
        p.box(s * 0.68 - 0.05, s * 0.68 + 0.05, -1.35, -1.27, 1.7, 2.75, "PaintBlack")
        p.box(s * 0.68 - 0.05, s * 0.68 + 0.05, 0.05, 0.13, 1.2, 2.75, "PaintBlack")
        p.box(*sorted((s * 0.69, s * 0.70)), -1.27, 0.05, 1.8, 2.7, "CarGlass")
        wheel(p, s * 0.98, -0.75, 0.86, 0.5, "PaintGold", s)
        wheel(p, s * 0.82, 1.45, 0.5, 0.32, "PaintGold", s)
        for i in range(18):  # tread
            a = math.tau * i / 18
            p.box(s * 0.98 - 0.26, s * 0.98 + 0.26, -0.75 + math.cos(a) * 0.86 - 0.05, -0.75 + math.cos(a) * 0.86 + 0.05, 0.86 + math.sin(a) * 0.86 - 0.05, 0.86 + math.sin(a) * 0.86 + 0.05, "Tire")
    p.box(-0.78, 0.78, -1.45, 0.25, 2.72, 2.86, "PaintRed", 0.05)
    p.box(-0.64, 0.64, 0.06, 0.08, 1.72, 2.7, "CarGlass")
    p.box(-0.25, 0.25, -1.15, -0.65, 1.0, 1.45, "PaintBlack", 0.04)
    p.box(-0.25, 0.25, -1.25, -1.13, 1.4, 1.95, "PaintBlack", 0.04)
    p.tube((0, -0.3, 1.62), (0, -0.26, 1.66), 0.2, "PaintBlack", sides=18)
    p.tube((0.28, 0.9, 1.7), (0.28, 0.9, 2.6), 0.045, "MetalDark", sides=10)
    p.done()


def bale(Part):
    """A round bale lying on its side, 1.5 m."""
    p = Part("BlocksBale")
    p.tube((-0.62, 0, 0.74), (0.62, 0, 0.74), 0.75, "Hay", sides=26)
    for x in (-0.4, -0.13, 0.13, 0.4):
        p.tube((x - 0.015, 0, 0.74), (x + 0.015, 0, 0.74), 0.758, "PaintWhite", sides=26)
    p.done()


def logs(Part):
    """A stack of cut logs, 5 m long, lying along Y."""
    p = Part("BlocksLogs")
    n, r = 7, 0.24
    for k in range(4):
        for i in range(n - k):
            x, z = (i - (n - k - 1) / 2) * r * 2.06, r + k * r * 1.78
            q = r * (0.86 + 0.13 * ((i * 7 + k * 5) % 3) / 2)
            y = 0.1 * ((i * 3 + k) % 4)
            p.tube((x, -2.5 + y, z), (x, 2.4 + y, z), q, "Bark", q * 0.94, 12)
            for a, b, e in ((-2.5 + y, -2.512 + y, q), (2.4 + y, 2.412 + y, q * 0.94)):
                p.tube((x, *sorted((a, b))[:1], z), (x, *sorted((a, b))[1:], z), e * 0.93, "LogEnd", sides=12)
    p.done()


def crate(Part):
    """A wooden potato box, full."""
    p = Part("BlocksPotatoBox")
    for z in range(5):
        for s in (-1, 1):
            p.box(-0.6, 0.6, *sorted((s * 0.56, s * 0.6)), 0.16 + z * 0.19, 0.33 + z * 0.19, "Wood")
            p.box(*sorted((s * 0.56, s * 0.6)), -0.56, 0.56, 0.16 + z * 0.19, 0.33 + z * 0.19, "Wood")
    for x in (-0.5, 0, 0.5):
        p.box(x - 0.06, x + 0.06, -0.6, 0.6, 0, 0.14, "PoleWood")
    p.box(-0.56, 0.56, -0.56, 0.56, 0.14, 0.95, "Potatoes")
    p.ball((0, 0, 0.92), 0.5, "Potatoes", 0.35, 0.5)
    p.done()


# ---------- the real three ----------
def fire_station(Site, put):
    w = Place(Site, put, "FireStation", REAL["fire"])
    p, g = w.p, w.own(SHAPE["fire"])
    front, back = g.intersection(box(-60, -9.3, 60, 60)), g.intersection(box(-60, -60, 60, -9.3))
    top = 27.0
    doors = [(x, top, 4.4, 0.0, 4.5, "open") for x in (8.0, 15.0)]
    ins = [(3.0, 19.2, 1.1, 0.0, 2.2, "door")]
    outs = [(-9.0, top, 1.8, 0.0, 2.4, "door"), (-4.2, top, 4.2, 0.8, 2.5, "glass"), (-12.8, top, 2.6, 0.8, 2.5, "glass")]
    shell(p, front, 6.0, "BrickRed", "StoneGrey", doors + outs, (4.2, 1.6, 1.3, 1.2), ((4.75, 5.1, "Concrete"),))
    shell(p, back, 4.4, "BrickRed", "StoneGrey", (), (4.2, 1.6, 1.3, 1.2))
    room(w, 3.2, 20.5, 8.0, top - 0.42, 5.1, "JailBlockwork", "JailFloor", "MetalWhite", doors + ins, "PaintRed", (3, 3))
    room(w, -15.2, 2.98, 17.0, top - 0.42, 3.0, "DrywallWhite", "Lino", "DrywallWhite", outs + ins, None, (3, 2))
    for x in (8.0, 15.0):
        big_door(p, x, top - 0.42, 4.4, 4.5, -1)
        p.box(x - 2.35, x + 2.35, top - 0.02, top + 0.0, 0.0, 0.035, "RoadPaint")
        for s in (-1, 1):
            p.tube((x + s * 2.6, top + 0.6, 0), (x + s * 2.6, top + 0.6, 1.1), 0.1, "PaintGold", sides=12)
            p.box(x + s * 2.15 - 0.06, x + s * 2.15 + 0.06, 10.0, top - 0.5, 0.03, 0.034, "RoadYellow")
    w.put("BlocksFireEngine", 8.0, 17.4)
    w.put("BlocksAmbulance", 15.0, 20.6)
    # Racks of turnout gear along the back wall, hoses on the side wall, tools between the bays
    for i in range(10):
        x = 4.4 + i * 0.75
        for a in (x, x + 0.72):
            p.box(a - 0.015, a + 0.015, 8.0, 8.5, 0.03, 2.0, "MetalDark")
        p.box(x, x + 0.72, 8.0, 8.5, 1.68, 1.72, "MetalDark")
        p.box(x + 0.14, x + 0.58, 8.12, 8.4, 0.85, 1.55, "HoseTan", 0.07)
        p.box(x + 0.14, x + 0.58, 8.11, 8.41, 1.0, 1.08, "PaintGold")
        egg(p, (x + 0.36, 8.27, 1.8), (0.15, 0.19, 0.12), "FireRed" if i % 3 else "PaintBlack")
        for s in (0.22, 0.5):
            p.box(x + s - 0.06, x + s + 0.06, 8.1, 8.38, 0.04, 0.38, "PaintBlack", 0.03)
    for i in range(4):  # rolled hoses
        y = 12.0 + i * 1.1
        p.tube((20.5, y, 1.5), (20.3, y, 1.5), 0.36, "HoseTan", sides=22)
        p.tube((20.3, y, 1.5), (20.29, y, 1.5), 0.12, "Chrome", sides=12)
    p.box(19.7, 20.5, 17.5, 21.5, 0.03, 0.95, "MetalRed", 0.02)  # workbench
    p.box(19.65, 20.5, 17.45, 21.55, 0.95, 1.0, "Wood")
    # The crew room
    lockers(p, 0.0 + 1.9, 17.0, 5, 0, "MetalRed")
    counter(p, -7.0, -1.0, 17.02, 17.65, "Wood", "GraniteDark", 0.95)
    p.box(-0.9, 0.0, 17.02, 17.75, 0.03, 1.9, "MetalSteel", 0.01)
    p.box(-4.9, -4.1, 17.05, 17.68, 0.95, 0.97, "PaintBlack")
    p.box(-7.0, -2.0, 17.02, 17.38, 1.5, 2.2, "Wood", 0.01)
    for x in (-4.6, -3.2):
        w.put("ShopTable", x, 20.4)
        for a, b, t in ((0, 0.7, 180), (0, -0.7, 0)):
            w.put("ShopChair", x + a, 20.4 + b, t)
    w.put("ShopSofa", -12.0, 23.6, 180)
    w.put("ShopArmchair", -14.2, 21.4, -90)
    w.put("ShopCoffeeTable", -12.0, 22.0)
    w.put("ShopTV", -12.0, 17.0, 0, 1.3)
    w.put("ShopDesk", -4.0, 24.4, 0)
    w.put("ShopChair", -4.0, 23.5, 0)
    chalkboard(p, 2.98, 23.0, 90, 3.0)
    # The hose-drying tower
    p.box(21.0, 24.2, 4.4, 7.6, 5.4, 10.5, "BrickRed")
    p.box(20.8, 24.4, 4.2, 7.8, 10.5, 10.75, "Concrete")
    for z in (7.0, 8.2, 9.4):
        for y, t in ((7.6, 0), (4.4, 180)):
            with p.moved(22.6, y, t):
                p.box(-0.9, 0.9, 0, 0.03, z, z + 0.7, "MetalDark")
    works.roof_kit(p, ((-8, 12), (4, 4), (-6, -20)), 5.5)
    w.clear(3, 20, top, top + 36)
    w.clear(-11, -7, top, top + 8)
    w.work("engine", 5.6, 21.0)
    w.work("gear racks", 8.0, 9.6)
    w.work("ambulance, back doors", 15.0, 15.2)
    w.work("captain's desk, visitor side", -4.0, 25.6)
    w.work("front door", -9.0, top + 1.5)
    w.done()


def police_station(Site, put):
    w = Place(Site, put, "PoliceStation", REAL["police"])
    p, g = w.p, w.own(SHAPE["police"])
    east, west = g.intersection(box(16.45, -60, 90, 60)), g.intersection(box(-90, -60, 16.45, 60))
    top = 17.55
    outs = [(40.0, top, 2.0, 0.0, 2.4, "door"), (35.0, top, 4.4, 0.8, 2.5, "glass"), (45.0, top, 4.4, 0.8, 2.5, "glass"), (53.0, top, 3.0, 1.0, 2.5, "glass")]
    ins = [(32.0, 5.95, 1.1, 0.0, 2.2, "door"), (48.55, 12.0, 1.1, 0.0, 2.2, "door"), (48.55, 4.0, 1.1, 0.0, 2.2, "door")]
    shell(p, east, 5.6, "BrickPale", "StoneGrey", outs, (5.0, 1.8, 1.2, 1.3), ((3.2, 3.5, "PaintNavy"),))
    shell(p, west, 4.6, "BrickBrown", "StoneGrey", (), (5.0, 1.5, 1.1, 1.5), ((3.9, 4.2, "BrickRed"),))
    with p.moved(-8, 5, -45):
        p.box(-11, 11, -5.5, 5.5, 4.0, 7.0, "BrickBrown")
        p.box(-11.2, 11.2, -5.7, 5.7, 7.0, 7.2, "Concrete")
    room(w, 28.0, 48.4, 6.0, top - 0.57, 3.1, "DrywallWhite", "Lino", "DrywallWhite", outs + ins, "PaintNavy", (4, 2))   # lobby
    room(w, 20.0, 48.4, -2.2, 5.8, 3.1, "DrywallWhite", "CarpetGrey", "DrywallWhite", ins, None, (4, 2))               # squad room
    room(w, 48.6, 62.8, -2.2, top - 0.57, 3.1, "JailBlockwork", "JailFloor", "DrywallWhite", outs + ins, "JailStripe", (3, 3))  # booking
    # Lobby: benches by the door, a long front desk behind glass
    counter(p, 34.0, 45.0, 10.0, 10.8, "Wood", "GraniteDark", 1.1)
    p.box(34.0, 45.0, 10.38, 10.40, 1.1, 2.0, "Glass")
    for x in (34.0, 37.6, 41.4, 44.94):
        p.box(x, x + 0.06, 10.34, 10.44, 1.1, 2.1, "MetalSteel")
    for x in (35.8, 39.5, 43.2):
        p.box(x - 0.3, x + 0.3, 9.7 + 0.45, 9.7 + 0.5, 1.12, 1.5, "PaintBlack", 0.01)
        w.put("ShopChair", x, 9.2, 0)
    for x in (30.4, 46.6):
        p.box(x - 1.1, x + 1.1, 16.2, 16.7, 0.4, 0.46, "Wood", 0.01)
        p.box(x - 1.1, x + 1.1, 16.72, 16.78, 0.46, 0.9, "Wood", 0.01)
        for s in (-0.9, 0.9):
            p.box(x + s - 0.03, x + s + 0.03, 16.25, 16.7, 0.03, 0.4, "MetalDark")
    w.put("ShopPlant", 28.7, 12.0)
    chalkboard(p, 28.0, 13.6, -90, 2.4, "Cardboard")
    # Squad room
    for x in (23.5, 28.0, 36.5, 41.0):
        for y, t in ((3.6, 0), (0.0, 180)):
            w.put("ShopDesk", x, y, t)
            w.put("ShopChair", x, y + (-0.85 if t == 0 else 0.85), t)
    chalkboard(p, 20.0, 1.8, -90, 5.0)
    lockers(p, 45.5, -2.2, 8, 0, "MetalBlue")
    # Booking: two holding cells, a height chart, a counter for prints and an evidence cage
    for x in (50.6, 53.4):
        w.put("JailCell", x, 1.3)
        p.box(x - 1.3, x + 1.3, 1.25, 1.35, 2.85, 3.1, "JailBlockwork")
    p.box(52.0, 52.0 + 0.1, -2.1, 1.3, 0.03, 3.1, "JailBlockwork")
    counter(p, 57.5, 61.5, 6.6, 7.4, "MetalSteel", "PaintWhite", 1.05)
    p.box(58.2, 58.8, 6.8, 7.2, 1.05, 1.3, "PaintBlack", 0.02)
    p.box(60.2, 60.7, 6.75, 7.25, 1.05, 1.12, "GlassBlue")
    for i in range(9):
        p.box(62.78, 62.795, 11.0, 13.0, 1.3 + i * 0.1, 1.305 + i * 0.1, "PaintBlack")
    for i in range(7):
        p.box(56.2 + i * 0.95, 56.24 + i * 0.95, 0.6, 0.64, 0.03, 3.1, "JailSteel")
    for z in (0.1, 1.0, 1.9, 2.8):
        p.box(56.2, 62.8, 0.6, 0.63, z, z + 0.03, "JailSteel")
    for z in (0.5, 1.1, 1.7, 2.3):
        p.box(57.0, 62.5, -2.1, -1.6, z, z + 0.04, "MetalSteel")
        for i in range(6):
            p.box(57.2 + i * 0.88, 57.75 + i * 0.88, -2.05, -1.65, z + 0.04, z + 0.34, "Cardboard", 0.01)
    # Outside: a canopy, blue lamps by the door, and a sally port on the west side
    with p.moved(40.0, top):
        civic.canopy(p, -3.4, 3.4, 3.0, 2.9, (-2.6, 2.6), "PaintWhite", "PaintNavy", 0.45)
        for s in (-1, 1):
            p.box(s * 1.5 - 0.1, s * 1.5 + 0.1, 0.05, 0.25, 1.9, 2.3, "LightBlue", 0.02)
    with p.moved(-49.6, -2.85, 90):
        works.roll(p, 0, 3.4, 3.1, "MetalWhite")
    works.roof_kit(p, ((25, 8), (52, 8), (-25, 2), (-25, -12)), 4.0)
    for i, y in enumerate((4.5, 9.0, 13.5)):  # on the lot along the east wall
        w.put("BlocksSquad", 68.4, y, 90, 0.0)
        w.put("BlocksLightBar", 68.2, y, 90, 1.46)
    w.clear(64.2, 73, 1, 16)
    w.clear(36, 44, top, top + 14)
    w.work("front desk, visitor side", 39.5, 12.0)
    w.work("front desk, officer side", 39.5, 8.8)
    w.work("booking counter", 59.5, 8.2)
    w.work("squad room", 32.0, 1.8)
    w.work("squad cars", 65.6, 9.0)
    w.work("front door", 40.0, top + 1.5)
    w.done()


def college(Site, put):
    """The long low building's real entrance porch, with a hall, a classroom and a training room behind it."""
    w = Place(Site, put, "College", REAL["college"])
    p, g, x = w.p, w.own(SHAPE["college"]), 3.65
    outs = [(x, 44.9, 3.6, 0.0, 2.6, "door"), (20.2, 30.4, 3.0, 0.8, 2.6, "glass"), (24.2, 30.4, 3.0, 0.8, 2.6, "glass"), (28.2, 30.4, 3.0, 0.8, 2.6, "glass"),
            (-13.0, 30.2, 3.0, 0.8, 2.6, "glass"), (-18.0, 30.3, 3.0, 0.8, 2.6, "glass"), (-23.0, 30.1, 3.0, 0.8, 2.6, "glass"), (-0.5, 36.0, 5.0, 0.6, 2.7, "glass"), (7.8, 36.0, 5.0, 0.6, 2.7, "glass")]
    ins = [(x, 29.05, 5.0, 0.0, 2.8, "open"), (15.7, 23.0, 1.1, 0.0, 2.2, "open"), (-8.4, 23.0, 1.1, 0.0, 2.2, "open")]
    shell(p, g, 4.6, "BrickOrange", "StoneTan", outs, (3.2, 1.5, 1.7, 0.9), ((3.7, 4.0, "PaintNavy"),))
    p.box(-20, 20, -2, 7, 4.0, 5.6, "MetalSteel")  # the long raised strip down the middle of the roof
    p.box(-20.2, 20.2, -2.2, 7.2, 5.6, 5.75, "MetalDark")
    with p.moved(0, 7):
        civic.glazing(p, -19, 19, 4.3, 5.4, 2.0)
    room(w, 0.0, 7.3, 29.1, 44.4, 2.9, "DrywallWhite", "Lino", "DrywallWhite", outs + ins, None, (1, 4))
    room(w, -8.3, 15.6, 17.5, 29.0, 3.2, "DrywallWhite", "Lino", "DrywallWhite", ins, "PaintNavy", (5, 3))
    room(w, 15.8, 31.0, 17.5, 29.9, 3.2, "DrywallWhite", "CarpetGrey", "DrywallWhite", outs + ins, None, (4, 3))
    room(w, -29.6, -8.5, 19.0, 29.5, 3.2, "DrywallWhite", "Lino", "DrywallWhite", outs + ins, None, (4, 2))
    with p.moved(x, 44.9):
        civic.canopy(p, -5.0, 5.0, 4.0, 3.1, (-4.0, 4.0), "PaintWhite", "PaintNavy", 0.6)
    # Hall: the registrar's counter where tuition is paid, tables, notice boards
    counter(p, -2.5, 6.0, 19.8, 20.5, "Wood", "GraniteDark", 1.05)
    for a in (0.0, 3.6):
        p.box(a - 0.3, a + 0.3, 19.95, 20.0, 1.08, 1.45, "PaintBlack", 0.01)
        w.put("ShopChair", a, 19.0)
    chalkboard(p, 1.8, 17.5, 0, 6.0, "PaintNavy")
    for a, b in ((-5.6, 26.4), (10.4, 26.4), (12.4, 20.8), (-5.8, 20.2)):
        w.put("ShopTable", a, b)
        for i in range(4):
            t = math.tau * i / 4
            w.put("ShopChair", a + math.sin(t) * 0.68, b + math.cos(t) * 0.68, 180 - math.degrees(t))
    for a in (-1.0, 8.2):
        w.put("ShopPlant", a, 28.2)
    lockers(p, 9.6, 17.5, 8, 0, "MetalGreen")
    # Classroom: four rows facing the board
    chalkboard(p, 31.0, 23.6, 90, 6.0)
    w.put("ShopDesk", 28.9, 23.6, 90)
    for i in range(5):
        for j in range(5):
            a, b = 17.6 + i * 1.75, 18.7 + j * 2.35
            if i == 0 and 22.0 < b < 24.2:
                continue  # keep the way in clear
            p.box(a + 0.35, a + 0.85, b - 0.45, b + 0.45, 0.70, 0.74, "Wood", 0.008)
            for c in (-0.38, 0.38):
                p.box(a + 0.38, a + 0.82, b + c - 0.02, b + c + 0.02, 0.03, 0.70, "MetalSteel")
            w.put("ShopChair", a, b, -90)
    # Training room: beds, practice dummies, a door to force and a ladder
    for i in range(4):
        a = -27.6 + i * 3.4
        p.box(a - 0.5, a + 0.5, 19.2, 21.2, 0.45, 0.62, "PaintWhite", 0.05)
        p.box(a - 0.48, a + 0.48, 19.22, 21.18, 0.32, 0.45, "MetalSteel", 0.01)
        for c in (-0.42, 0.42):
            for d in (19.35, 21.05):
                p.tube((a + c, d, 0.03), (a + c, d, 0.33), 0.025, "Chrome", sides=8)
        p.box(a - 0.35, a + 0.35, 19.3, 19.65, 0.62, 0.72, "CowWhite", 0.05)
        if i % 2 == 0:
            dummy(p, a, 20.3, 0.68)
        p.box(a + 0.9, a + 1.3, 19.05, 19.45, 0.03, 1.1, "MetalSteel", 0.01)
        p.box(a + 0.95, a + 1.25, 19.05, 19.35, 1.15, 1.45, "PaintBlack", 0.01)
        p.box(a + 0.98, a + 1.22, 19.35, 19.355, 1.18, 1.42, "Screen")
    for a in (-24.5, -20.5):
        p.box(a - 0.6, a + 0.6, 24.6, 26.6, 0.03, 0.06, "PaintNavy", 0.01)
        dummy(p, a, 25.5, 0.12)
    p.box(-13.2, -12.1, 27.0, 27.1, 0.03, 2.3, "Wood")
    p.box(-13.05, -12.25, 26.98, 27.12, 0.05, 2.15, "MetalDark")
    for s in (-13.3, -12.0):
        p.box(s - 0.07, s + 0.07, 26.6, 27.5, 0.03, 0.12, "PoleWood")
        p.box(s - 0.07, s + 0.07, 26.98, 27.12, 0.12, 2.4, "PoleWood")
    w.clear(x - 5, x + 5, 44, 62)
    w.work("registrar's counter", 1.8, 21.6)
    w.work("classroom", 20.4, 23.0)
    w.work("training room", -16.0, 23.4)
    w.work("front door", x, 46.6)
    w.done()


def dummy(p, x, y, z):
    """A practice dummy on its back, head towards -Y."""
    egg(p, (x, y - 0.72, z + 0.06), (0.10, 0.13, 0.10), "HoseTan")
    p.box(x - 0.21, x + 0.21, y - 0.55, y + 0.05, z - 0.06, z + 0.15, "PaintNavy", 0.07)
    for s in (-1, 1):
        p.tube((x + s * 0.1, y, z + 0.04), (x + s * 0.13, y + 0.8, z + 0.02), 0.075, "PaintBlack", 0.05, 10)
        p.tube((x + s * 0.25, y - 0.48, z + 0.05), (x + s * 0.3, y + 0.1, z + 0.02), 0.05, "HoseTan", 0.04, 10)


# ---------- farms ----------
def shed(p, x0, x1, y0, y1, eave, rise, wall, roof="MetalSteel", openings=(), posts=4.5, open_sides=()):
    """A gabled farm building with its ridge along Y and rafters showing. open_sides is any of N, S, W, E."""
    mx, half, k = (x0 + x1) / 2, (x1 - x0) / 2, rise / ((x1 - x0) / 2)
    for way, x, y, turn, L in (("N", mx, y1, 0, 2 * half), ("S", mx, y0, 180, 2 * half), ("W", x0, (y0 + y1) / 2, 90, y1 - y0), ("E", x1, (y0 + y1) / 2, -90, y1 - y0)):
        here = on_side(openings, x, y, turn, L, 0.4)
        with p.moved(x, y, turn):
            if way not in open_sides:
                p.wall(-L / 2 + 0.003, L / 2 - 0.003, 0, eave, -0.12, 0, [q[:4] for q in here], wall)
                p.wall(-L / 2 - 0.02, L / 2 + 0.02, 0, 0.8, 0, 0.03, within([q[:4] for q in here], 0, 0.8), "Concrete")
                for a, b, z0, z1, kind in here:
                    for u in (a - 0.12, b):
                        p.box(u, u + 0.12, -0.16, 0.05, 0, z1 + 0.12, "PaintWhite")
                    p.box(a, b, -0.16, 0.05, z1, z1 + 0.12, "PaintWhite")
            if way in "NS":
                profile(p, [(-L / 2, eave), (L / 2, eave), (0, eave + rise)], -0.12, 0, wall)
    n = max(1, round((y1 - y0) / posts))
    for i in range(n + 1):
        y = y0 + 0.2 + (y1 - y0 - 0.4) * i / n
        for s in (-1, 1):
            p.box(mx + s * (half - 0.22) - 0.1, mx + s * (half - 0.22) + 0.1, y - 0.1, y + 0.1, 0, eave, "PoleWood")
            quad(p, [(mx + s * half, y - 0.06, eave - 0.28), (mx, y - 0.06, eave + rise - 0.28), (mx, y - 0.06, eave + rise - 0.02), (mx + s * half, y - 0.06, eave - 0.02)][::s], "PoleWood", 0.12)
        p.box(mx - half + 0.2, mx + half - 0.2, y - 0.05, y + 0.05, eave - 0.25, eave - 0.03, "PoleWood")
    for s in (-1, 1):
        q = [(mx + s * (half + 0.5), y1 + 0.4, eave - 0.5 * k), (mx, y1 + 0.4, eave + rise), (mx, y0 - 0.4, eave + rise), (mx + s * (half + 0.5), y0 - 0.4, eave - 0.5 * k)]
        quad(p, [(a, b, c + 0.1) for a, b, c in q][::s], roof, 0.1)
    p.box(mx - 0.25, mx + 0.25, y0 - 0.4, y1 + 0.4, eave + rise + 0.05, eave + rise + 0.16, roof)


def rails(p, a, b, high=1.6, n=5, mat="MetalSteel"):
    """A pipe fence from a to b."""
    L = math.dist(a, b)
    k = max(1, round(L / 3.0))
    for i in range(k + 1):
        x, y = a[0] + (b[0] - a[0]) * i / k, a[1] + (b[1] - a[1]) * i / k
        p.tube((x, y, 0), (x, y, high + 0.08), 0.045, mat, sides=8)
    for i in range(n):
        z = 0.3 + (high - 0.3) * i / (n - 1)
        p.tube((*a, z), (*b, z), 0.026, mat, sides=6)


def lamps(w, xs, ys, z):
    for x in xs:
        for y in ys:
            w.put("ShopTube", x, y, 90, z)


def dairy_farm(Site, put):
    """A barn with open sides and rows of stalls, and a milking parlor with six cows a side. The milker stands low, between them."""
    w = Place(Site, put, "FarmDairy", FARMS["dairy"])
    p = w.p
    shed(p, -32, -14, -24, 24, 3.6, 3.0, "RibWhite", "MetalGreen", (), 4.8, "WENS")
    p.box(-32, -14, -24, 24, 0, 0.03, "JailFloor")
    p.box(-23.9, -22.1, -23.6, 23.6, 0.03, 0.06, "Hay")  # feed down the middle
    for s in (-1, 1):
        rails(p, (-23 + s * 1.5, -23.5), (-23 + s * 1.5, 23.5), 1.2, 3)
        x = -23 + s * 8.2
        p.box(*sorted((x, x - s * 2.3)), -23.6, 23.6, 0.03, 0.2, "Concrete")
        p.box(*sorted((x, x - s * 2.2)), -23.5, 23.5, 0.2, 0.26, "Sawdust")
        for i in range(39):
            y = -23.4 + i * 1.23
            for z in (0.6, 1.1):
                p.tube((x, y, z), (x - s * 2.0, y, z), 0.025, "MetalSteel", sides=6)
            p.tube((x - s * 2.0, y, 0.6), (x - s * 2.0, y, 1.1), 0.025, "MetalSteel", sides=6)
            if i % 4 == 1 and i < 38:
                w.put("CowDairy", x - s * 1.35, y + 0.6, 90 if s < 0 else -90, 0.26)
            if i % 5 == 2:
                w.put("CowDairy", -23 + s * 2.95, y, 90 if s > 0 else -90)
    lamps(w, (-27.5, -18.5), (-18, -6, 6, 18), 3.3)
    # The parlor, joined to the barn by a short lane
    door, lane, cows_out, milk = (6.0, 12.0, 1.2, 0, 2.2, "open"), (-6.0, 2.0, 3.0, 0, 2.6, "open"), (10.0, 6.0, 1.2, 0, 2.2, "open"), (10.0, -1.0, 1.1, 0, 2.2, "open")
    shed(p, -6, 10, -12, 12, 3.3, 2.4, "RibWhite", "MetalGreen", (door, lane, milk, (0, 12, 2.4, 1.0, 2.3, "open")), 4.0)
    p.box(-6, 10, -12, 12, 0, 0.03, "JailFloor")
    for a, b in ((-14, 0.4), (-14, 3.6)):
        rails(p, (a, b), (-6, b))
    p.box(-14, -6, 0.4, 3.6, 0, 0.03, "Concrete")
    for s in (-1, 1):
        x = 2.0 + s * 1.3
        far = x + s * 2.4
        p.box(*sorted((x, far)), -9.0, 6.4, 0.03, 0.75, "Concrete")
        quad(p, [(x, 6.4, 0.75), (far, 6.4, 0.75), (far, 9.6, 0.03), (x, 9.6, 0.03)][::s], "Concrete", 0.04)  # ramp
        for z in (1.35, 1.75):
            p.tube((x + s * 0.12, -9, z), (x + s * 0.12, 6.4, z), 0.03, "Chrome", sides=8)
            p.tube((far - s * 0.08, -9, z), (far - s * 0.08, 6.4, z), 0.03, "Chrome", sides=8)
        p.tube((x - s * 0.1, -9, 2.45), (x - s * 0.1, 6.4, 2.45), 0.05, "Chrome", sides=10)
        for i in range(6):
            y = -7.9 + i * 2.5
            p.tube((x + s * 0.12, y + 0.9, 0.75), (x + s * 0.12, y + 0.9, 1.8), 0.03, "Chrome", sides=8)
            p.tube((x - s * 0.1, y, 2.45), (x - s * 0.12, y, 1.25), 0.018, "Rubber", sides=6)
            p.tube((x - s * 0.12, y, 1.12), (x - s * 0.12, y, 1.25), 0.07, "Chrome", 0.05, 12)
            for a, b in ((-0.05, -0.05), (0.05, -0.05), (-0.05, 0.05), (0.05, 0.05)):
                p.tube((x - s * 0.12 + a, y + b, 0.92), (x - s * 0.12 + a, y + b, 1.12), 0.018, "Rubber", sides=6)
            p.box(*sorted((x - s * 0.02, x - s * 0.14)), y + 0.35, y + 0.6, 1.5, 1.85, "PaintBlue", 0.02)
            p.box(*sorted((x - s * 0.14, x - s * 0.145)), y + 0.4, y + 0.55, 1.68, 1.8, "Screen")
            if i % 3 != 1 or s > 0:
                w.put("CowDairy", x + s * 1.25, y, -40 * s, 0.75)
    p.box(5.9, 6.0, -12, -2.4, 0.03, 3.2, "JailBlockwork")
    p.box(6.0, 10, -2.5, -2.4, 0.03, 3.2, "JailBlockwork")
    p.box(5.9, 6.0, -0.2, 6.4, 0.03, 3.2, "JailBlockwork")
    p.tube((8.1, -10.4, 1.25), (8.1, -4.4, 1.25), 1.0, "Chrome", sides=28)  # the milk tank
    for y in (-10.4, -4.4):
        p.ball((8.1, y, 1.25), 1.0, "Chrome", 1.0, 0, 3)
    for y in (-9.4, -5.4):
        p.box(7.4, 8.8, y - 0.12, y + 0.12, 0.03, 0.6, "MetalSteel")
    p.tube((8.1, -7.4, 2.2), (8.1, -7.4, 2.45), 0.3, "Chrome", sides=16)
    lamps(w, (-1.5, 5.4), (-8, -2, 4, 9), 3.0)
    works.silo(p, -10, -14, 3.0, 17, "Concrete")
    works.silo(p, -10, -21.5, 3.0, 20, "Concrete")
    works.silo(p, 3, -17, 1.4, 5, "MetalWhite", 2.6)
    for i in range(8):
        w.put("BlocksBale", -38 + (i % 2) * 1.6, -18 + (i // 2) * 1.7, 0, 0.0)
    w.put("BlocksTractor", -11, 12, 150, 0.0)
    pasture = [(-64, -24), (-41, -24), (-41, 24), (-64, 24)]
    for a, b in zip(pasture, pasture[1:] + pasture[:1]):
        rails(p, a, b, 1.3, 3, "PoleWood")
    for i, (x, y) in enumerate(((-58, -14), (-50, -8), (-47, 6), (-59, 10), (-53, 18), (-45, -19))):
        w.put("CowDairy", x, y, i * 67, 0.0)
    w.clear(-66, 14, -28, 28)
    w.work("milker's floor", 2.0, -1.5)
    w.work("milk tank", 6.6, -7.4)
    w.work("feed lane", -23.0, 0.0)
    w.work("yard", 6.0, 16.0)
    w.done()


def cattle_farm(Site, put):
    """Pens, a curved alley to the squeeze chute, and a loading ramp with a trailer backed up to it."""
    w = Place(Site, put, "FarmCattle", FARMS["cattle"])
    p = w.p
    shed(p, -28, -14, -18, 18, 4.0, 2.0, "BoardsDark", "MetalRed", (), 4.5, "E")
    p.box(-28, -14, -18, 18, 0, 0.02, "Hay")
    p.box(-14, 14, -18, 18, 0, 0.02, "Dirt")
    for i in range(6):
        w.put("BlocksBale", -26.6, -15.5 + i * 1.7, 0, 0.02)
        if i < 5:
            w.put("BlocksBale", -26.6, -14.65 + i * 1.7, 0, 1.36)
    lamps(w, (-21,), (-12, 0, 12), 3.7)
    for a, b in (((-14, 18), (14, 18)), ((14, 18), (14, 3.2)), ((14, 0), (14, -18)), ((14, -18), (-14, -18)), ((0, -18), (0, 0)), ((0, 0), (14, 0)), ((-14, 0), (-3, 0)), ((3.2, 3.2), (14, 3.2)), ((0, 0), (0, 5.8))):
        rails(p, a, b)
    # Crowd pen: a half circle of solid sheeting that narrows into the alley
    for i in range(8):
        a0, a1 = math.pi / 2 * i / 8, math.pi / 2 * (i + 1) / 8
        q = [(3.2 - 3.2 * math.cos(a), 5.8 + 3.2 * math.sin(a) * 0.9) for a in (a0, a1)]
        quad(p, [(*q[0], 0), (*q[1], 0), (*q[1], 1.6), (*q[0], 1.6)], "MetalSteel", 0.04)
    rails(p, (3.2, 8.7), (9.0, 8.7))
    rails(p, (3.2, 7.9), (9.0, 7.9))
    # Squeeze chute
    p.box(9.0, 11.6, 7.75, 8.85, 0.02, 0.12, "MetalDark")
    for y in (7.8, 8.8):
        for x in (9.1, 10.3, 11.5):
            p.box(x - 0.05, x + 0.05, y - 0.05, y + 0.05, 0.1, 2.2, "PaintGreen")
        for z in (0.35, 0.7, 1.05, 1.4):
            p.box(9.1, 11.5, y - 0.02, y + 0.02, z, z + 0.12, "PaintGreen")
        p.box(9.05, 11.55, y - 0.06, y + 0.06, 2.1, 2.2, "PaintGreen")
    for s in (-1, 1):  # head gate
        p.box(11.5, 11.56, *sorted((8.3 + s * 0.13, 8.3 + s * 0.42)), 0.12, 2.05, "PaintGold", 0.02)
    p.tube((10.8, 7.7, 1.9), (10.8, 7.1, 1.2), 0.03, "PaintRed", sides=8)
    p.box(9.4, 10.6, 6.3, 6.9, 0.02, 0.85, "Wood", 0.01)  # table with the vaccine cooler and tags
    p.box(9.5, 9.95, 6.4, 6.8, 0.85, 1.12, "PaintBlue", 0.02)
    # Loading ramp, rising 1.15 m to a trailer
    quad(p, [(14.0, 0.2, 0.05), (21.0, 0.2, 1.15), (21.0, 3.0, 1.15), (14.0, 3.0, 0.05)][::1], "Wood", 0.12)
    for i in range(16):
        x = 14.3 + i * 0.42
        p.box(x, x + 0.06, 0.25, 2.95, 0.05 + (x - 14) * 0.157, 0.12 + (x - 14) * 0.157, "PoleWood")
    for y in (0.15, 3.05):
        quad(p, [(14.0, y, 0.0), (21.0, y, 0.95), (21.0, y, 2.85), (14.0, y, 1.75)], "Wood", 0.05)
        for x in (14.0, 16.4, 18.7, 21.0):
            p.box(x - 0.07, x + 0.07, y - 0.09, y + 0.09, 0, 1.8 + (x - 14) * 0.157, "PoleWood")
    w.put("BlocksStockTrailer", 21.15, 1.6, -90, 0.0)
    for x0, x1, y in ((-12.5, -4, 16.4), (3, 11, -16.4)):  # feed bunks
        p.box(x0, x1, y - 0.45, y + 0.45, 0.25, 0.32, "Concrete")
        for s in (-1, 1):
            p.box(x0, x1, y + s * 0.4 - 0.05, y + s * 0.4 + 0.05, 0.02, 0.7, "Concrete")
        p.box(x0 + 0.05, x1 - 0.05, y - 0.33, y + 0.33, 0.32, 0.5, "Hay")
    p.tube((-2.5, 14.5, 0), (-2.5, 14.5, 0.6), 1.2, "MetalSteel", sides=24)
    p.tube((-2.5, 14.5, 0.6), (-2.5, 14.5, 0.602), 1.12, "PoolWater", sides=24)
    for i, (x, y) in enumerate(((-9, 12), (-6, 6), (-11, 4), (-8, -6), (-4, -12), (-10, -14), (4, -6), (9, -10), (6, -14), (11, -5), (5, 14), (9, 15), (-19, 8), (-20, -8))):
        w.put("CowBeef", x, y, i * 83)
    w.put("CowBeef", 10.2, 8.3, -90, 0.12)
    w.put("BlocksTractor", 19, -11, 40, 0.0)
    w.clear(-32, 38, -22, 22)
    w.work("squeeze chute", 10.8, 6.5 - 0.9)
    w.work("loading ramp", 13.0, 1.6)
    w.work("feed bunk", -8.0, 15.2)
    w.work("hay", -24.4, -11.0)
    w.done()


def stock_trailer(Part):
    """Back door at 0,0 and its nose towards +Y, 7 m."""
    p = Part("BlocksStockTrailer")
    p.box(-1.1, 1.1, 0, 7.0, 1.0, 1.12, "MetalDark")
    for s in (-1, 1):
        for z in (1.12, 1.62, 2.12, 2.62):
            p.box(*sorted((s * 1.08, s * 1.12)), 0, 7.0, z, z + 0.32, "MetalSteel")
        for y in (0.05, 2.3, 4.6, 6.95):
            p.box(*sorted((s * 1.05, s * 1.14)), y - 0.05, y + 0.05, 1.0, 3.0, "MetalSteel")
        for y in (1.7, 2.7):
            wheel(p, s * 0.98, y, 0.42, 0.26, "Chrome", s)
    p.box(-1.12, 1.12, 6.95, 7.05, 1.1, 3.0, "MetalSteel")
    p.box(-1.16, 1.16, -0.05, 7.08, 3.0, 3.08, "MetalWhite")
    p.box(-0.08, 0.08, 7.0, 8.6, 0.75, 0.9, "MetalDark")
    p.box(-0.06, 0.06, 8.2, 8.32, 0, 0.75, "MetalSteel")
    p.done()


def potato_farm(Site, put):
    """A machine shed with two open bays, a potato store with a grading line, and rows in the field beside them."""
    w = Place(Site, put, "FarmPotatoes", FARMS["potatoes"])
    p = w.p
    bays = [(-19.5, 10.0, 6.2, 0, 4.4, "open"), (-10.5, 10.0, 6.2, 0, 4.4, "open")]
    shed(p, -25, -5, -10, 10, 5.0, 3.0, "RibSteel", "MetalSteel", bays + [(-5, -6, 1.1, 0, 2.2, "open")], 5.0)
    p.box(-25, -5, -10, 10, 0, 0.03, "Concrete")
    w.put("BlocksTractor", -19.5, 2.5, 0)
    w.put("BlocksHarvester", -10.5, 0.5, 0)
    p.box(-24.7, -23.9, -8, 2, 0.03, 0.95, "MetalRed", 0.02)  # bench along the wall
    p.box(-24.75, -23.85, -8.05, 2.05, 0.95, 1.0, "Wood")
    for i in range(5):
        p.tube((-22.0 + i * 1.1, -9.3, 0.03), (-22.0 + i * 1.1, -9.3, 0.9), 0.29, "PaintBlue" if i % 2 else "MetalDark", sides=18)
    lamps(w, (-19.5, -10.5), (-5, 4), 4.7)
    # The store: a long building, one end stacked deep with potatoes
    shed(p, 4, 24, -26, 12, 5.0, 3.4, "RibWhite", "MetalSteel", [(14, 12, 6.0, 0, 4.4, "open")], 5.4)
    p.box(4, 24, -26, 12, 0, 0.03, "Concrete")
    high, foot = 3.4, -6.4
    p.box(4.4, 23.6, -25.6, -11.5, 0.03, high, "Potatoes")
    quad(p, [(4.4, foot, 0.03), (4.4, -11.5, high), (23.6, -11.5, high), (23.6, foot, 0.03)][::-1], "Potatoes", 0.3)
    for i in range(70):  # so that the slope isn't flat
        down = (i * 0.618) % 1
        p.ball((5.0 + (i * 7.3) % 18.0, -11.5 + 5.1 * down, high * (1 - down) - 0.12), 0.42, "Potatoes", 0.6, 0.35, 1)
    # Grading line: hopper, rollers, sorting table, bagger
    p.box(9.0, 11.0, -4.6, -2.8, 0.7, 0.8, "MetalSteel")
    for s in (-1, 1):
        quad(p, [(10 + s * 1.0, -4.6, 0.8), (10 + s * 1.0, -2.8, 0.8), (10 + s * 1.4, -2.8, 1.6), (10 + s * 1.4, -4.6, 1.6)][::s], "PaintGreen", 0.04)
    p.box(9.05, 10.95, -4.55, -2.8, 0.8, 1.25, "Potatoes")
    p.box(9.3, 10.7, -2.8, 6.0, 0.72, 0.9, "PaintGreen", 0.02)
    for i in range(28):
        p.tube((9.35, -2.6 + i * 0.31, 0.95), (10.65, -2.6 + i * 0.31, 0.95), 0.07, "Rubber", sides=10)
    for y in (-2.4, 0.2, 2.9, 5.7):
        for x in (9.35, 10.65):
            p.box(x - 0.05, x + 0.05, y - 0.05, y + 0.05, 0.03, 0.75, "PaintGreen")
    for i in range(34):
        p.ball((9.55 + (i * 0.37) % 0.95, -2.4 + (i * 1.37) % 8.2, 1.05), 0.065, "HoseTan", 0.75, 0.3, 1)
    p.tube((10, 6.4, 2.5), (10, 6.4, 1.1), 0.25, "MetalSteel", 0.12, 14)
    p.box(9.6, 10.4, 6.0, 6.8, 2.5, 3.1, "PaintGreen", 0.03)
    p.box(9.75, 10.25, 6.15, 6.65, 0.2, 1.05, "Cardboard", 0.08)
    p.box(9.6, 10.4, 6.0, 6.8, 0.03, 0.2, "MetalDark")
    for i in range(12):
        w.put("BlocksPotatoBox", 19.0 + (i % 3) * 1.3, 1.5 + (i // 3 % 2) * 1.35, 0, 0.03 + (i // 6) * 1.1)
    lamps(w, (9, 19), (-8, -1, 7), 4.7)
    for i in range(4):
        w.put("BlocksPotatoBox", 27.0 + (i % 2) * 1.35, 4 + (i // 2) * 1.35, 0, 0.0)
    # Planted rows behind the yard
    p.box(-30, 26, -66, -32, 0, 0.012, "Dirt")
    for i in range(37):
        x = -29.3 + i * 1.5
        profile_row(p, x, -65.5, -32.5)
    w.clear(-32, 32, -68, 24)
    w.work("grading line", 11.8, 1.5)
    w.work("bagger", 11.4, 6.4)
    w.work("machine shed", -15.0, 7.0)
    w.work("potato rows", -2.0, -31.0)
    w.done()


def profile_row(p, x, y0, y1):
    """One hilled row with plants on it."""
    quad(p, [(x - 0.42, y0, 0.01), (x - 0.14, y0, 0.24), (x - 0.14, y1, 0.24), (x - 0.42, y1, 0.01)][::-1], "Dirt", 0.02)
    quad(p, [(x + 0.42, y0, 0.01), (x + 0.14, y0, 0.24), (x + 0.14, y1, 0.24), (x + 0.42, y1, 0.01)], "Dirt", 0.02)
    p.box(x - 0.14, x + 0.14, y0, y1, 0.2, 0.24, "Dirt")
    for i in range(int((y1 - y0) / 1.1)):
        p.ball((x + 0.05 * math.sin(i * 2.1 + x), y0 + 0.5 + i * 1.1, 0.36), 0.33, "PaintGreen" if (i + round(x)) % 4 else "Leaf", 0.7, 0.55, 1)


def harvester(Part):
    """A pulled potato digger, hitch towards +Y."""
    p = Part("BlocksHarvester")
    for s in (-1, 1):
        p.box(s * 1.2 - 0.06, s * 1.2 + 0.06, -3.6, 2.4, 0.75, 1.0, "PaintRed")
        wheel(p, s * 1.5, -1.6, 0.62, 0.42, "PaintWhite", s)
        quad(p, [(s * 1.12, 2.6, 0.12), (s * 1.12, -2.8, 1.75), (s * 1.12, -2.8, 2.15), (s * 1.12, 2.6, 0.5)][::s], "PaintRed", 0.05)
    quad(p, [(-1.1, 2.6, 0.18), (1.1, 2.6, 0.18), (1.1, -2.8, 1.8), (-1.1, -2.8, 1.8)][::-1], "Rubber", 0.05)
    for i in range(24):
        y = 2.5 - i * 0.225
        p.tube((-1.1, y, 0.22 + i * 0.0677), (1.1, y, 0.22 + i * 0.0677), 0.022, "MetalSteel", sides=6)
    for x in (-0.8, -0.27, 0.27, 0.8):  # digging blades
        quad(p, [(x - 0.22, 2.6, 0.2), (x + 0.22, 2.6, 0.2), (x + 0.1, 3.1, 0.02), (x - 0.1, 3.1, 0.02)], "MetalSteel", 0.03)
    quad(p, [(1.1, -3.5, 1.3), (1.1, -2.7, 1.3), (3.2, -2.7, 2.9), (3.2, -3.5, 2.9)], "Rubber", 0.06)
    for y in (-3.55, -2.65):
        quad(p, [(1.1, y, 1.15), (3.2, y, 2.75), (3.2, y, 3.1), (1.1, y, 1.5)], "PaintRed", 0.05)
    p.box(-1.2, 1.2, -3.6, -2.6, 0.9, 1.25, "PaintRed", 0.03)
    p.box(-0.08, 0.08, 2.2, 5.0, 0.7, 0.85, "PaintRed")
    p.box(-1.2, 1.2, 2.2, 2.35, 0.7, 0.85, "PaintRed")
    p.done()


# ---------- the saw shed ----------
def saw_yard(Site, put):
    """Beside the millwork building: logs come in on one side and go out as boards on the other. Drawn with the log deck at -Y."""
    w = Place(Site, put, "SawShed", SAW)
    p = w.p
    shed(p, -8, 8, -13, 13, 4.6, 2.2, "BoardsDark", "MetalSteel", (), 5.2, "NSEW")
    p.box(-8, 8, -13, 13, 0, 0.03, "Concrete")
    for x in (-1.9, -0.9):  # carriage track
        p.box(x - 0.04, x + 0.04, -12.5, 8.0, 0.03, 0.14, "MetalSteel")
        for i in range(28):
            if x < -1:
                p.box(-2.2, -0.6, -12.4 + i * 0.74, -12.22 + i * 0.74, 0.03, 0.07, "PoleWood")
    p.box(-2.2, -0.75, -9.6, -3.6, 0.32, 0.5, "PaintRed", 0.02)
    for y in (-9.0, -6.6, -4.2):
        p.box(-2.2, -2.0, y - 0.1, y + 0.1, 0.5, 1.5, "PaintRed", 0.02)
        for x in (-1.9, -0.9):
            p.tube((x - 0.05, y, 0.28), (x + 0.05, y, 0.28), 0.14, "MetalDark", sides=14)
    p.tube((-1.55, -9.9, 0.88), (-1.55, -3.3, 0.88), 0.36, "Bark", 0.33, 18)  # the log being sawn
    for y, e in ((-9.9, -0.015), (-3.3, 0.015)):
        p.tube((-1.55, *sorted((y, y + e))[:1], 0.88), (-1.55, *sorted((y, y + e))[1:], 0.88), 0.32, "LogEnd", sides=18)
    p.box(-1.24, -1.18, -9.9, -3.3, 0.62, 1.12, "LogEnd")
    p.tube((-1.13, -2.4, 0.95), (-1.12, -2.4, 0.95), 0.72, "Chrome", sides=40)  # the round blade, its teeth and guard
    for i in range(40):
        a = math.tau * i / 40
        p.box(-1.135, -1.115, -2.4 + math.cos(a) * 0.73 - 0.02, -2.4 + math.cos(a) * 0.73 + 0.02, 0.95 + math.sin(a) * 0.73 - 0.02, 0.95 + math.sin(a) * 0.73 + 0.02, "MetalSteel")
    p.box(-1.05, -0.25, -3.0, -1.8, 0.03, 0.85, "PaintGreen", 0.02)
    p.tube((-1.1, -2.4, 0.95), (0.9, -2.4, 0.95), 0.05, "Chrome", sides=12)
    p.box(0.6, 1.8, -3.1, -1.7, 0.03, 1.25, "PaintGreen", 0.03)
    p.box(-1.3, -0.95, -3.2, -1.6, 1.72, 1.82, "PaintGold", 0.02)
    p.box(-4.0, -3.3, -4.4, -3.4, 0.03, 1.05, "PaintGreen", 0.03)  # the sawyer's levers
    for i in range(3):
        p.tube((-3.9 + i * 0.22, -3.9, 1.05), (-3.86 + i * 0.22, -3.7, 1.42), 0.016, "Chrome", sides=8)
        p.ball((-3.86 + i * 0.22, -3.7, 1.44), 0.035, "PaintRed" if i == 1 else "PaintBlack")
    # Rollers, the edger, and the table where boards are sorted
    for x, y0, y1 in ((0.3, -1.2, 12.0), (4.8, -8.0, 12.0)):
        for s in (-0.42, 0.42):
            p.box(x + s - 0.03, x + s + 0.03, y0, y1, 0.62, 0.74, "PaintGreen")
        for i in range(int((y1 - y0) / 0.4)):
            p.tube((x - 0.4, y0 + 0.2 + i * 0.4, 0.74), (x + 0.4, y0 + 0.2 + i * 0.4, 0.74), 0.045, "MetalSteel", sides=10)
        for i in range(5):
            y = y0 + 0.2 + (y1 - y0 - 0.4) * i / 4
            for s in (-0.42, 0.42):
                p.box(x + s - 0.04, x + s + 0.04, y - 0.04, y + 0.04, 0.03, 0.62, "PaintGreen")
    p.box(4.2, 5.4, -0.8, 0.8, 0.5, 1.5, "PaintGreen", 0.04)
    p.box(4.4, 5.2, -0.82, 0.82, 0.8, 1.05, "PaintBlack")
    for x, y in ((0.3, 3.0), (0.25, 7.6), (4.75, 5.0), (4.85, -5.0)):
        p.box(x - 0.16, x + 0.16, y - 1.9, y + 1.9, 0.79, 0.84, "Wood")
    works.pipe(p, [(1.2, -2.4, 1.25), (1.2, -2.4, 4.2), (9.6, -2.4, 5.4), (9.6, -2.4, 4.0)], 0.2)
    p.tube((9.8, -2.4, 0), (9.8, -2.4, 2.3), 3.0, "Sawdust", 0.25, 20)
    lamps(w, (-4, 3), (-9, -3, 3, 9), 4.3)
    # Log decks and board piles
    for i, (x, y) in enumerate(((-13.0, -6.0), (-13.0, 0.2), (-17.4, -6.0), (-17.4, 0.2))):
        w.put("BlocksLogs", x, y, 0, 0.0)
    for x in (-5.6, -4.2, -2.9):
        p.box(x - 0.1, x + 0.1, -10.5, -5.0, 0.03, 0.5, "PoleWood")
    for x, z in ((-5.6, 0.76), (-5.0, 0.76), (-4.4, 0.76)):
        p.tube((x, -10.2, z), (x, -5.2, z), 0.27, "Bark", 0.24, 14)
        p.tube((x, -5.2, z), (x, -5.188, z), 0.225, "LogEnd", sides=14)
        p.tube((x, -10.212, z), (x, -10.2, z), 0.25, "LogEnd", sides=14)
    for i in range(4):
        works.lumber(p, 11.0 + (i % 2) * 5.0, 4.5 + (i // 2) * 5.6, 0)
    w.clear(-21, 21, -15, 15)
    w.work("sawyer's levers", -4.6, -3.9)
    w.work("edger", 6.4, 0.0)
    w.work("sorting table", 1.6, 8.0)
    w.work("log deck", -9.4, -3.0)
    w.done()


def light(Part):
    p = Part("BlocksLightBar")
    light_bar(p, 0, 0)
    p.done()


def felled(Part):
    """What a cut tree leaves behind, and a planted one. No layout uses these: the game places them."""
    p = Part("Stump")  # 40 cm across, 35 cm tall. Scale it to the tree
    p.tube((0, 0, -0.1), (0, 0, 0.12), 0.30, "Bark", 0.21, 14)
    p.tube((0, 0, 0.12), (0, 0, 0.34), 0.21, "Bark", 0.20, 14)
    p.tube((0, 0, 0.34), (0, 0, 0.35), 0.18, "LogEnd", sides=14)
    for i in range(4):
        a = math.tau * i / 4 + 0.5
        p.tube((math.cos(a) * 0.18, math.sin(a) * 0.18, 0.14), (math.cos(a) * 0.46, math.sin(a) * 0.46, -0.04), 0.09, "Bark", 0.04, 8)
    p.done()
    p = Part("Trunk")  # lying along Y, 5 m long, butt at -Y
    p.tube((0, -2.5, 0.2), (0, 2.5, 0.16), 0.20, "Bark", 0.15, 14)
    p.tube((0, -2.512, 0.2), (0, -2.5, 0.2), 0.18, "LogEnd", sides=14)
    p.tube((0, 2.5, 0.16), (0, 2.512, 0.16), 0.135, "LogEnd", sides=14)
    for y, a in ((0.4, 0.9), (1.2, 2.2), (1.9, 0.4)):
        p.tube((0, y, 0.18), (math.cos(a) * 0.32, y + 0.12, 0.18 + math.sin(a) * 0.32), 0.045, "Bark", 0.035, 8)
    p.done()
    p = Part("Sapling")  # 1.4 m, tied to a stake
    p.tube((0, 0, 0), (0.02, 0, 1.1), 0.016, "Bark", 0.008, 8)
    p.tube((0.12, 0, 0), (0.12, 0, 0.9), 0.02, "Wood", sides=6)
    p.box(-0.02, 0.14, -0.02, 0.02, 0.7, 0.74, "Rubber")
    for i in range(16):
        a, z = i * 2.4, 0.55 + i * 0.052
        r = 0.26 * (1.25 - z * 0.6)
        quad(p, [(0, 0, z), (math.cos(a - 0.3) * r * 0.6, math.sin(a - 0.3) * r * 0.6, z + 0.10), (math.cos(a) * r, math.sin(a) * r, z + 0.09), (math.cos(a + 0.3) * r * 0.6, math.sin(a + 0.3) * r * 0.6, z + 0.10)], "Leaf", 0.004)
    p.done()


def pieces(Part):
    """Everything here that stands in more than one place, or that other sites may want."""
    antigo_town.car(Part, "BlocksSquad", "CarWhite", "suv")
    for make in (engine, ambulance, tractor, bale, logs, crate, harvester, stock_trailer, light, felled):
        make(Part)
    cow(Part, "CowDairy", "CowWhite", "CowBlack")
    cow(Part, "CowBeef", "CowBlack")


def walks():
    """Drives and yards, laid before the ground is cut: (material, shape)."""
    s = antigo_town.strip
    dx, dy, _ = FARMS["dairy"]
    cx, cy, _ = FARMS["cattle"]
    px, py, _ = FARMS["potatoes"]
    return (("Gravel", box(dx - 14, dy + 12, dx + 14, dy + 30)), ("Gravel", s((dx + 6, dy + 28), (dx + 6, dy + 104), 5)),
            ("Gravel", s((cx + 20, cy - 20), (cx + 20, cy + 26), 14)), ("Gravel", s((cx + 20, cy - 14), (cx + 86, cy - 14), 5)),
            ("Gravel", box(px - 26, py - 30, px - 9, py + 30)), ("Gravel", s((px - 20, py), (px - 66, py), 6)),
            ("Lot", box(-232, 162, -188, 197.5)))


def build(Part, put):
    Site = civic.site_class(Part)
    pieces(Part)
    for make in (fire_station, police_station, college, dairy_farm, cattle_farm, potato_farm, saw_yard):
        make(Site, put)
    for x, y, turn in LOTS:
        civic.clear(x, y, turn, -8, 8, -8, 8)
    for name, (x, y) in WORK.items():
        print(f"work spot, Unreal units: {name}: X={x * 100:.0f} Y={-y * 100:.0f}")
