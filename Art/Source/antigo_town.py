"""The rest of Antigo, Wisconsin, built around the hand-made blocks in antigo.py.

Streets, building outlines, water, parks and woods come from antigo_map.json, which was traced from
OpenStreetMap (c) OpenStreetMap contributors, ODbL. Houses, other buildings, trees, driveways, parking lots
and pools come from antigo_survey.json, which survey.py measured from public aerial surveys.
"""
import json
import math
import os
import random

import bpy
import mapbox_earcut
import numpy as np
import shapely
from mathutils import Matrix
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box
from shapely.ops import unary_union
from shapely.prepared import prep
from shapely.strtree import STRtree

import antigo
import antigo_civic
import antigo_homes
import antigo_jail
import antigo_jobs
import antigo_parks
import antigo_stores
import antigo_streets
import antigo_works
from antigo import CURB, CURB_N, CURB_S, EAST, SOLID, WEST, arch, profile, quad, window

CORE = box(WEST, -48, EAST, 58)
CHUNK = 420.0
LAWNS = {"courthouse": 78, "museum": 34}  # grass around landmarks, no houses
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "antigo_survey.json")) as f:
    SURVEY = json.load(f)
HOMES = []  # houses people live in, for the game: middle x, y, and the spot outside the front door x, y
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "antigo_shops.json")) as f:
    BUSINESSES = json.load(f)["shops"]  # what kind of business is where, and its colors. No names
rnd = random.Random(1878)
SPOTS = []  # (mesh, x, y, z, yaw, scale x, y, z): the many repeated things


def materials(textured, plain, leafy, picture):
    leafy("Leaves", "LeafBroad", (1.0, 1.0, 1.0))
    leafy("LeavesDark", "LeafBroad", (0.62, 0.78, 0.72))
    leafy("LeavesRed", "LeafBroad", (0.95, 0.20, 0.34))
    leafy("Needles", "LeafNeedle", (0.80, 0.92, 0.95))
    leafy("NeedlesPine", "LeafNeedle", (0.95, 0.98, 0.72))
    textured("Road", "Asphalt", 8.0, (0.72, 0.76, 0.80))
    textured("Lot", "AsphaltOld", 7.0, (0.98, 0.95, 0.92))
    textured("Blacktop", "AsphaltOld", 7.0, (0.42, 0.42, 0.43))
    # Real roof colors, each as shingles, as sheet metal and as a flat roof.
    for i, paint in enumerate(SURVEY["paints"]):
        for kind, texture, tile, own in (("Roof", "Shingle", 2.0, 0.54), ("Sheet", "RibMetal", 2.0, 0.55), ("Flat", "Plaster", 4.0, 0.60)):
            textured(f"{kind}{i}", texture, tile, tuple(min(1.0, v / own) for v in paint))
    textured("Gravel", "Gravel", 2.0)
    picture("Country", "Country", COUNTRY)
    textured("Marble", "Plaster", 1.5, (0.95, 0.94, 0.90))
    textured("GraniteGray", "Plaster", 1.2, (0.42, 0.45, 0.52))
    textured("GraniteRed", "Plaster", 1.2, (0.42, 0.24, 0.21))
    plain("GraniteDark", (0.06, 0.06, 0.065), 0.25)
    textured("Field", "GrassWild", 6.0, (0.66, 0.86, 1.0))
    textured("ForestFloor", "Soil", 5.0, (0.42, 0.62, 0.34))
    textured("Turf", "Grass", 5.0, (0.64, 0.90, 1.0))
    textured("Bark", "Bark", 1.2)
    textured("PoleWood", "Bark", 2.4, (0.95, 0.86, 0.76))
    plain("Wire", (0.02, 0.02, 0.022), 0.6)
    textured("RoofOrange", "PaintedMetal", 1.0, (0.62, 0.17, 0.05))
    textured("RoofDark", "Shingle", 2.0, (0.20, 0.20, 0.21))
    textured("SidingSage", "Siding", 1.0, (0.50, 0.56, 0.44))
    textured("SidingSky", "Siding", 1.0, (0.48, 0.60, 0.70))
    plain("PaintOrange", (0.60, 0.17, 0.02), 0.62)
    plain("PaintPurple", (0.13, 0.03, 0.24), 0.62)
    plain("Water", (0.012, 0.035, 0.045), 0.04)
    plain("Tire", (0.02, 0.02, 0.02), 0.8)
    plain("CarGlass", (0.015, 0.02, 0.025), 0.04)
    for n, c in {"White": (0.70, 0.70, 0.69), "Black": (0.015, 0.015, 0.018), "Red": (0.30, 0.012, 0.015), "Blue": (0.02, 0.07, 0.24), "Silver": (0.36, 0.37, 0.39), "Tan": (0.34, 0.28, 0.20)}.items():
        plain("Car" + n, c, 0.24, 0.3)


class Raw:
    """Fast flat-shaded mesh for big simple things."""

    def __init__(self, name, MATS):
        self.name, self.MATS, self.v, self.f, self.uv, self.m, self.slots = name, MATS, [], [], [], [], []

    def slot(self, mat):
        if mat not in self.slots:
            self.slots.append(mat)
        return self.slots.index(mat)

    def face(self, pts, uvs, mat):
        n = len(self.v)
        self.v += pts
        self.f.append(tuple(range(n, n + len(pts))))
        self.uv += uvs
        self.m.append(self.slot(mat))

    def flat(self, shape, z, mat):
        """Fills a polygon, holes and all, facing up."""
        tile = self.MATS[mat][1]
        for g in getattr(shape, "geoms", [shape]):
            if g.geom_type != "Polygon" or g.area < 0.05:
                continue
            rings = [np.array(r.coords)[:-1, :2] for r in (g.exterior, *g.interiors)]
            pts = np.vstack(rings)
            tri = mapbox_earcut.triangulate_float64(pts, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3)
            base = len(self.v)
            self.v += [(x, y, z) for x, y in pts]
            s = self.slot(mat)
            for a, b, c in tri:
                p, q, r = pts[a], pts[b], pts[c]
                if (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]) < 0:
                    b, c = c, b
                self.f.append((base + int(a), base + int(b), base + int(c)))
                self.uv += [tuple(pts[i] / tile) for i in (a, b, c)]
                self.m.append(s)

    def wall(self, a, b, z0, z1, mat, out=0.0):
        """Upright panel from a to b; the outside is on the right-hand side of that direction."""
        tile = self.MATS[mat][1]
        L = math.dist(a, b)
        if L < 1e-3:
            return
        nx, ny = (b[1] - a[1]) / L * out, -(b[0] - a[0]) / L * out
        p, q = (a[0] + nx, a[1] + ny), (b[0] + nx, b[1] + ny)
        u = (a[0] * (b[0] - a[0]) + a[1] * (b[1] - a[1])) / L / tile
        self.face([(*p, z0), (*q, z0), (*q, z1), (*p, z1)], [(u, z0 / tile), (u + L / tile, z0 / tile), (u + L / tile, z1 / tile), (u, z1 / tile)], mat)

    def block(self, a, b, out0, out1, z0, z1, mat, low=None):
        """A solid piece fixed to the wall from a to b, from out0 to out1 in front of it. low drops the outer top edge, as on an awning."""
        L = math.dist(a, b)
        n = ((b[1] - a[1]) / L, -(b[0] - a[0]) / L)
        p, q, r, s = ((v[0] + n[0] * o, v[1] + n[1] * o) for v, o in ((a, out0), (b, out0), (b, out1), (a, out1)))
        tile, d, y = self.MATS[mat][1], out1 - out0, z1 if low is None else low
        U, D, H = L / tile, d / tile, (z1 - z0) / tile
        self.face([(*s, z0), (*r, z0), (*r, y), (*s, y)], [(0, 0), (U, 0), (U, H), (0, H)], mat)
        self.face([(*s, y), (*r, y), (*q, z1), (*p, z1)], [(0, 0), (U, 0), (U, D), (0, D)], mat)
        self.face([(*p, z0), (*q, z0), (*r, z0), (*s, z0)], [(0, 0), (U, 0), (U, D), (0, D)], mat)
        self.face([(*r, z0), (*q, z0), (*q, z1), (*r, y)], [(0, 0), (D, 0), (D, H), (0, H)], mat)
        self.face([(*p, z0), (*s, z0), (*s, y), (*p, z1)], [(0, 0), (D, 0), (D, H), (0, H)], mat)

    def done(self, KIT, origin=(0, 0)):
        mesh = bpy.data.meshes.new("SM_" + self.name)
        mesh.from_pydata([(x - origin[0], y - origin[1], z) for x, y, z in self.v], [], self.f)
        layer = mesh.uv_layers.new(name="UVMap")
        layer.data.foreach_set("uv", np.array(self.uv, np.float32).ravel())
        for s in self.slots:
            mesh.materials.append(self.MATS[s][0])
        mesh.polygons.foreach_set("material_index", self.m)
        mesh.update()
        KIT[self.name] = mesh


# ---------- things that repeat ----------
def gable(p, x0, x1, y0, y1, eave, rise, roof, wall, along="y", over=0.35):
    """Pitched roof with filled gable ends."""
    if along == "y":  # ridge runs front to back
        m = (x0 + x1) / 2
        for s, x in ((-1, x0), (1, x1)):
            quad(p, [(x + s * over, y1 + over, eave - over * rise / (m - x0)), (m, y1 + over, eave + rise), (m, y0 - over, eave + rise), (x + s * over, y0 - over, eave - over * rise / (m - x0))][::s], roof, 0.12)
        for y in (y0, y1):
            profile(p, [(x0, eave), (x1, eave), (m, eave + rise)], y - 0.05, y + 0.0 if y == y1 else y + 0.05, wall)
    else:
        m = (y0 + y1) / 2
        for s, y in ((-1, y0), (1, y1)):
            quad(p, [(x0 - over, y + s * over, eave - over * rise / (m - y0)), (x0 - over, m, eave + rise), (x1 + over, m, eave + rise), (x1 + over, y + s * over, eave - over * rise / (m - y0))][::s], roof, 0.12)
        for x in (x0, x1):
            quad(p, [(x, y0, eave), (x, y1, eave), (x, m, eave + rise), (x, m, eave + rise - 0.01)], wall, 0.05)


def side_windows(p, x0, x1, ys, z, w, h):
    for x, s in ((x0, -1), (x1, 1)):
        for y in ys:
            a, b = sorted((x, x + s * 0.05))
            p.box(a, b, y - w / 2 - 0.09, y + w / 2 + 0.09, z - 0.09, z + h + 0.09, "PaintWhite")
            a, b = sorted((x, x + s * 0.07))
            p.box(a, b, y - w / 2, y + w / 2, z, z + h, "PaneDark")


def pane(p, x, z, w, h, y):
    p.box(x - w / 2 - 0.1, x + w / 2 + 0.1, y, y + 0.05, z - 0.1, z + h + 0.1, "PaintWhite")
    p.box(x - w / 2, x + w / 2, y, y + 0.07, z, z + h, "PaneDark")
    p.box(x - w / 2, x + w / 2, y, y + 0.09, z + h / 2 - 0.03, z + h / 2 + 0.03, "PaintWhite")


def car(Part, name, paint, kind):
    """Points along +Y. The body is a skin stretched over cross-sections; the glass sits in the cabin above it."""
    import bmesh
    p = Part(name)
    L, W = {"sedan": (4.75, 0.90), "suv": (4.7, 0.93), "truck": (5.7, 0.98)}[kind]
    h = L / 2
    wheel = {"sedan": 0.33, "suv": 0.36, "truck": 0.39}[kind]
    front, back = h - 0.92, -h + (1.02 if kind != "truck" else 1.18)

    def loft(rings, mats, closed=False):
        """Joins rings of points; mats(i, j) names the material of each patch."""
        parts = {}
        for i in range(len(rings) - 1):
            n = len(rings[i])
            for j in range(n if closed else n - 1):
                parts.setdefault(mats(i, j), []).append([rings[i][j], rings[i][(j + 1) % n], rings[i + 1][(j + 1) % n], rings[i + 1][j]])
        for mat, faces in parts.items():
            t = bmesh.new()
            seen = {}
            for f in faces:
                vs = []
                for q in f:
                    k = tuple(round(c, 4) for c in q)
                    vs.append(seen.setdefault(k, None) or seen.__setitem__(k, t.verts.new(q)) or seen[k])
                vs = list(dict.fromkeys(vs))
                if len(vs) > 2:
                    try:
                        t.faces.new(vs)
                    except ValueError:
                        pass
            p._take(t, mat)

    # lower body: y, half width, bottom, belt height, top height
    body = {"sedan": [(-h, 0.74, 0.42, 0.72, 0.86), (-h + 0.08, 0.84, 0.30, 0.78, 1.00), (-h + 0.45, 0.89, 0.24, 0.82, 1.04), (-h + 1.15, 0.90, 0.22, 0.84, 0.99), (0, 0.90, 0.21, 0.80, 0.95), (h - 1.55, 0.90, 0.22, 0.78, 0.94), (h - 0.75, 0.88, 0.24, 0.72, 0.84), (h - 0.22, 0.82, 0.26, 0.62, 0.72), (h, 0.66, 0.34, 0.52, 0.60)],
            "suv": [(-h, 0.80, 0.46, 0.92, 1.06), (-h + 0.07, 0.88, 0.34, 0.95, 1.12), (-h + 0.5, 0.93, 0.28, 0.96, 1.12), (0, 0.93, 0.27, 0.94, 1.08), (h - 1.35, 0.93, 0.28, 0.93, 1.07), (h - 0.65, 0.91, 0.30, 0.90, 1.01), (h - 0.18, 0.86, 0.32, 0.78, 0.90), (h, 0.72, 0.40, 0.66, 0.74)],
            "truck": [(-h, 0.92, 0.52, 0.98, 1.13), (-h + 0.06, 0.97, 0.42, 1.00, 1.17), (-0.9, 0.98, 0.38, 1.00, 1.17), (0, 0.98, 0.38, 1.00, 1.16), (h - 1.5, 0.98, 0.38, 1.02, 1.16), (h - 0.6, 0.97, 0.40, 1.02, 1.13), (h - 0.10, 0.94, 0.42, 0.94, 1.06), (h, 0.84, 0.46, 0.88, 0.96)]}[kind]
    # add stations around the wheel arches so the openings are round
    ys = sorted({y for y, *_ in body} | {c + wheel * 1.17 * math.cos(math.pi * i / 10) for c in (front, back) for i in range(11)})
    col = list(zip(*body))
    at = lambda k, y: float(np.interp(y, col[0], col[k]))
    rings = []
    for y in ys:
        w, lo, belt, top = (at(k, y) for k in (1, 2, 3, 4))
        for c in (front, back):
            if abs(y - c) < wheel * 1.17:
                lo = max(lo, wheel + math.sqrt((wheel * 1.17) ** 2 - (y - c) ** 2))
        mid = max(lo + 0.02, lo + (belt - lo) * 0.5)
        rings.append([(-w * 0.94, y, lo), (-w, y, mid), (-w * 0.985, y, max(belt, mid + 0.01)), (-w * 0.90, y, top), (-w * 0.55, y, top + 0.035), (0, y, top + 0.045), (w * 0.55, y, top + 0.035), (w * 0.90, y, top), (w * 0.985, y, max(belt, mid + 0.01)), (w, y, mid), (w * 0.94, y, lo)])
    loft(rings, lambda i, j: paint)
    for r in (rings[0], rings[-1]):  # nose and tail
        t = bmesh.new()
        t.faces.new([t.verts.new(q) for q in (r[::-1] if r is rings[0] else r)])
        p._take(t, paint)
    p.box(-W * 0.80, W * 0.80, -h + 0.15, h - 0.2, 0.2, 0.42, "Rubber")

    # cabin: y at the belt and y at the roof, front and back
    belt, roof, b0, b1, r0, r1 = {"sedan": (0.96, 1.45, h - 1.42, -h + 0.72, h - 2.15, -h + 1.55), "suv": (1.08, 1.73, h - 1.28, -h + 0.14, h - 1.95, -h + 0.45), "truck": (1.16, 1.90, h - 1.45, -0.98, h - 2.1, -0.80)}[kind]
    wb, wr = W * 0.90, W * 0.72
    doors = {"sedan": (0.46,), "suv": (0.36, 0.72), "truck": (0.56,)}[kind]
    for s in (-1, 1):
        a = lambda u, v, out=0.0: (s * (wb + (wr - wb) * v + out), (b0 + (r0 - b0) * v) * (1 - u) + (b1 + (r1 - b1) * v) * u, belt + (roof - 0.07 - belt) * v)
        cuts = [0.0, *doors, 1.0]
        side = [a(0, 0), a(1, 0), a(1, 1), a(0, 1)]
        t = bmesh.new()
        t.faces.new([t.verts.new(q) for q in (side if s > 0 else side[::-1])])
        t.normal_update()
        if t.faces[:][0].normal.x * s < 0:
            bmesh.ops.reverse_faces(t, faces=t.faces[:])
        p._take(t, paint)
        for u0, u1 in zip(cuts, cuts[1:]):  # side glass, a hair outside the pillars
            q = [a(u0 + 0.045, 0.06, 0.006), a(u1 - 0.045, 0.06, 0.006), a(u1 - 0.045, 0.90, 0.006), a(u0 + 0.045, 0.90, 0.006)]
            t = bmesh.new()
            t.faces.new([t.verts.new(v) for v in q])
            t.normal_update()
            if t.faces[:][0].normal.x * s < 0:
                bmesh.ops.reverse_faces(t, faces=t.faces[:])
            p._take(t, "CarGlass")
        for u in doors:  # door seams and handles
            x = s * (W + 0.002)
            y = b0 * (1 - u) + b1 * u
            p.box(*sorted((x - s * 0.02, x)), y - 0.006, y + 0.006, 0.42, belt - 0.06, "Rubber")
            p.box(*sorted((x - s * 0.02, x + s * 0.025)), y + 0.08, y + 0.24, belt - 0.2, belt - 0.165, paint)
    for y0, y1, way in ((b0, r0, 1), (b1, r1, -1)):  # windshield and rear window
        for inset, lift, mat in ((0.0, 0.0, paint), (0.07, 0.006, "CarGlass")):
            z0, z1 = belt + inset * 0.5, roof - 0.07 - inset * 0.4
            q = [(-wb + inset, y0 + way * lift, z0), (wb - inset, y0 + way * lift, z0), (wr - inset, y1 + way * lift, z1), (-wr + inset, y1 + way * lift, z1)]
            t = bmesh.new()
            t.faces.new([t.verts.new(v) for v in q])
            t.normal_update()
            if t.faces[:][0].normal.y * way < 0:
                bmesh.ops.reverse_faces(t, faces=t.faces[:])
            p._take(t, mat)
    loft([[(-wr, y, roof - 0.07), (-wr * 0.86, y, roof - 0.015 + e), (0, y, roof + 0.01 + e), (wr * 0.86, y, roof - 0.015 + e), (wr, y, roof - 0.07)] for y, e in ((r1, -0.02), ((r0 + r1) / 2, 0.012), (r0, -0.02))], lambda i, j: paint)
    if kind == "truck":  # open bed
        p.box(-W + 0.13, W - 0.13, -h + 0.13, -1.08, 1.19, 1.222, "Rubber")
    for y in (back, front):
        for s in (-1, 1):
            p.tube((s * (W - 0.24), y, wheel), (s * (W - 0.01), y, wheel), wheel, "Tire", sides=20)
            p.tube((s * (W - 0.02), y, wheel), (s * (W + 0.004), y, wheel), wheel * 0.66, "Chrome", wheel * 0.60, 14)
            p.tube((s * W, y, wheel), (s * (W + 0.012), y, wheel), wheel * 0.18, "MetalDark", sides=8)
    lamp = {"sedan": 0.64, "suv": 0.84, "truck": 0.95}[kind]
    for s in (-1, 1):
        p.box(s * W * 0.70 - 0.19, s * W * 0.70 + 0.19, h - 0.16, h - 0.015, lamp - 0.06, lamp + 0.06, "PaintWhite", 0.02)
        p.box(s * W * 0.80 - 0.12, s * W * 0.80 + 0.12, -h - 0.005, -h + 0.08, lamp + 0.02, lamp + (0.18 if kind == "sedan" else 0.32), "PaintRed", 0.02)
        p.box(s * (W + 0.07) - 0.09, s * (W + 0.07) + 0.09, b0 - 0.62, b0 - 0.50, belt - 0.02, belt + 0.13, paint, 0.03)
    p.box(-W * 0.42, W * 0.42, h - 0.12, h + 0.005, lamp - 0.10, lamp + 0.05, "PaintBlack", 0.01)
    for y0, y1 in ((h - 0.1, h + 0.04), (-h - 0.04, -h + 0.1)):
        p.box(-W * 0.82, W * 0.82, y0, y1, 0.36, 0.53, "Rubber" if kind != "truck" else "Chrome", 0.03)
    p.box(-0.15, 0.15, -h - 0.05, -h - 0.035, 0.56, 0.71, "PaintWhite")
    p.done()


class Plant:
    """Trunks and branches plus cards of scanned leaves. The shading follows the whole crown, so it looks soft."""

    def __init__(self, KIT, MATS, name, seed):
        self.KIT, self.name, self.r, self.g = KIT, name, Raw(name, MATS), random.Random(seed)

    def limb(self, a, b, ra, rb, n=7):
        a, b = np.array(a, float), np.array(b, float)
        d = (b - a) / np.linalg.norm(b - a)
        u = np.cross(d, (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0))
        u /= np.linalg.norm(u)
        v = np.cross(d, u)
        long, wide = np.linalg.norm(b - a) / 1.6, max(1, round(math.tau * ra / 1.2))
        ring = lambda c, q, k: tuple(c + (u * math.cos(math.tau * k / n) + v * math.sin(math.tau * k / n)) * q)
        for k in range(n):
            x0, x1 = wide * k / n, wide * (k + 1) / n
            self.r.face([ring(a, ra, k), ring(a, ra, k + 1), ring(b, rb, k + 1), ring(b, rb, k)], [(x0, 0), (x1, 0), (x1, long), (x0, long)], "Bark")

    def card(self, c, right, up, w, h, mat):
        c, right, up = np.array(c), np.array(right) * w / 2, np.array(up) * h / 2
        self.r.face([tuple(c - right - up), tuple(c + right - up), tuple(c + right + up), tuple(c - right + up)], [(0, 0), (1, 0), (1, 1), (0, 1)], mat)

    def crown(self, middle, size, count, lo, hi, mat, inner=0.45):
        """A lump of leaves: cards scattered through an egg shape, mostly facing out."""
        g = self.g
        for i in range(count):
            t, q = g.uniform(0, math.tau), g.uniform(-0.75, 1)
            d = np.array((math.cos(t) * math.sqrt(1 - q * q), math.sin(t) * math.sqrt(1 - q * q), q))
            c = np.array(middle) + d * np.array(size) * g.uniform(inner, 0.95)
            a = np.array([g.gauss(0, 1) for _ in range(3)])
            a -= d * a.dot(d) * 0.7
            a /= np.linalg.norm(a)
            b = np.cross(d + np.array([g.gauss(0, 0.45) for _ in range(3)]), a)
            b /= np.linalg.norm(b)
            w = g.uniform(lo, hi)
            self.card(c, a, b, w, w, mat)

    def branch(self, z, angle, reach, droop, width, mat, start=0.0, roll=0.0):
        """One flat, drooping evergreen branch."""
        out = np.array((math.cos(angle) * math.cos(droop), math.sin(angle) * math.cos(droop), -math.sin(droop)))
        side = np.array((-math.sin(angle), math.cos(angle), 0))
        side = side * math.cos(roll) + np.cross(out, side) * math.sin(roll)
        self.card(out * (start + reach / 2) + (0, 0, z), out, side, reach, width, mat)

    def done(self, middle):
        self.r.done(self.KIT)
        mesh, middle = self.KIT[self.name], np.array(middle, float)
        bark = self.r.slots.index("Bark") if "Bark" in self.r.slots else -1
        normals = [None] * len(mesh.vertices)
        for f in mesh.polygons:
            flat = np.array(f.normal)
            for v in f.vertices:
                co = np.array(mesh.vertices[v].co)
                p = flat if f.material_index == bark else co - middle
                normals[v] = tuple(p / max(np.linalg.norm(p), 1e-6))
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
        mesh.normals_split_custom_set_from_vertices(normals)


def plants(KIT, MATS):
    for name, mat, seed in (("Tree", "Leaves", 9), ("TreeRed", "LeavesRed", 23)):  # young maple, 9 m
        p = Plant(KIT, MATS, name, seed)
        p.limb((0, 0, 0), (0.05, 0, 2.6), 0.17, 0.13, 8)
        for k in range(6):
            t = math.tau * k / 6 + 0.4
            p.limb((0.05, 0, 2.4), (math.cos(t) * 1.7, math.sin(t) * 1.7, 5.2 + (k % 2)), 0.08, 0.03, 5)
        p.limb((0.05, 0, 2.6), (0, 0, 7.4), 0.12, 0.04, 6)
        for c, size, n in (((0, 0, 6.3), (2.3, 2.3, 2.7), 60), ((1.1, 0.7, 5.2), (1.6, 1.6, 1.5), 26), ((-1.2, 0.5, 5.5), (1.6, 1.6, 1.6), 26), ((0.1, -1.3, 5.3), (1.6, 1.5, 1.5), 26)):
            p.crown(c, size, n, 1.5, 2.3, mat)
        p.done((0, 0, 4.6))

    p = Plant(KIT, MATS, "TreeOld", 31)  # the big street maples: forked trunk, 15 m tall and nearly as wide
    p.limb((0, 0, -0.1), (0, 0, 0.5), 0.62, 0.44, 11)
    p.limb((0, 0, 0.5), (0.1, 0, 3.4), 0.44, 0.38, 11)
    tips = []
    for k, (t, lean, top) in enumerate(((0.3, 3.4, 9.6), (2.3, 3.8, 9.0), (4.3, 3.6, 9.8), (5.6, 1.2, 12.4))):
        mid = (math.cos(t) * lean * 0.38, math.sin(t) * lean * 0.38, 6.2)
        end = (math.cos(t) * lean, math.sin(t) * lean, top)
        p.limb((0.1, 0, 3.2), mid, 0.30, 0.20, 8)
        p.limb(mid, end, 0.20, 0.07, 7)
        tips.append(end)
        for j in range(3):
            u = t + (j - 1) * 0.8
            p.limb(mid, (mid[0] + math.cos(u) * 2.9, mid[1] + math.sin(u) * 2.9, 7.6 + j * 0.8), 0.10, 0.03, 5)
    for x, y, z in tips:
        p.crown((x, y, z), (3.4, 3.4, 2.9), 58, 2.0, 3.1, "Leaves")
    for k in range(6):
        t = math.tau * k / 6
        p.crown((math.cos(t) * 4.2, math.sin(t) * 4.2, 7.2 + (k % 2) * 0.9), (2.4, 2.4, 1.9), 24, 1.8, 2.8, "LeavesDark" if k % 2 else "Leaves")
    p.crown((0, 0, 11.0), (3.4, 3.4, 3.2), 44, 2.0, 3.0, "LeavesDark")
    p.done((0, 0, 6.8))

    p = Plant(KIT, MATS, "Pine", 10)  # spruce, 11 m, green to the ground
    p.limb((0, 0, 0), (0, 0, 10.8), 0.2, 0.03)
    for i in range(24):
        f = i / 23
        for k in range(8 if f < 0.7 else 5):
            reach = (2.75 * (1 - f) ** 0.9 + 0.35) * p.g.uniform(0.72, 1.15)
            for roll in (-0.55, 0.55):  # two crossed sprays, so branches have body from every side
                p.branch(0.7 + f * 9.7 + p.g.uniform(-0.15, 0.15), math.tau * k / 8 + i * 1.7 + p.g.uniform(-0.25, 0.25), reach, 0.30 - 0.6 * f, reach * 0.62, "Needles", 0, roll)
    for k in range(3):
        p.branch(9.9, k * 2.1, 1.1, -1.35, 0.6, "Needles")
    p.done((0, 0, 1.5))

    p = Plant(KIT, MATS, "RedPine", 12)  # tall, bare below, tufts on top: 17 m
    p.limb((0, 0, 0), (0.1, 0.1, 9), 0.24, 0.17, 9)
    p.limb((0.1, 0.1, 9), (0, 0, 16.2), 0.17, 0.04, 7)
    for i in range(26):
        f = i / 25
        t, z = i * 2.4 + p.g.uniform(-0.3, 0.3), 7.4 + f * 8.4
        reach = (1.1 + 2.0 * math.sin(math.pi * min(1, 0.22 + f * 0.75))) * p.g.uniform(0.7, 1.1)
        tip = (math.cos(t) * reach, math.sin(t) * reach, z + 0.5)
        p.limb((0, 0, z), tip, 0.05, 0.02, 4)
        for k in range(11):  # a tuft of sprays bursting from the branch end
            a, tilt = t + p.g.uniform(-1.9, 1.9), p.g.uniform(-1.1, 0.35)
            q = p.g.uniform(0.55, 1.0)
            out = np.array((math.cos(a) * math.cos(tilt), math.sin(a) * math.cos(tilt), -math.sin(tilt)))
            side = np.cross(out, (p.g.gauss(0, 0.5), p.g.gauss(0, 0.5), 1))
            side /= np.linalg.norm(side)
            w = p.g.uniform(1.0, 1.6)
            p.card(np.array((tip[0] * q, tip[1] * q, tip[2] - 0.1)) + out * w * 0.45, out, side, w, w * 0.8, "NeedlesPine")
    p.done((0, 0, 9.5))

    p = Plant(KIT, MATS, "Shrub", 14)
    p.crown((0, 0, 0.42), (0.68, 0.68, 0.62), 34, 0.5, 0.85, "LeavesDark", 0.3)
    p.done((0, 0, -0.1))


def repeated(Part, KIT, MATS):
    plants(KIT, MATS)
    roadside(Part)

    for paint, kind in (("White", "suv"), ("Silver", "sedan"), ("Black", "truck"), ("Red", "sedan"), ("Blue", "truck"), ("Silver", "suv"), ("White", "truck"), ("Black", "sedan"), ("Red", "suv"), ("Tan", "sedan")):
        car(Part, "Car" + paint + kind.capitalize(), "Car" + paint, kind)
    p = Part("Steeple")
    p.box(-1.6, 1.6, -1.6, 1.6, 0, 6, "SidingWhite")
    p.box(-1.8, 1.8, -1.8, 1.8, 6, 6.3, "PaintWhite")
    p.tube((0, 0, 6.3), (0, 0, 13.5), 2.1, "RoofDark", 0.05, 4)
    p.box(-0.05, 0.05, -0.05, 0.05, 13.4, 15, "PaintGold")
    p.box(-0.4, 0.4, -0.05, 0.05, 14.3, 14.4, "PaintGold")
    p.done()


SIGNS = ("Navy", "Maroon", "Red", "Green", "Blue", "Black", "Gold", "Orange", "Purple", "Brown")  # colors of the sign boards by the road. All are blank for now
PUMPS = {"Red": "White", "Green": "Gold", "Blue": "Red", "Gold": "Red", "Orange": "Blue"}  # gas station colors, with the stripe


GRAVES = ("GraveRound", "GraveSlab", "GraveWide", "GraveLow", "GraveCross", "GravePillar")


def graves(Part):
    """Headstones, blank like the shop signs. They face +X."""
    p = Part("GraveRound")
    p.box(-0.2, 0.2, -0.38, 0.38, 0, 0.12, "Concrete")
    p.box(-0.06, 0.06, -0.28, 0.28, 0.12, 0.62, "Marble", 0.01)
    p.tube((-0.054, 0, 0.62), (0.054, 0, 0.62), 0.279, "Marble", sides=20)
    p.done()
    p = Part("GraveSlab")
    p.box(-0.22, 0.22, -0.48, 0.48, 0, 0.2, "GraniteGray", 0.01)
    p.box(-0.1, 0.1, -0.36, 0.36, 0.2, 0.86, "GraniteGray", 0.02)
    p.done()
    p = Part("GraveWide")
    p.box(-0.25, 0.25, -0.85, 0.85, 0, 0.2, "GraniteRed", 0.01)
    p.box(-0.11, 0.11, -0.66, 0.66, 0.2, 0.8, "GraniteRed", 0.02)
    p.box(0.11, 0.115, -0.5, 0.5, 0.3, 0.7, "GraniteDark")
    p.done()
    p = Part("GraveLow")
    p.box(-0.18, 0.18, -0.32, 0.32, 0, 0.16, "GraniteGray", 0.02)
    p.done()
    p = Part("GraveCross")
    p.box(-0.22, 0.22, -0.3, 0.3, 0, 0.25, "Concrete", 0.01)
    p.box(-0.06, 0.06, -0.07, 0.07, 0.25, 1.25, "Marble", 0.01)
    p.box(-0.06, 0.06, -0.3, 0.3, 0.84, 0.98, "Marble", 0.01)
    p.done()
    p = Part("GravePillar")
    p.box(-0.42, 0.42, -0.42, 0.42, 0, 0.3, "GraniteGray", 0.01)
    p.box(-0.3, 0.3, -0.3, 0.3, 0.3, 0.9, "GraniteGray", 0.01)
    p.tube((0, 0, 0.9), (0, 0, 2.6), 0.28, "GraniteGray", 0.16, 4)
    p.tube((0, 0, 2.6), (0, 0, 2.85), 0.16, "GraniteGray", 0.01, 4)
    p.done()


def roadside(Part):
    """Poles, lights, signs and the other clutter beside every real road."""
    for name, lamp in (("PowerPole", False), ("PowerPoleLight", True)):
        p = Part(name)
        p.tube((0, 0, 0), (0, 0, 9.4), 0.17, "PoleWood", 0.12, 9)
        for z in (8.7, 7.8) if not lamp else (8.7,):
            p.box(-1.15, 1.15, 0.12, 0.23, z, z + 0.12, "PoleWood")
            for x in (-1.05, -0.45, 0.45, 1.05):
                p.tube((x, 0.17, z + 0.12), (x, 0.17, z + 0.28), 0.04, "MetalSteel", 0.025, 6)
        p.tube((0.38, 0, 6.5), (0.38, 0, 7.4), 0.22, "MetalSteel", sides=12)
        if lamp:  # +X side, over the road
            p.tube((0, 0, 7.2), (1.9, 0, 7.9), 0.035, "MetalSteel", sides=6)
            p.box(1.7, 2.35, -0.13, 0.13, 7.82, 7.95, "MetalSteel")
            p.box(1.78, 2.27, -0.1, 0.1, 7.79, 7.82, "NightLamp")
        p.done()
    p = Part("HighwayLight")
    p.tube((0, 0, 0), (0, 0, 9.2), 0.12, "MetalSteel", 0.08, 9)
    p.tube((0, 0, 9.1), (2.4, 0, 9.7), 0.05, "MetalSteel", sides=6)
    p.box(2.2, 3.0, -0.16, 0.16, 9.62, 9.78, "MetalSteel")
    p.box(2.28, 2.92, -0.13, 0.13, 9.59, 9.62, "NightLamp")
    p.done()
    p = Part("LotLight")
    p.tube((0, 0, 0), (0, 0, 0.8), 0.3, "Concrete", sides=14)
    p.tube((0, 0, 0.8), (0, 0, 9), 0.09, "MetalDark", 0.07, 8)
    for s in (-1, 1):
        p.box(*sorted((s * 0.1, s * 0.85)), -0.18, 0.18, 8.9, 9.02, "MetalDark")
        p.box(*sorted((s * 0.3, s * 0.8)), -0.15, 0.15, 8.87, 8.9, "NightLamp")
    p.done()
    for color, second in PUMPS.items():
        paint, stripe = "Paint" + color, "Paint" + second
        p = Part("GasCanopy" + color)
        p.box(-8, 8, -4.5, 4.5, 4.7, 5.7, "PaintWhite")
        p.box(-8.04, 8.04, -4.54, 4.54, 4.9, 5.25, paint)
        p.box(-7.9, 7.9, -4.4, 4.4, 4.66, 4.7, "MetalWhite")
        p.box(-8.05, 8.05, -4.55, 4.55, 5.25, 5.36, stripe)
        for x in (-5, 5):
            p.box(x - 0.18, x + 0.18, -0.18, 0.18, 0, 4.7, "MetalWhite")
        for x in (-5, 0, 5):
            p.box(x - 1.5, x + 1.5, -0.6, 0.6, 0, 0.16, "Concrete")
            p.box(x + 0.4, x + 1.1, -0.3, 0.3, 0.16, 1.95, "MetalWhite")
            p.box(x + 0.45, x + 1.05, -0.32, 0.32, 1.2, 1.75, "PaintBlack")
            p.box(x + 0.4, x + 1.1, -0.31, 0.31, 1.8, 1.98, paint)
            for s in (-1, 1):
                p.tube((x + s * 1.75, 0, 0), (x + s * 1.75, 0, 1.0), 0.08, "PaintGold", sides=10)
        p.done()
        p = Part("GasSign" + color)
        for x in (-0.9, 0.9):
            p.tube((x, 0, 0), (x, 0, 7.4), 0.1, "MetalWhite", sides=9)
        p.box(-1.5, 1.5, -0.16, 0.16, 5.7, 7.5, paint)
        p.box(-1.3, 1.3, -0.18, 0.18, 5.9, 6.15, stripe)
        p.box(-1.5, 1.5, -0.14, 0.14, 4.1, 5.6, "PaintBlack")
        p.text("2.89", 0, 0.15, 5.15, 0.6, "PaintGold", 0.02)
        p.text("3.45", 0, 0.15, 4.5, 0.6, "PaintGold", 0.02)
        p.done()
    for name in SIGNS:
        p = Part("Sign" + name)
        for x in (-1.2, 1.2):
            p.tube((x, 0, 0), (x, 0, 5.0), 0.1, "MetalDark", sides=9)
        p.box(-2.3, 2.3, -0.2, 0.2, 4.2, 6.2, "PaintWhite")
        p.box(-2.2, 2.2, -0.215, 0.215, 4.3, 6.1, "Paint" + name)
        p.done()
    graves(Part)
    p = Part("PoolRound")  # above-ground pool, 2 m across, stretched to fit
    p.tube((0, 0, 0), (0, 0, 1.2), 1.0, "MetalWhite", sides=24)
    p.tube((0, 0, 1.2), (0, 0, 1.26), 1.03, "PaintWhite", sides=24)
    p.tube((0, 0, 1.24), (0, 0, 1.275), 0.94, "PoolWater", sides=24)
    p.done()
    p = Part("Mailbox")
    p.box(-0.05, 0.05, -0.05, 0.05, 0, 1.05, "PoleWood")
    p.box(-0.1, 0.1, -0.24, 0.24, 1.05, 1.26, "PaintBlack", 0.03)
    p.done()
    p = Part("TrashCart")
    p.box(-0.29, 0.29, -0.36, 0.32, 0.08, 1.0, "PaintNavy", 0.03)
    p.box(-0.31, 0.31, -0.40, 0.34, 1.0, 1.08, "PaintNavy", 0.02)
    p.done()
    p = Part("Flagpole")
    p.tube((0, 0, 0), (0, 0, 10.5), 0.06, "MetalWhite", 0.03, 8)
    for i in range(13):
        z = 8.6 + i * 0.13
        p.box(0.9 if i > 5 else 0.05, 2.8, -0.01, 0.01, z, z + 0.13, "PaintRed" if i % 2 == 0 else "PaintWhite")
    p.box(0.05, 0.9, -0.012, 0.012, 9.38, 10.29, "PaintNavy")
    p.done()


CARS = ("CarWhiteSuv", "CarSilverSedan", "CarBlackTruck", "CarRedSedan", "CarBlueTruck", "CarSilverSuv", "CarWhiteTruck", "CarBlackSedan", "CarRedSuv", "CarTanSedan")


# ---------- landmarks ----------
def landmarks(Part):
    p = Part("WaterTower")  # the old four-legged tank
    for i in range(4):
        t = math.tau * (i + 0.5) / 4
        c, s = math.cos(t), math.sin(t)
        p.tube((c * 6.5, s * 6.5, 0), (c * 4.0, s * 4.0, 29), 0.3, "MetalWhite", 0.26, 8)
        u = math.tau * (i + 1.5) / 4
        for z0, z1 in ((0.5, 9.7), (9.7, 19.3), (19.3, 28.5)):
            r = lambda z: 6.5 - 2.5 * z / 29
            a, b = (c * r(z0), s * r(z0), z0), (math.cos(u) * r(z1), math.sin(u) * r(z1), z1)
            p.tube(a, b, 0.05, "MetalSteel", sides=5)
            p.tube((math.cos(u) * r(z0), math.sin(u) * r(z0), z0), (c * r(z1), s * r(z1), z1), 0.05, "MetalSteel", sides=5)
            p.tube((c * r(z1), s * r(z1), z1), (math.cos(u) * r(z1), math.sin(u) * r(z1), z1), 0.1, "MetalWhite", sides=6)
    p.tube((0, 0, 0), (0, 0, 27), 0.6, "StuccoRust", sides=12)
    p.ball((0, 0, 30), 4.4, "MetalWhite", 0.75, 0, 3)
    p.tube((0, 0, 30), (0, 0, 35.5), 4.4, "MetalWhite", sides=28)
    p.tube((0, 0, 35.5), (0, 0, 37.6), 4.6, "MetalSteel", 0.2, 28)
    p.tube((0, 0, 29.6), (0, 0, 29.75), 5.2, "MetalSteel", sides=28)
    p.text("ANTIGO", 0, 4.42, 33, 1.5, "PaintNavy", 0.05)
    p.done()

    p = Part("Museum")  # the old library: red brick, white columns, orange roof. Front faces +Y
    p.box(-11, 11, -7, 7, 0, 1.1, "Concrete")
    p.box(-11, 11, -7, 7, 1.1, 8.4, "BrickOrange")
    p.box(-11.4, 11.4, -7.4, 7.4, 8.2, 8.7, "PaintWhite")
    gable(p, -11, 11, -7, 7, 8.7, 4.6, "RoofOrange", "BrickOrange", "x", 0.5)
    for x in (-10.2, 10.2):
        p.box(x - 0.8, x + 0.8, -1.2, 0.2, 8.7, 14.3, "BrickOrange")
    for x in (-9, -6.3, 6.3, 9):
        for z, h in ((2.0, 2.2), (5.7, 1.8)):
            pane(p, x, z, 1.3, h, 7)
            pane(p, x, z, 1.3, h, -7.07)
    side_windows(p, -11, 11, (-4, 0, 4), 2.0, 1.3, 2.2)
    side_windows(p, -11, 11, (-4, 0, 4), 5.7, 1.3, 1.8)
    p.box(-3.6, 3.6, 7, 9.6, 0, 1.1, "Concrete")
    for i in range(6):
        p.box(-2.6, 2.6, 9.6 + i * 0.35, 9.95 + i * 0.35, 0, 1.1 - (i + 1) * 0.17, "Concrete")
    for x in (-3.0, 3.0):
        p.tube((x, 9.0, 1.1), (x, 9.0, 8.0), 0.5, "PaintWhite", 0.42, 20)
        p.box(x - 0.6, x + 0.6, 8.4, 9.6, 8.0, 8.3, "PaintWhite")
        p.box(x - 0.6, x + 0.6, 8.4, 9.6, 1.1, 1.35, "PaintWhite")
    p.box(-3.8, 3.8, 6.8, 9.7, 8.3, 9.3, "PaintWhite")
    profile(p, [(-4.0, 9.3), (4.0, 9.3), (0, 11.2)], 5, 9.7, "PaintWhite")
    p.text("MUSEUM", 0, 9.71, 8.8, 0.6, "PaintNavy", 0.02)
    p.box(-1.0, 1.0, 7, 7.08, 1.1, 3.6, "PaintWhite")
    p.box(-0.8, 0.8, 7.08, 7.1, 1.1, 3.4, "PaneDark")
    p.done()

    p = Part("Courthouse")  # red brick on the square. Front faces +Y
    p.box(-14, 14, -10, 10, 0, 1.6, "StoneTan")
    p.box(-14, 14, -10, 10, 1.6, 12.5, "BrickRed")
    p.box(-4.5, 4.5, 10, 12, 0, 13.2, "BrickRed")
    p.box(-14.4, 14.4, -10.4, 10.4, 12.5, 13.1, "StuccoLime")
    p.box(-4.9, 4.9, 9, 12.4, 13.2, 13.7, "StuccoLime")
    profile(p, [(-4.9, 13.7), (4.9, 13.7), (0, 16)], 9, 12.4, "BrickRed")
    p.box(-13.5, 13.5, -9.5, 9.5, 13.1, 13.2, "Lot")
    for z, h in ((2.6, 2.1), (6.0, 2.3), (9.4, 1.9)):
        for x in (-12, -9.5, -7, 7, 9.5, 12):
            pane(p, x, z, 1.2, h, 10)
        for x in (-12, -8, -4, 0, 4, 8, 12):
            pane(p, x, z, 1.2, h, -10.07)
        side_windows(p, -14, 14, (-7, -3.5, 0, 3.5, 7), z, 1.2, h)
        if z > 3:
            for x in (-2.6, 0, 2.6):
                pane(p, x, z, 1.3, h, 12)
    arch(p, 0, 1.6, 3.4, 3.6, "PaneDark", "StoneTan", 12)
    for i in range(8):
        p.box(-3.4, 3.4, 12 + i * 0.35, 12.35 + i * 0.35, 0, 1.6 - (i + 1) * 0.19, "Concrete")
    p.box(-2.6, 2.6, 2.4, 7.6, 13.2, 22.0, "BrickRed")
    p.box(-2.9, 2.9, 2.1, 7.9, 22.0, 22.5, "StuccoLime")
    p.tube((0, 5, 22.5), (0, 5, 28.5), 3.9, "RoofDark", 0.1, 4)
    p.tube((0, 7.6, 19.6), (0, 7.7, 19.6), 1.2, "PaintWhite", sides=28)
    p.box(-0.05, 0.05, 7.7, 7.74, 19.6, 20.5, "PaintBlack")
    p.box(0, 0.6, 7.7, 7.74, 19.55, 19.65, "PaintBlack")
    p.done()

    p = Part("FarmStore")  # the big farm and home store at the north end of town. Front faces +Y
    a, b = 76.5, 46.5
    p.box(-a, a, -b, b, 0, 8.6, "PaleTan")
    p.box(-a - 0.08, a + 0.08, -b - 0.08, b + 0.08, 0, 1.2, "StoneTan")
    p.box(-a - 0.15, a + 0.15, -b - 0.15, b + 0.15, 8.6, 9.0, "PaintOrange")
    p.box(-a, a, b, b + 0.1, 6.4, 7.6, "PaintOrange")
    p.box(-13, 13, b - 4, b + 3.5, 0, 9.4, "BrickRed")  # barn-shaped entrance
    profile(p, [(-14, 9.4), (14, 9.4), (9.5, 13.4), (0, 16.2), (-9.5, 13.4)], b - 4, b + 3.5, "BrickRed")
    for x0, z0, x1, z1 in ((-14.6, 9.0, -9.5, 13.6), (-9.5, 13.6, 0, 16.4), (0, 16.4, 9.5, 13.6), (9.5, 13.6, 14.6, 9.0)):
        quad(p, [(x0, b - 4.4, z0), (x0, b + 4.2, z0), (x1, b + 4.2, z1), (x1, b - 4.4, z1)][::-1], "RoofDark", 0.25)
    p.box(-6.6, 6.6, b + 3.5, b + 3.56, 0, 3.9, "PaintWhite")
    for x in (-5, -2.5, 0, 2.5, 5):
        p.box(x - 1.1, x + 1.1, b + 3.56, b + 3.6, 0.05, 3.6, "PaneDark")
    p.text("NORTHWOODS", 0, b + 3.52, 10.6, 2.0, "PaintWhite", 0.12)
    p.text("FARM & HOME", 0, b + 3.52, 7.6, 1.7, "PaintWhite", 0.12)
    p.text("TIRES & AUTO", 48, b + 0.12, 4.9, 1.2, "PaintNavy", 0.06)
    for x in (36, 42, 48, 54, 60):
        p.box(x - 2, x + 2, b, b + 0.08, 0.05, 3.9, "MetalSteel")
    p.text("GARDEN CENTER", -50, b + 0.12, 4.9, 1.2, "PaintNavy", 0.06)
    for x in range(-68, -31, 4):  # fenced yard
        p.box(x - 0.08, x + 0.08, b + 9.9, b + 10.06, 0, 3.0, "MetalDark")
    for z in (0.3, 1.2, 2.1, 3.0):
        p.box(-68, -32, b + 9.95, b + 10.01, z - 0.03, z + 0.03, "MetalDark")
    for i, x in enumerate((-64, -59, -54, -49, -44, -39)):
        p.box(x - 1.6, x + 1.6, b + 3, b + 7, 0, 0.9, ("Wood", "PaintOrange")[i % 2])
    for x in (-60, -30, 25, 55):
        for y in (-25, 5, 25):
            p.box(x - 2, x + 2, y - 1.4, y + 1.4, 8.6, 10.2, "MetalSteel")
    p.done()


# ---------- the town ----------
def simple(g, lo=0.4):
    """Only polygons, no slivers."""
    if g.is_empty:
        return MultiPolygon()
    return MultiPolygon([q for q in getattr(g, "geoms", [g]) if q.geom_type == "Polygon" and q.area > lo])


COUNTRY = 15800.0  # width of the country photo around town, the same as in survey.py


def countryside(limits, KIT, MATS, put):
    """The real fields and woods out to the horizon, simple because nobody gets close."""
    r = Raw("Ground_Country", MATS)
    x0, y0, x1, y1 = limits.bounds
    e = COUNTRY / 2
    r.flat(box(-e, -e, e, e).difference(limits), CURB - 0.02, "Country")
    n, k = len(SURVEY["woods"]), 40.0
    start = -n * k / 2
    wood = np.array([[c == "1" for c in row] for row in SURVEY["woods"]])
    for j in range(n):
        for i in range(n):
            x, y = start + i * k, start + j * k
            if x + k > x0 - 20 and x < x1 + 20 and y + k > y0 - 20 and y < y1 + 20:
                wood[j, i] = False
            if any(math.dist((x + k / 2, y + k / 2), q) < antigo_jail.CLEARING for q in (antigo_jail.JAIL, antigo_jail.PRISON)):
                wood[j, i] = False
    own = np.random.default_rng(8)
    high = 10 + 5 * own.random((n + 1, n + 1))
    bend = own.uniform(-13, 13, (n + 1, n + 1, 2))  # so that the edges of the woods aren't straight
    at = lambda i, j: (start + i * k + bend[j, i, 0], start + j * k + bend[j, i, 1])
    uv = lambda q: (q[0] / COUNTRY, q[1] / COUNTRY)
    for j, i in zip(*np.nonzero(wood)):
        ring = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
        r.face([(*at(a, b), high[b, a]) for a, b in ring], [uv(at(a, b)) for a, b in ring], "Country")
        for (a, b), (c, d), (di, dj) in zip(ring, ring[1:] + ring[:1], ((0, -1), (1, 0), (0, 1), (-1, 0))):
            if 0 <= i + di < n and 0 <= j + dj < n and not wood[j + dj, i + di]:
                p, q = at(a, b), at(c, d)
                r.face([(*p, 0), (*q, 0), (*q, high[d, c]), (*p, high[b, a])], [uv(p), uv(q), uv((q[0] - di * 18, q[1] - dj * 18)), uv((p[0] - di * 18, p[1] - dj * 18))], "Country")
    r.done(KIT, (0, 0))
    put(r.name, 0, 0)


def road_width(r, seen):
    """seen is the width measured from the aerial photo."""
    line = LineString(r["p"])
    c = line.centroid
    if abs(c.x) < 430 and abs(c.y - 5) < 9 and abs(r["p"][0][1] - r["p"][-1][1]) < 12 and r["w"] > 9:
        return CURB_N - CURB_S  # 5th Avenue downtown
    return min(5.8, max(2.8, seen)) if r["w"] < 7 else min(14.0, max(6.5, seen))


def town(Part, KIT, MATS, put):
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "antigo_map.json")) as f:
        M = json.load(f)
    repeated(Part, KIT, MATS)
    antigo_streets.things(Part)
    landmarks(Part)
    streets = [(r, q) for r, q in zip(M["roads"], SURVEY["streets"]) if len(r["p"]) > 1 and q[2]]
    roads = [(LineString(q[1]), road_width(r, q[2]), "main" if r["k"] == "road" and r["w"] > 10.4 else r["k"]) for r, q in streets]
    surfaces = [q[0] for _, q in streets]
    pave = unary_union([l.buffer(w / 2, quad_segs=5) for l, w, _ in roads]).buffer(2.5, quad_segs=4).buffer(-2.5, quad_segs=4)
    topping = {}  # streets that aren't the usual pale old asphalt
    for k, mat in (("blacktop", "Blacktop"), ("gravel", "Gravel"), ("concrete", "Concrete")):
        topping[mat] = unary_union([l.buffer(w / 2 + 0.5, cap_style="flat") for (l, w, _), s in zip(roads, surfaces) if s == k and (k != "gravel" or w < 6)] or [Polygon()])
    land = {}
    for a in M["land"]:
        g = Polygon(a["p"], a["h"]).buffer(0)
        land.setdefault(a["k"], []).append(g)
    land = {k: unary_union(v) for k, v in land.items()}
    prints = [(Polygon(b["p"]).buffer(0), b["k"]) for b in M["buildings"]]
    middle = box(EDGE_W, -48, EDGE_E, 58)
    prints = [(tidy(g), k) for g, k in prints if g.geom_type == "Polygon"]
    prints = [(g, k) for g, k in prints if g.geom_type == "Polygon" and g.area > 14 and g.intersection(middle).area < 0.25 * g.area]
    built, real = real_buildings(prints, M, land)
    prints = built + [(b.shape, b.kind) for b in real]
    limits = box(*M["edges"])  # Western Ave, Forrest Ave, Eastview Dr and the farm store on US 45, plus a little
    paved = {}
    for kind, outer, *holes in SURVEY["paved"]:
        if kind == "concrete" and Polygon(outer).area > 500:
            kind = "lot"  # from the air, sun-bleached asphalt looks like concrete
        paved.setdefault({"lot": "Lot", "blacktop": "Blacktop", "concrete": "Concrete", "gravel": "Gravel"}[kind], []).append(Polygon(outer, holes).buffer(0))
    busy = unary_union([b.shape.buffer(30) for b in real if b.shape.area > 180 and b.trade != "works" and (b.trade or b.kind not in ("", "res", "bare", "farm", "ind", "works", "power"))] + [g.buffer(45) for g, _ in built])
    stalls = parking([g for k in ("Lot", "Blacktop", "Concrete") for q in paved[k] for g in getattr(q, "geoms", [q]) if g.area > 900 and g.intersects(busy)], prints, pave)
    stalls = [q for q in stalls if not any(g.contains(Point(q[0], q[1])) for g in antigo_jobs.YARDS)]
    place_homes(real, roads, [g for v in paved.values() for g in v] + [l.buffer(w / 2) for l, w, _ in roads], KIT, MATS, put, limits)
    sx, sy = M["marks"]["courthouse"]  # the walk up to the courthouse steps
    DRIVES["Concrete"] += [strip((sx + 14, sy), (sx + 75, sy), 2.2), strip((sx + 40, sy), (sx + 75, sy + 34), 1.8), strip((sx + 40, sy), (sx + 75, sy - 34), 1.8)]
    DRIVES["Lot"] += [box(x - 15, y - 12, x + 15, y + 12) for x, y in M["gas"]]
    for k, g in antigo_civic.walks() + antigo_works.walks() + antigo_parks.walks() + antigo_jobs.walks():
        DRIVES[k].append(g)
    drives = {k: simple(unary_union(v).difference(pave).difference(CORE)) for k, v in DRIVES.items()}  # laid by hand or by rule
    grounds = unary_union([g.buffer(3) for g, _ in built])  # the hand-built places paint their own
    paved = {"Real" + k: simple(unary_union(v).difference(pave).difference(CORE), 3) for k, v in paved.items()}
    drives.update(paved)
    walks = []
    central = box(-1000, -900, 1250, 1050)
    town_land = prep(limits.difference(unary_union([land[k] for k in ("farm", "forest", "water") if k in land])))
    for (l, w, k), (r, (*_, left, right)) in zip(roads, streets):
        if r["w"] < 7 or k == "prim":
            continue
        downtown = central.contains(l.centroid) and town_land.contains(l.centroid.buffer(0.5))
        for turn, far in ((1, left), (-1, right)):
            if far is None and downtown:
                far = w / 2 + 3.15  # hidden in the photo, so the usual distance
            if far:
                far = max(far, w / 2 + 1)
                walks.append(l.buffer(turn * (far + 0.75), cap_style="flat", single_sided=True).difference(l.buffer(turn * (far - 0.75), cap_style="flat", single_sided=True)))
    water = land.get("water", MultiPolygon())
    walks = simple(unary_union(walks).difference(pave.buffer(0.3)).difference(water).difference(CORE))
    curbs = simple(pave.buffer(0.18, quad_segs=3).difference(pave).difference(CORE).difference(water))

    gutter = simple(pave.difference(pave.buffer(-0.45)).intersection(central).difference(CORE.buffer(1)).difference(water))
    country = unary_union([l.buffer(w / 2 + 1.3, cap_style="flat") for l, w, k in roads if w > 6 and not central.contains(l.centroid)] or [Polygon()])
    shoulder = simple(country.difference(pave.buffer(0.18)).difference(water).difference(CORE))
    for k in drives:
        drives[k] = simple(drives[k].difference(walks).difference(water))
    parts = [g for k in drives for g in drives[k].geoms]
    lots, lanes = unary_union([g for g in parts if g.area > 300]), unary_union([g for g in parts if g.area <= 300])
    shapely.prepare(lots)
    islands = [q for q in shapely.points([t[:2] for t in SURVEY["trees"]]) if lots.contains(q)]  # a tree in a parking lot gets a patch of grass
    patches = unary_union([q.buffer(1.5, quad_segs=3) for q in islands])
    for k in drives:
        drives[k] = simple(drives[k].difference(patches))
    shade = STRtree(islands)
    stalls = [q for q in stalls if not len(shade.query(Point(q[0], q[1]), "dwithin", 4.0))]
    print(len(islands), "trees in parking lots")
    look = {"farm": "Field", "forest": "ForestFloor", "pitch": "Turf"}
    taken = unary_union([pave.buffer(0.18), walks, CORE, water])
    nx, ny = int((limits.bounds[2] - limits.bounds[0]) // CHUNK) + 1, int((limits.bounds[3] - limits.bounds[1]) // CHUNK) + 1
    if "forest" in land:  # the map's woods are partly open marsh: bare forest floor only under real trees
        shade = unary_union(shapely.buffer(shapely.points([t[:2] for t in SURVEY["trees"]]), 9, quad_segs=2)).buffer(-4).simplify(1.0)
        land = {**land, "forest": land["forest"].intersection(shade), "farm": unary_union([land.get("farm", Polygon()), land["forest"].difference(shade)])}
        land["forest"], land["farm"] = simple(land["forest"]), simple(land["farm"])
    layers = {k: g.simplify(0.4) for k, g in land.items() if k in ("pitch", "forest", "farm")}
    corner_spots = []
    antigo_streets.plan(roads, pave, prints, central, limits, corner_spots)
    order = [k for k in ("pitch", "forest", "farm") if k in layers]
    count, shore = 0, water.buffer(1)
    for i in range(nx):
        for j in range(ny):
            ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
            cell = box(ax, ay, ax + CHUNK, ay + CHUNK).intersection(limits)
            if cell.is_empty:
                continue
            r = Raw(f"Ground_{i}_{j}", MATS)
            clip = lambda g: simple(shapely.clip_by_rect(g, *cell.bounds), 0).buffer(0)  # far faster than cutting the whole town's shape every time
            local = clip(pave).difference(CORE)
            bed = local.difference(clip(water)).difference(gutter)
            for mat, g in topping.items():
                g = clip(g)
                if not g.is_empty:
                    r.flat(simple(bed.intersection(g)), 0.0, mat)
                    bed = bed.difference(g)
            r.flat(simple(bed), 0.0, "Road")
            r.flat(simple(clip(gutter), 0.02), 0.0, "Concrete")
            deck = simple(local.intersection(shore))  # bridges
            r.flat(deck, 0.0, "Road")
            free = simple(cell.difference(clip(taken)), 0.01)
            for k, g in (("Gravel", shoulder), *drives.items()):
                g = clip(g).intersection(free) if not free.is_empty else free
                if not g.is_empty:
                    r.flat(simple(g), CURB, k.removeprefix("Real"))
                    free = simple(free.difference(g), 0.01)
            for k in order:
                g = clip(layers[k]).intersection(free) if not free.is_empty else free
                if g.is_empty:
                    continue
                r.flat(simple(g), CURB, look[k])
                free = simple(free.difference(g), 0.01)
            r.flat(simple(free), CURB, "Grass")
            r.flat(simple(clip(walks)), CURB + 0.01, "Concrete")
            r.flat(simple(clip(curbs), 0.02), CURB + 0.01, "Concrete")
            wet = clip(water).difference(CORE)
            r.flat(simple(wet), -0.7, "Water")
            for g in getattr(wet, "geoms", [wet]):  # banks
                if g.geom_type == "Polygon":
                    for ring in (g.exterior, *g.interiors):
                        q = list(ring.coords)
                        for a, b in zip(q, q[1:]):
                            if on_seam(a, b, cell):
                                continue
                            r.wall(b, a, -0.7, CURB, "ForestFloor")
                            r.wall(a, b, -0.7, CURB, "ForestFloor")
            for g in local.geoms if hasattr(local, "geoms") else [local]:  # curb faces
                if g.geom_type == "Polygon":
                    for ring in (g.exterior, *g.interiors):
                        q = list(ring.coords)
                        for a, b in zip(q, q[1:]):
                            if on_seam(a, b, cell):
                                continue
                            r.wall(a, b, 0, CURB + 0.01, "Concrete")
                            r.wall(b, a, 0, CURB + 0.01, "Concrete")
            stripes(r, roads, cell)
            antigo_streets.draw(r, ax, ay, CHUNK)
            for x, y, t, _ in stalls:
                if ax <= x < ax + CHUNK and ay <= y < ay + CHUNK:
                    along, over = np.array([math.cos(t), math.sin(t)]), np.array([-math.sin(t), math.cos(t)])
                    m = np.array([x, y]) + along * 1.35
                    r.face([(*(m + along * a + over * b), CURB + 0.012) for a, b in ((-0.05, -2.6), (0.05, -2.6), (0.05, 2.6), (-0.05, 2.6))], [(0, 0)] * 4, "PaintWhite")
            if r.f:
                r.done(KIT, (ax, ay))
                put(r.name, ax, ay)
                count += 1
    print(count, "ground pieces")
    countryside(limits, KIT, MATS, put)

    big = place_buildings(real, land, roads, M, KIT, MATS, put, limits)
    plant(prints, unary_union([pave, walks, lanes]), land)
    for x, y, w, d in SURVEY["pools"]:
        SPOTS.append(("PoolRound", x, y, CURB, 0, w / 2, d / 2, 1))
    yard = random.Random(1878)
    for x, y in SURVEY["graves"]:
        SPOTS.append((yard.choices(GRAVES, (22, 30, 16, 24, 4, 4))[0], x, y, CURB, yard.choice((0, 180)) + yard.uniform(-3, 3), 1, 1, yard.uniform(0.85, 1.15)))
    clutter(M, real, roads, prints, pave.union(walks), lots, stalls, central, limits, KIT, MATS, put)
    park_cars(roads)
    for x, y, t, busy in stalls:
        if rnd.random() < busy:
            SPOTS.append((rnd.choice(CARS), x, y, CURB, math.degrees(t) + rnd.choice((0, 180)) + rnd.uniform(-2, 2), 1, 1, 1))
    for name, (x, y), yaw in (("WaterTower", M["marks"]["water_tower"], 20),):
        put(name, x, y, CURB, yaw)
    posts = STRtree([Point(q[1], q[2]) for q in corner_spots])  # signs and lights win over a hydrant or tree in the same place
    SPOTS[:] = [q for q in SPOTS if not (q[0].startswith(("Hydrant", "Tree", "Pine", "RedPine", "Shrub")) and len(posts.query(Point(q[1], q[2]), "dwithin", 0.9)))]
    SPOTS.extend(corner_spots)
    print(big, "larger buildings,", len(HOMES), "homes,", len(SPOTS), "repeated things")


EDGE_W, EDGE_E = -181.0, 147.0


def parking(lots, prints, pave):
    """Stalls in the bigger parking lots: (x, y, angle along the row, how busy)."""
    out = []
    blocked = prep(unary_union([g.buffer(2.5) for g, _ in prints] + [pave.buffer(0.6), CORE]))
    shops = unary_union([g for g, k in prints if g.area > 1800 and k in ("shop", "com", "retail", "parking")])
    street = pave.buffer(1.5)
    for g in lots:
        if g.area < 900:
            continue
        g = g.difference(street)
        g = max(getattr(g, "geoms", [g]), key=lambda q: q.area, default=g)
        if g.area < 900:
            continue
        rect = np.array(g.minimum_rotated_rectangle.exterior.coords)[:4]
        a, b = rect[1] - rect[0], rect[2] - rect[1]
        if np.hypot(*a) < np.hypot(*b):
            rect, a, b = np.roll(rect, -1, 0), b, -a
        L, W = np.hypot(*a), np.hypot(*b)
        a, b, t = a / L, b / W, math.atan2(a[1], a[0])
        inner = prep(g.buffer(-1.0))
        rows = [v + o for v in np.arange(3.6, W, 17.0) for o in (0, 5.4)]
        for v in rows:
            for u in np.arange(2.0, L, 2.7):
                c = rect[0] + a * u + b * v
                spot = Polygon([c + a * p * 1.3 + b * q * 2.6 for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                if inner.contains(spot) and not blocked.intersects(spot):
                    out.append((c[0], c[1], t, 0.2 if not shops.is_empty and shops.distance(Point(c)) < 70 else 0.06))
    print(len(out), "parking stalls")
    return out


def on_seam(a, b, cell):
    """True where a line only exists because the ground is cut into pieces."""
    x0, y0, x1, y1 = cell.bounds
    return any(abs(a[k] - v) < 0.02 and abs(b[k] - v) < 0.02 for k, v in ((0, x0), (0, x1), (1, y0), (1, y1)))


def tidy(g):
    """Map tracing rounds corners off; most buildings are rectangles."""
    r = g.minimum_rotated_rectangle
    return r if g.area > 0.78 * r.area else g.buffer(1.2, join_style="mitre").buffer(-1.2, join_style="mitre").simplify(1.5)


def stripes(r, roads, cell):
    """Center lines on the main streets."""
    for l, w, k in roads:
        main = k in ("trunk", "prim", "main")
        if not main or not l.intersects(cell):
            continue
        part = l.intersection(cell).difference(CORE)
        for g in getattr(part, "geoms", [part]):
            if g.geom_type != "LineString" or g.length < 30:
                continue
            n = int(g.length // 12)
            for i in range(n):
                a, b = np.array(g.interpolate(i * 12).coords[0]), np.array(g.interpolate(i * 12 + (12 if k == "trunk" else 4)).coords[0])
                d = b - a
                L = np.hypot(*d)
                if L < 1:
                    continue
                s = np.array([-d[1], d[0]]) / L
                for off in ((-0.2, 0.08) if k == "trunk" else (-0.06,)):
                    q = [a + s * off, b + s * off, b + s * (off + 0.12), a + s * (off + 0.12)]
                    r.face([(*x, 0.012) for x in q], [(0, 0)] * 4, "RoadYellow")


def nearest_road(point, lines, tree):
    i = tree.nearest(point)
    l = lines[i]
    q = l.interpolate(l.project(point))
    return i, q, math.degrees(math.atan2(q.y - point.y, q.x - point.x))


class Building:
    """One real building: its outline, what it is, its survey record, and the colors of the business in it, if any."""

    def __init__(self, shape, kind, record, trade=None, paint=None):
        self.shape, self.kind, self.record, self.trade, self.paint, self.done = shape, kind, record, trade, paint, False


def real_buildings(prints, M, land):
    """Splits the town into the outlines that are hand-built elsewhere, and every other measured building."""
    marks = [Point(M["marks"][k]) for k in ("courthouse", "museum", "farm_store")]
    built = [(g, k) for g, k in prints if antigo_works.claims(g) or antigo_stores.claims(g) or antigo_parks.claims(g) or antigo_jobs.claims(g) or antigo_civic.replaces(g) or any(p.distance(g) < 14 for p in marks)]
    hand = [g for g, _ in built] + [box(EDGE_W, -48, EDGE_E, 58)]
    hands, olds, gas = STRtree(hand), STRtree([g for g, _ in prints]), [Point(q) for q in M["gas"]]
    zones = {k: prep(land[k]) for k in ("shop", "works", "farm") if k in land}
    shops = [(Point(q[0], q[1]), q) for q in BUSINESSES]
    tree = STRtree([p for p, _ in shops])
    out, taken = [], set()
    for record in SURVEY["buildings"]:
        g = Polygon(record[0]).buffer(0)
        if g.geom_type != "Polygon" or g.area < 6 or any(hand[i].intersection(g).area > 0.2 * min(g.area, hand[i].area) for i in hands.query(g)) or antigo_civic.replaces(g) or antigo_jobs.claims(g):
            continue
        roof = [q for q in record[2] if q[5] > 3.4]
        canopy = next((i for i, p in enumerate(gas) if i not in taken and g.buffer(3).contains(p) and g.area < 420), None)
        if canopy is not None and roof:
            taken.add(canopy)
            CANOPIES[canopy] = (g.centroid.x, g.centroid.y, record[1])
            continue
        c = g.representative_point()
        over = max(((prints[i][0].intersection(g).area, prints[i][1]) for i in olds.query(g)), default=(0, ""))
        kind = over[1] if over[0] > 0.4 * g.area else next((k for k, z in zones.items() if z.contains(c)), "")
        shop = next((shops[i][1] for i in tree.query(g, "intersects")), None)
        trade, paint = (shop[2], (f"Paint{shop[3]}", f"Paint{shop[4]}") if shop[3] else None) if shop else (None, None)
        out.append(Building(g, kind, record, trade, paint))
    print(len(built), "hand-built outlines,", len(out), "measured buildings")
    return built, out


CANOPIES = {}  # which gas canopies the survey saw: number: (x, y, turn)


def roof_paint(record, kind):
    return f"{kind}{record[4]}" if record[4] is not None else {"Roof": "RoofDark", "Sheet": "MetalSteel", "Flat": "Lot"}[kind]


def place_homes(real, roads, paved, KIT, MATS, put, limits):
    """Houses, garages, sheds, and every shop or workshop with a pitched roof."""
    lines, solid, hard = [l for l, w, _ in roads if w > 6], [b.shape for b in real], [p for g in paved for p in getattr(g, "geoms", [g]) if p.geom_type == "Polygon"]
    near, others, ground = STRtree(lines), STRtree(solid), STRtree(hard)
    for g in hard:
        shapely.prepare(g)
    for g in solid:
        shapely.prepare(g)
    on_pavement = lambda x, y: len(ground.query(Point(x, y), "within")) > 0
    meshes = {}
    for n, b in enumerate(real):
        rects, area = b.record[2], b.shape.area
        big = max(rects, key=lambda q: (q[2] - q[0]) * (q[3] - q[1])) if rects else None
        flat = big is not None and (big[4] == "flat" or big[6] - big[5] < 0.35)
        shop = b.kind in ("com", "retail", "shop") or b.trade not in (None, "church", "works")
        if (flat and (area > 260 or (shop and area > 75))) or (big is None and area > 420) or area > 6000:
            continue  # place_buildings puts up the flat-roofed ones
        b.done = True
        trade = b.trade
        if trade in ("gas", "inn", "hall"):
            trade = {"gas": "shop", "inn": None, "hall": "garage"}[trade]
        if area < 75 and trade not in ("shop", "diner", "bar", "garage"):
            trade = None
        elif trade is None and b.kind == "church" and area > 120:
            trade = "church"
        elif trade is None and area >= 75 and (b.kind in ("ind", "works", "power", "farm") or (area > 110 and b.kind in ("shop", "com", "retail", "fair", "park"))):
            trade = "works" if b.kind not in ("com", "retail") or area > 300 else "office"
        c = b.shape.centroid
        _, _, toward = nearest_road(c, lines, near)
        i, j = int((c.x - limits.bounds[0]) // CHUNK), int((c.y - limits.bounds[1]) // CHUNK)
        r = meshes.setdefault((i, j), Raw(f"Houses_{i}_{j}", MATS))
        blocked = lambda x, y: any(k != n for k in others.query(Point(x, y), "within"))
        vivid = b.record[4] is not None and max(SURVEY["paints"][b.record[4]]) > 2.0 * min(SURVEY["paints"][b.record[4]]) and max(SURVEY["paints"][b.record[4]]) != SURVEY["paints"][b.record[4]][0]
        home = antigo_homes.Home(r, b.shape, b.record, toward, on_pavement, blocked, roof_paint(b.record, "Sheet" if trade == "works" or vivid else "Roof"), trade, b.paint).build()
        yard(b, home, trade, area, on_pavement, lines, near, roads)
        if trade == "church" and area > 150:
            t = math.radians(toward)
            q = home.main
            m = np.array(home.at((q[0] + q[2]) / 2, (q[1] + q[3]) / 2)) + np.array([math.cos(t), math.sin(t)]) * (max(q[2] - q[0], q[3] - q[1]) / 2 - 3 if q[4] == ("u" if home.front in (1, 3) else "v") else 0)
            SPOTS.append(("Steeple", m[0], m[1], CURB + max(0, q[6] - 4.5), math.degrees(math.atan2(home.s, home.c)), 1, 1, 1))
    for (i, j), r in meshes.items():
        ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
        r.done(KIT, (ax, ay))
        put(r.name, ax, ay, CURB)


def yard(b, home, trade, area, on_pavement, lines, near, roads):
    """The front walk, a car in the drive, bushes, a mailbox. The survey can't see these, so they follow rules."""
    own = home.own
    if home.drive and trade is None:
        x, y = home.drive
        c = b.shape.centroid
        q = nearest_road(Point(x, y), lines, near)[1]
        gap = math.dist((x, y), (q.x, q.y))
        steps = [(x + (q.x - x) * f, y + (q.y - y) * f) for f in np.linspace(0.1, 0.8, 6)]
        if gap < 38 and sum(on_pavement(*p) for p in steps) < 3 and not LineString([(x, y), (q.x, q.y)]).intersects(b.shape):  # a drive hidden under trees
            DRIVES[own.choice(("Lot", "Concrete", "Gravel", "Blacktop"))].append(strip((x, y), (q.x, q.y), 3.2))
        d = min(home.at(1, 0), home.at(-1, 0), home.at(0, 1), home.at(0, -1), key=lambda v: abs(b.shape.distance(Point(x + v[0] * 3, y + v[1] * 3)) - 4.0) if not b.shape.contains(Point(x + v[0], y + v[1])) else 99)
        at = (x + d[0] * 3.2, y + d[1] * 3.2)
        if own.random() < 0.42 and on_pavement(*at):
            SPOTS.append((own.choice(CARS), at[0], at[1], CURB, math.degrees(math.atan2(d[1], d[0])) - 90 + own.choice((0, 180)), 1, 1, 1))
        if own.random() < 0.3:
            s = (d[1] * 3.3 - d[0] * 0.5, -d[0] * 3.3 - d[1] * 0.5)
            if not on_pavement(x + s[0], y + s[1]) and b.shape.distance(Point(x + s[0], y + s[1])) > 0.3:
                SPOTS.append(("TrashCart", x + s[0], y + s[1], CURB, math.degrees(math.atan2(d[1], d[0])) - 90, 1, 1, 1))
    if not home.door or trade is not None or home.small or b.kind in ("school", "fair"):
        return
    x, y, fx, fy = home.door
    d = np.array([fx - x, fy - y])
    # Where somebody leaving stands: a few steps out, or beside the door if another building is that close.
    spots = [(x + d[0] * k - d[1] * m, y + d[1] * k + d[0] * m) for k in (3.0, 2.2, 1.5, 0.9) for m in (0, 1.5, -1.5, 3.0, -3.0)]
    out = next((p for p in spots if not home.blocked(*p) and b.shape.distance(Point(p)) > 0.45), (x + d[0] * 0.7, y + d[1] * 0.7))
    HOMES.append((b.shape.centroid.x, b.shape.centroid.y, *out))
    i, q, _ = nearest_road(Point(x, y), lines, near)
    v = np.array([q.x - x, q.y - y])
    if d.dot(v) > 0.6 * np.hypot(*v) and np.hypot(*v) < 45:  # straight out from the door, as far as the curb
        reach = d.dot(v) - road_width_of(roads, lines[i]) / 2 + 0.3
        if reach > 2.5:
            DRIVES["Concrete"].append(strip((x + d[0] * 0.9, y + d[1] * 0.9), (x + d[0] * reach, y + d[1] * reach), 1.1))
            if own.random() < 0.4:
                m = np.array([x, y]) + d * (reach - 0.9) + np.array([-d[1], d[0]]) * 1.6
                SPOTS.append(("Mailbox", m[0], m[1], CURB, math.degrees(math.atan2(d[1], d[0])) - 90, 1, 1, 1))
    s = np.array([-d[1], d[0]])
    for side in (-1, 1):  # bushes along the front
        for k in range(own.choice((0, 0, 1, 2, 3))):
            m = np.array([x, y]) + s * side * (1.9 + k * 1.15) + d * 0.85
            behind = Point(*(m - d * 1.5))
            if b.shape.contains(behind) and not b.shape.buffer(0.2).contains(Point(*m)) and not on_pavement(*m):
                z = own.uniform(0.6, 1.05)
                SPOTS.append(("Shrub", m[0], m[1], CURB, own.uniform(0, 360), z, z, z))


def road_width_of(roads, line):
    return next(w for l, w, _ in roads if l is line)


def pieces(b):
    """Cuts a flat-roofed building where its height changes: (outline, height)."""
    g, rects = b.shape, b.record[2]
    if not rects:
        return [(g, None)]
    t = b.record[1]
    c, s = math.cos(t), math.sin(t)
    main = max(rects, key=lambda q: (q[2] - q[0]) * (q[3] - q[1]))
    level = lambda q: (q[5] + q[6]) / 2
    out, rest = [], g
    for q in rects:
        if q is not main and abs(level(q) - level(main)) > 1.1 and (q[2] - q[0]) * (q[3] - q[1]) > 25 and level(q) > 2.3:
            part = Polygon([(u * c - v * s, u * s + v * c) for u, v in ((q[0], q[1]), (q[2], q[1]), (q[2], q[3]), (q[0], q[3]))])
            out.append((part, level(q)))
            rest = rest.difference(part.buffer(0.05, join_style="mitre"))
    rest = rest.buffer(-0.6, join_style="mitre").buffer(0.6, join_style="mitre")
    return [(p, level(main)) for p in getattr(rest, "geoms", [rest]) if p.geom_type == "Polygon" and p.area > 12] + out


def place_buildings(real, land, roads, M, KIT, MATS, put, limits):
    """Landmarks, and every flat-roofed building."""
    lines = [l for l, _, _ in roads]
    tree, solid = STRtree(lines), [b.shape for b in real]
    others = STRtree(solid)
    chunks, n = {}, 0
    for mark, name, yaw in (("courthouse", "Courthouse", -90), ("museum", "Museum", -90), ("farm_store", "FarmStore", 83)):
        x, y = M["marks"][mark]
        put(name, x, y, CURB, yaw)
        if mark != "farm_store":  # that one collides with its real shape
            SOLID.append((x - 12, x + 12, y - 12, y + 12, 0, 13))
    lots = [Polygon(q[1]) for q in SURVEY["paved"]]
    lots = [q for q in lots if q.area > 900]
    for number, b in enumerate(real):
        if b.done:
            continue
        g, kind = b.shape, b.kind
        c = g.centroid
        _, _, toward = nearest_road(c, lines, tree)
        n += 1
        kind = {"church": "church", "gas": "shop", "works": "ind", "hall": "office", "inn": "res", None: kind if kind != "farm" else "ind"}.get(b.trade, "shop" if g.area < 1800 else "retail")
        if g.area > 1800 and kind in ("shop", "com", "retail", "parking") and lots:  # big stores face their parking lot
            q = min(lots, key=lambda v: v.distance(g)).centroid
            toward, kind = math.degrees(math.atan2(q.y - c.y, q.x - c.x)), "bigbox"
        elif kind == "" and g.area < 400:
            kind = "office"
        i, j = int((c.x - limits.bounds[0]) // CHUNK), int((c.y - limits.bounds[1]) // CHUNK)
        r = chunks.setdefault((i, j), Raw(f"Blocks_{i}_{j}", MATS))
        parts = pieces(b)
        own = random.Random(int(c.x * 7 + c.y * 13))
        style = own.getstate()

        def blocked(x, y, z, me=None):
            p = Point(x, y)
            return any(k != number for k in others.query(p, "within")) or any(q is not me and h is not None and h > z and q.contains(p) for q, h in parts)

        for part, h in parts:
            own.setstate(style)  # one building, one look
            extrude(r, part, kind, toward, own, h, b, blocked)
        if kind == "church" and g.area > 200:
            m = np.array([c.x, c.y])
            q = min(np.array(g.exterior.coords), key=lambda v: Point(v).distance(lines[tree.nearest(Point(v))]))
            q = m + (q - m) * 0.7
            SPOTS.append(("Steeple", q[0], q[1], CURB + max(0, (parts[0][1] or 6) - 2), toward, 1, 1, 1))
    for (i, j), r in chunks.items():
        ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
        r.done(KIT, (ax, ay))
        put(r.name, ax, ay, CURB)
    return n


def rooftop(r, g, z, own, works):
    """Air conditioners, vents and hatches on a flat roof."""
    inside = prep(g.buffer(-2.6))
    x0, y0, x1, y1 = g.bounds
    want, tries = min(9, int(g.area // (700 if works else 260))), 0
    while want > 0 and tries < 60:
        tries += 1
        x, y = own.uniform(x0, x1), own.uniform(y0, y1)
        w, d, t = (0.45, 0.45, 0.9) if works or own.random() < 0.3 else (own.uniform(0.8, 1.6), own.uniform(0.6, 1.1), own.uniform(1.0, 1.6))
        if not inside.contains(box(x - w, y - d, x + w, y + d)):
            continue
        want -= 1
        r.block((x - w, y + d), (x + w, y + d), -2 * d, 0, z, z + t, "MetalSteel")
        r.wall((x + w, y + d), (x - w, y + d), z, z + t, "MetalSteel")
        r.wall((x - w + 0.15, y - d), (x + w - 0.15, y - d), z + 0.25, z + t - 0.2, "MetalDark", 0.02)


def extrude(r, g, kind, toward, rnd, height, about, blocked):
    """Walls, flat roof, windows and doors for one flat-roofed building, or for one part of it."""
    whole, g = g, g.simplify(0.5)
    big = g.area
    shop = kind in ("com", "retail", "shop")
    works = kind in ("ind", "power", "works")
    if kind == "bigbox":
        h, wall, floors = rnd.choice((7.5, 8.5)), rnd.choice(("StuccoCream", "PaleTan", "PaleTaupe", "PaleCream")), 1
    elif kind == "church":
        h, wall, floors = 7.5, rnd.choice(("BrickRed", "PaleTan", "StoneTan")), 1
    elif kind == "school":
        h, wall, floors = (8.5 if big > 1500 else 5), rnd.choice(("PaleTan", "BrickRed", "PaleTaupe")), 2 if big > 1500 else 1
    elif works:
        h, wall, floors = rnd.choice((5.5, 6.5, 8)), rnd.choice(("RibWhite", "RibSteel", "SidingTan", "SidingGrey", "SidingWhite")), 1
    elif shop:
        floors = 2 if rnd.random() < 0.4 and big < 900 else 1
        h, wall = 4.6 + 3.4 * (floors - 1), rnd.choice(("BrickRed", "BrickBrown", "PaleTan", "PaleCream", "StuccoCream", "StoneTan", "PaleTaupe", "SidingCream"))
    else:
        floors = 2 if big > 700 else 1
        h, wall = 3.8 * floors + 0.8, rnd.choice(("BrickRed", "BrickBrown", "PaleTan", "PaleTaupe", "StuccoLime"))
    if height:  # what the survey measured, with room for the low wall around the roof
        h = max(2.7, height + 0.45)
        floors = 1 if kind in ("bigbox", "church") or works else max(1, round((h - 1.0) / 3.6))
    storey = max(2.9, (h - 0.6) / floors)
    q = [tuple(v) for v in np.array(g.exterior.coords)[:-1]]
    if not g.exterior.is_ccw:
        q = q[::-1]
    r.flat(g, h - 0.45, roof_paint(about.record, "Flat"))
    trim = rnd.choice(("Concrete", "PaintWhite", "PaintBrown", "MetalDark"))
    band = rnd.choice(("PaintNavy", "PaintGreen", "PaintMaroon", "PaintBrown", "PaintBlue", "PaintRed"))
    band, accent = about.paint or (band, "PaintWhite")
    own, flats = rnd, kind == "res"
    rooftop(r, g, h - 0.45, own, works)
    fronts = [(math.dist(a, b), a) for a, b in zip(q, q[1:] + q[:1]) if math.dist(a, b) > 5 and abs((math.degrees(math.atan2(a[0] - b[0], b[1] - a[1])) - toward + 180) % 360 - 180) < 50]
    best = max(fronts)[1] if fronts else None  # the wall that carries the name
    r.flat(g.buffer(0.12, join_style="mitre").difference(g.buffer(-0.3, join_style="mitre")), h, trim)
    for a, b in zip(q, q[1:] + q[:1]):
        L = math.dist(a, b)
        r.wall(a, b, 0, h, wall)
        r.wall(b, a, h - 0.45, h, wall, 0.3)
        r.wall(a, b, h - 0.3, h, trim, 0.12)
        if L < 3.2:
            continue
        d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
        face = math.degrees(math.atan2(-d[0], d[1]))
        front = abs((face - toward + 180) % 360 - 180) < 50
        at = lambda s: (a[0] + d[0] * s, a[1] + d[1] * s)

        def opening(s, w, z0, z1, mat="PaneDark", frame="PaintWhite"):
            z1 = min(z1, h - 0.5)
            if any(blocked(*(np.array(at(s + w * k)) + np.array([d[1], -d[0]]) * 0.6), z0, whole) for k in (-0.45, 0, 0.45)):
                return
            r.wall(at(s - w / 2 - 0.09), at(s + w / 2 + 0.09), z0 - 0.09, z1 + 0.09, frame, 0.03)
            r.wall(at(s - w / 2), at(s + w / 2), z0, z1, antigo_homes.night_pane(*at(s), z0, 25, 15) if mat == "PaneDark" else mat, 0.05)
            if mat == "MetalSteel":  # panel lines on a roll-up door
                for k in range(1, 5):
                    z = z0 + (z1 - z0) * k / 5
                    r.wall(at(s - w / 2), at(s + w / 2), z - 0.02, z + 0.02, "MetalDark", 0.06)
            elif z0 > 0.4:  # sill and glazing bars
                r.block(at(s - w / 2 - 0.12), at(s + w / 2 + 0.12), 0, 0.13, z0 - 0.17, z0 - 0.07, trim)
                if w > 2.2:
                    for k in (-1, 1):
                        r.wall(at(s + k * w / 6 - 0.03), at(s + k * w / 6 + 0.03), z0, z1, frame, 0.07)
                elif h > 3:
                    r.wall(at(s - w / 2), at(s + w / 2), (z0 + z1) / 2 - 0.03, (z0 + z1) / 2 + 0.03, frame, 0.07)
            elif w < 2.5:  # double doors
                r.wall(at(s - 0.03), at(s + 0.03), z0, z1, frame, 0.07)
                r.wall(at(s - w * 0.3), at(s + w * 0.3), 1.02, 1.07, "Chrome", 0.08)

        def shop_front(lo, hi, trade):
            """One shop between lo and hi along this wall."""
            paint = band if lo == 0 else own.choice(("PaintNavy", "PaintGreen", "PaintMaroon", "PaintBrown", "PaintBlue", "PaintRed"))
            wide = hi - lo
            k = max(1, int(wide // (4.4 if trade == "garage" else 3.4)))
            for i in range(k):
                s = lo + wide * (i + 0.5) / k
                if trade == "garage" and i < k - 1:
                    opening(s, 3.2, 0.05, 2.85, "MetalSteel", "MetalDark")
                elif i == (k // 2 if trade != "garage" else k - 1):
                    opening(s, 1.1, 0.05, 2.3, frame="PaintBlack")
                elif trade == "bar":  # small high windows with a beer light
                    opening(s, 1.3, 1.45, 2.4, frame="PaintBlack")
                    r.wall(at(s - 0.4), at(s + 0.4), 1.8, 2.05, ("NeonRed", "NeonBlue", "LampGlow")[i % 3], 0.09)
                elif trade == "office":
                    opening(s, 1.5, 0.95, 2.5)
                else:
                    opening(s, min(2.7, wide / k - 0.5), 0.6, 2.75, frame="MetalWhite" if trade == "diner" else "PaintBlack")
            if not blocked(*(np.array(at((lo + hi) / 2)) + np.array([d[1], -d[0]]) * 0.6), 1.0, whole):  # a sign board, left blank
                top = min(3.85, h - 0.3)
                r.wall(at(lo + 0.2), at(hi - 0.2), top - 0.85, top, paint, 0.08)
                r.wall(at(lo + 0.2), at(hi - 0.2), top - 0.1, top, accent if lo == 0 else "PaintWhite", 0.1)
            if trade == "diner":  # steel trim and a shingled brow
                r.wall(at(lo), at(hi), 0.05, 0.5, "MetalSteel", 0.06)
                r.block(at(lo), at(hi), 0, 1.3, min(3.9, h - 0.2), min(3.9, h - 0.2) + 0.9, "RoofDark", low=min(3.9, h - 0.2) + 0.15)
            elif trade in ("shop", "bar") and own.random() < 0.6:
                r.block(at(lo + 0.4), at(hi - 0.4), 0.08, 1.25, 2.5, 2.98, paint, low=2.6)

        if L > 14 and not works:  # piers and downpipes break up long walls
            k = round(L / 9)
            for i in range(1, k) if kind == "bigbox" and not (front and L > 24) else ():
                r.block(at(L * i / k - 0.45), at(L * i / k + 0.45), 0, 0.22, 0, h - 0.35, wall)
        if works or shop:
            for u in (0.35, L - 0.35):
                r.block(at(u - 0.06), at(u + 0.06), 0.02, 0.14, 0.2, h - 0.3, "MetalWhite" if works else trim)
        if kind == "bigbox":
            r.wall(a, b, 0, 1.1, "StoneTan", 0.06)
            if front and L > 24:
                r.wall(a, b, h - 2.2, h - 1.0, band, 0.08)
                m = L / 2
                r.block(at(m - 9), at(m + 9), 0, 0.5, 0, h + 1.8, "StoneTan")  # entrance
                r.block(at(m - 8), at(m + 8), 0.5, 3.4, 3.5, 3.85, "PaintWhite")
                for u in (m - 7.6, m + 7.6):
                    r.block(at(u - 0.3), at(u + 0.3), 2.6, 3.2, 0, 3.5, "StoneTan")
                r.wall(at(m + 9), at(m - 9), h - 0.5, h + 1.8, "StoneTan", 0.0)
                r.wall(at(m - 7), at(m + 7), h - 2.4, h + 0.8, band, 0.56)
                for i in range(6):
                    s = m + (i - 2.5) * 2.4
                    r.wall(at(s - 1.1), at(s + 1.1), 0.05, 3.1, "PaneDark", 0.56)
            elif L > 24:
                for i in range(int(L // 26)):
                    opening(L * (i + 0.5) / int(L // 26), 3.4, 0.1, 3.8, "MetalSteel", "MetalDark")
            continue

        if works and a == best and L > 9:  # a blank name board
            r.block(at(L / 2 - 3.2), at(L / 2 + 3.2), 0.02, 0.12, h - 1.35, h - 0.55, band)
        if works:
            if front:
                k = max(1, int(L // 9))
                for i in range(k):
                    opening(L * (i + 0.5) / k, 3.6, 0.1, 3.7, "MetalSteel", "MetalDark")
            else:
                for i in range(int(L // 7)):
                    opening(L * (i + 0.5) / int(L // 7), 1.8, h - 2.0, h - 1.2, frame="MetalDark")
            continue
        for fl in range(floors):
            if shop and fl == 0 and front:
                units = max(1, int(L // 13)) if a == best else 1  # a long building is a row of shops
                for u in range(units):
                    trade = about.trade if about.trade in ("shop", "bar", "diner", "garage", "office") else own.choice(("shop", "shop", "shop", "office", "office", "diner", "garage"))
                    shop_front(u * L / units, (u + 1) * L / units, trade)
                continue
            z = 1.0 + fl * storey
            k = int(L // (5.2 if shop else 3.4))
            for i in range(k):
                if kind == "church":
                    opening(L * (i + 0.5) / k, 1.0, 1.6, 5.4, "PaintNavy")
                elif front and fl == 0 and i == k // 2:
                    opening(L * (i + 0.5) / k, 1.8, 0.05, 2.4, frame="PaintBlack")
                    r.block(at(L * (i + 0.5) / k - 1.6), at(L * (i + 0.5) / k + 1.6), 0, 1.7, 2.65, 2.85, trim)
                else:
                    opening(L * (i + 0.5) / k, 1.5, z, z + 1.6)
                    if flats and fl and i % 3 == 1 and L > 14:  # balconies
                        m = L * (i + 0.5) / k
                        r.block(at(m - 1.5), at(m + 1.5), 0, 1.4, z - 1.0, z - 0.85, "Concrete")
                        r.block(at(m - 1.5), at(m + 1.5), 1.32, 1.4, z - 0.02, z + 0.06, "MetalDark")
                        for t in range(13):
                            r.block(at(m - 1.5 + t * 0.2425), at(m - 1.46 + t * 0.2425), 1.33, 1.38, z - 0.85, z, "MetalDark")


DRIVES = {"Lot": [], "Blacktop": [], "Gravel": [], "Concrete": []}


def strip(a, b, wide):
    return LineString([tuple(a), tuple(b)]).buffer(wide / 2, cap_style="flat")


SHAPES = {"Tree": (9.0, 2.9), "TreeOld": (14.6, 6.6), "Pine": (11.0, 2.9), "RedPine": (17.0, 3.3)}  # height and crown radius as modeled


def plant(prints, pave, land):
    """Every tree the survey saw, at its own height and width."""
    solid = [g.buffer(0.4) for g, _ in prints]
    tree = STRtree(solid)
    shapely.prepare(pave)
    rings = [np.array(r.coords) for g in shapely.get_parts(pave) for r in (g.exterior, *g.interiors)]
    edges = shapely.linestrings(np.concatenate([np.stack([r[:-1], r[1:]], 1) for r in rings]))
    curb = STRtree(edges)
    near = STRtree([Point(t[0], t[1]) for t in SURVEY["trees"]])
    n = 0
    for x, y, high, wide, green in SURVEY["trees"]:
        q = Point(x, y)
        own = random.Random(round(x * 10) * 7919 + round(y * 10))
        k = curb.nearest(q)
        off = edges[k].distance(q)
        if off < (4.0 if pave.contains(q) else 0.6):  # the top leans over the street; the trunk stands beside it
            e = edges[k].interpolate(edges[k].project(q))
            (ax, ay), (bx, by) = edges[k].coords
            d = math.hypot(bx - ax, by - ay) or 1.0
            for side in (0.7, -0.7):
                q = Point(e.x + (by - ay) / d * side, e.y - (bx - ax) / d * side)
                if not pave.contains(q):
                    x, y = q.x, q.y
                    break
            if edges[curb.nearest(q)].distance(q) < 0.4:
                continue
        if CORE.contains(q) or pave.contains(q) or len(tree.query(q, "within")):
            continue
        if high > 18 and high > 8 * wide and len(near.query(q.buffer(12))) < 2:
            continue  # a tower or a chimney, not a tree
        if green:
            kind = "RedPine" if high > 13 and wide / high < 0.24 and own.random() < 0.6 else "Pine"
        else:
            kind = "TreeOld" if high > 11.5 and wide > 3.2 else "TreeRed" if own.random() < 0.05 else "Tree"
        h, r = SHAPES[kind.replace("Red", "") if kind == "TreeRed" else kind]
        tall = high / h
        out = min(max(wide * 1.12 / r, 0.6 * tall), 1.7 * tall)
        SPOTS.append((kind, x, y, CURB, own.uniform(0, 360), out, out, tall))
        n += 1
    print(n, "trees")


def clutter(M, real, roads, prints, pave, lots, stalls, central, limits, KIT, MATS, put):
    """Power lines, streetlights, lot lights, gas stations, business signs, hydrants and flags."""
    road, solid = prep(pave.buffer(0.4)), [g for g, _ in prints]
    tree = STRtree(solid)
    free = lambda x, y, r=0.6: not road.contains(Point(x, y)) and not CORE.contains(Point(x, y)) and not any(solid[i].distance(Point(x, y)) < r for i in tree.query(Point(x, y).buffer(r)))
    wires = {}

    def span(a, b):
        cell = (int((a[0] - limits.bounds[0]) // CHUNK), int((a[1] - limits.bounds[1]) // CHUNK))
        r = wires.setdefault(cell, Raw(f"Wires_{cell[0]}_{cell[1]}", MATS))
        d = (b - a) / np.hypot(*(b - a))
        s = np.array([-d[1], d[0]])
        for off, z, sag in ((-1.05, 9.05, 0.7), (0.45, 9.05, 0.7), (1.05, 9.05, 0.7), (0.0, 6.3, 0.9)):
            pts = []
            for i in range(6):
                f = i / 5
                q = a + (b - a) * f + s * off
                pts.append(np.array((q[0], q[1], CURB + z - sag * 4 * f * (1 - f))))
            for p, q in zip(pts, pts[1:]):
                e = np.array((*(s * 0.018), 0.018))  # a thin ribbon, tilted so it shows from below and from the side
                r.face([tuple(p - e), tuple(q - e), tuple(q + e), tuple(p + e)], [(0, 0)] * 4, "Wire")

    n = 0
    for l, w, k in roads:
        if w < 6 or l.length < 40:
            continue
        big = k in ("trunk", "prim")
        if not big and not limits.buffer(-30).contains(l.centroid):
            continue
        t, last = 13.0, None
        while t < l.length - 4:
            p, q = np.array(l.interpolate(t).coords[0]), np.array(l.interpolate(t + 1).coords[0])
            d = (q - p) / max(np.hypot(*(q - p)), 1e-6)
            tries = [p + np.array([d[1], -d[0]]) * (w / 2 + beside) for beside in ((3.2, 5.5, 2.0) if big else (1.0, 5.2, 0.8))]  # by the curb, or else behind the sidewalk
            tries = [q for q in tries if free(*q)]
            e = next((q for q in tries if not lots.contains(Point(q))), tries[0] if tries else None)
            if e is not None:
                face = math.degrees(math.atan2(d[1], d[0])) + 90  # +X points at the road
                SPOTS.append(("PowerPoleLight" if n % 3 == 0 and not big else "PowerPole", e[0], e[1], CURB, face, 1, 1, 1))
                n += 1
                if last is not None and np.hypot(*(e - last)) < 62:
                    span(last, e)
                last = e
            else:
                last = None
            f = p + np.array([-d[1], d[0]]) * (w / 2 + 1.6)
            if big and free(*f):
                SPOTS.append(("HighwayLight", f[0], f[1], CURB, math.degrees(math.atan2(d[1], d[0])) - 90, 1, 1, 1))
            elif not big and n % 4 == 1 and central.contains(Point(f)) and free(*f):
                SPOTS.append(("Hydrant", f[0], f[1], CURB, 0, 1, 1, 1))
            t += 48 if big else 42
    for (i, j), r in wires.items():
        ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
        r.done(KIT, (ax, ay))
        put(r.name, ax, ay)

    lamps = []
    for x, y, t, _ in stalls:
        x, y = x + math.cos(t) * 1.35, y + math.sin(t) * 1.35
        if all((x - a) ** 2 + (y - b) ** 2 > 36 ** 2 for a, b in lamps):
            lamps.append((x, y))
            SPOTS.append(("LotLight", x, y, CURB, math.degrees(t) + 90, 1, 1, 1))

    pumps = []
    for i, (x, y) in enumerate(M["gas"]):
        x, y, turn = CANOPIES.get(i, (x, y, 0))
        colors = min(((math.dist((x, y), q[:2]), q[3]) for q in BUSINESSES if q[3] in PUMPS and q[2] in ("gas", "shop")), default=(99, "Red"))
        color = colors[1] if colors[0] < 45 else "Red"
        pumps.append((x, y, color))
        SPOTS.append(("GasCanopy" + color, x, y, CURB if not pave.contains(Point(x, y)) else 0.0, math.degrees(turn or 0), 1, 1, 1))
        c, s = math.cos(turn or 0), math.sin(turn or 0)
        SOLID.extend((x + dx * c - 0.8, x + dx * c + 0.8, y + dx * s - 0.8, y + dx * s + 0.8, 0, 2) for dx in (-5, 0, 5))
    main = [(l, w) for l, w, k in roads if k in ("trunk", "prim")]
    placed = []

    def sign(name, g, gap=26):
        c = g.centroid
        l, w = min(main, key=lambda q: q[0].distance(c))
        if l.distance(g) > 85:
            return
        s = l.project(c)
        p, q = np.array(l.interpolate(s).coords[0]), np.array(l.interpolate(min(l.length, s + 1)).coords[0])
        d = (q - p) / max(np.hypot(*(q - p)), 1e-6)
        m = np.array([-d[1], d[0]])
        m = m if m.dot(np.array([c.x, c.y]) - p) > 0 else -m
        for along in (0, 14, -14, 24, -24):
            e = p + d * along + m * (w / 2 + 5.2)
            if free(*e, 2.0) and all(math.dist(e, v) > gap for v in placed):
                placed.append(e)
                a = math.degrees(math.atan2(d[1], d[0])) - 90
                for turn in (0, 180):  # lettering on both sides
                    SPOTS.append((name, e[0], e[1], CURB, a + turn, 1, 1, 1))
                return

    for x, y, color in pumps:
        sign("GasSign" + color, Point(x, y).buffer(4))
    for b in sorted(real, key=lambda b: b.paint is None):  # businesses with known colors first
        if (b.trade or b.kind in ("shop", "com", "retail", "parking")) and b.shape.area > (120 if b.paint else 260):
            color = b.paint[0][5:] if b.paint else SIGNS[int(b.shape.area) % 6]
            sign("Sign" + (color if color in SIGNS else "Navy"), b.shape)
    for k, dx, dy in (("courthouse", 24, 8), ("high_school", 0, -40), ("museum", 16, 8), ("hospital", 0, -50)):
        x, y = M["marks"][k]
        if free(x + dx, y + dy):
            SPOTS.append(("Flagpole", x + dx, y + dy, CURB, 0, 1, 1, 1))
    print(n, "power poles,", len(lamps), "lot lights,", len(placed), "road signs")


def park_cars(roads):
    for start, end in ((-166, -32), (-12, 118)):
        for i in range(int((end - start) / 3.4) - 1):
            if rnd.random() < 0.42:  # slanted stalls on the south side, nose to the curb
                x = start + (i + 0.5) * 3.4
                SPOTS.append((rnd.choice(CARS), x - 1.05, CURB_S + 2.9, 0, 180 - 23.5 + rnd.uniform(-2, 2), 1, 1, 1))
        for i in range(int((end - start) / 6.5) - 1):
            if rnd.random() < 0.4:
                SPOTS.append((rnd.choice(CARS), start + i * 6.5 + 3.25, CURB_N - 1.35, 0, 90 + rnd.uniform(-1.5, 1.5), 1, 1, 1))
    for x, y, a in ((-55, 2.2, -90), (38, 7.6, 90), (92, 2.4, -90), (-140, 7.4, 90), (138, -70, 180), (133, 120, 0)):
        SPOTS.append((rnd.choice(CARS), x, y, 0, a, 1, 1, 1))
