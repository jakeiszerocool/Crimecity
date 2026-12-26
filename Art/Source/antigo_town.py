"""The rest of Antigo, Wisconsin, built around the hand-made blocks in antigo.py.

Streets, building outlines, water, parks and woods come from antigo_map.json, which was traced from
OpenStreetMap (c) OpenStreetMap contributors, ODbL. OpenStreetMap has few of the town's houses, so the
missing ones are placed by rule along residential streets. They are not copies of real homes.
"""
import json
import math
import os
import random

import bpy
import mapbox_earcut
import numpy as np
from mathutils import Matrix
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box
from shapely.ops import unary_union
from shapely.prepared import prep
from shapely.strtree import STRtree

import antigo
import antigo_civic
import antigo_parks
import antigo_stores
import antigo_streets
import antigo_works
from antigo import CURB, CURB_N, CURB_S, EAST, SOLID, WEST, arch, profile, quad, window

CORE = box(WEST, -48, EAST, 58)
CHUNK = 420.0
LAWNS = {"courthouse": 78, "museum": 34}  # grass around landmarks, no houses
rnd = random.Random(1878)
SPOTS = []  # (mesh, x, y, z, yaw, scale x, y, z): the many repeated things


def materials(textured, plain, leafy):
    leafy("Leaves", "LeafBroad", (1.0, 1.0, 1.0))
    leafy("LeavesDark", "LeafBroad", (0.62, 0.78, 0.72))
    leafy("LeavesRed", "LeafBroad", (0.95, 0.20, 0.34))
    leafy("Needles", "LeafNeedle", (0.80, 0.92, 0.95))
    leafy("NeedlesPine", "LeafNeedle", (0.95, 0.98, 0.72))
    textured("Road", "Asphalt", 8.0, (1.0, 0.98, 0.95))
    textured("Lot", "AsphaltOld", 7.0, (0.98, 0.95, 0.92))
    textured("Gravel", "Gravel", 2.0)
    textured("Field", "GrassWild", 6.0, (0.92, 0.95, 0.70))
    textured("ForestFloor", "Soil", 5.0, (0.85, 0.80, 0.62))
    textured("Turf", "Grass", 5.0, (0.88, 1.0, 0.85))
    textured("Bark", "Bark", 1.2)
    textured("PoleWood", "Bark", 2.4, (0.95, 0.86, 0.76))
    plain("Wire", (0.02, 0.02, 0.022), 0.6)
    textured("RoofOrange", "PaintedMetal", 1.0, (0.62, 0.17, 0.05))
    textured("RoofDark", "Shingle", 2.0, (0.20, 0.20, 0.21))
    textured("SidingSage", "Siding", 1.0, (0.50, 0.56, 0.44))
    textured("SidingSky", "Siding", 1.0, (0.48, 0.60, 0.70))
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


def house(Part, name, siding, roof, floors, w, d, porch, along):
    """Front faces +Y, centered on the origin."""
    p = Part(name)
    a, b, y0, y1 = -w / 2, w / 2, -d / 2, d / 2
    eave = 0.5 + 2.75 * floors
    p.box(a - 0.03, b + 0.03, y0 - 0.03, y1 + 0.03, 0, 0.5, "Concrete")
    p.box(a, b, y0, y1, 0.5, eave, siding)
    rise = (w if along == "y" else d) * (0.42 if floors == 1.5 or floors == 2 else 0.27)
    gable(p, a, b, y0, y1, eave, rise, roof, siding, along)
    for fl in range(int(floors)):
        z = 1.35 + fl * 2.75
        for u in (-0.3, 0.3) if fl == 0 else (-0.28, 0.28):
            pane(p, u * w, z, 1.15, 1.35, y1)
            pane(p, u * w, z, 0.95, 1.2, y0 - 0.07)
        side_windows(p, a, b, (-d * 0.28, d * 0.22), z, 1.0, 1.3)
    if along == "y":
        pane(p, 0, eave + 0.45, 1.1, 1.15, y1)
    p.box(-0.55, 0.55, y1, y1 + 0.05, 0.5, 2.7, "PaintWhite")
    p.box(-0.45, 0.45, y1, y1 + 0.08, 0.5, 2.6, "PaintMaroon" if name[-1] in "AD" else "PaintNavy" if name[-1] in "BF" else "Wood")
    if porch:
        x0, x1 = (a, b) if porch == "wide" else (-1.6, 1.6)
        p.box(x0, x1, y1, y1 + 2.1, 0.2, 0.5, "Wood")
        for x in np.linspace(x0 + 0.1, x1 - 0.1, 4 if porch == "wide" else 2):
            p.box(x - 0.07, x + 0.07, y1 + 1.93, y1 + 2.07, 0.5, 2.85, "PaintWhite")
        quad(p, [(x0 - 0.2, y1, 3.45), (x0 - 0.2, y1 + 2.35, 2.85), (x1 + 0.2, y1 + 2.35, 2.85), (x1 + 0.2, y1, 3.45)], roof, 0.1)
        p.box(-0.7, 0.7, y1 + 2.1, y1 + 2.5, 0, 0.25, "Concrete")
    else:
        p.box(-0.8, 0.8, y1, y1 + 0.9, 0, 0.42, "Concrete")
    if name[-1] in "ACEG":
        p.box(w * 0.2, w * 0.2 + 0.6, -0.4, 0.2, eave, eave + rise + 0.7, "BrickRed")
    p.done()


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
        t.faces.new([t.verts.new(q) for q in (r if r is rings[0] else r[::-1])])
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
    styles = (("A", "SidingWhite", "RoofDark", 1.5, 8.2, 10.5, "wide", "y"), ("B", "SidingCream", "ShingleBrown", 1, 12.5, 8.2, None, "x"), ("C", "SidingGrey", "RoofDark", 2, 8.0, 9.5, "wide", "y"),
              ("D", "SidingSage", "ShingleGrey", 1.5, 8.6, 10.0, "small", "y"), ("E", "SidingWhite", "ShingleGrey", 2, 9.5, 8.6, "small", "x"), ("F", "SidingSky", "RoofDark", 1, 11.8, 8.4, "small", "x"),
              ("G", "BrickRed", "RoofDark", 1, 13.0, 8.6, None, "x"), ("H", "SidingTan", "ShingleBrown", 1.5, 8.0, 11.0, "wide", "y"))
    for n, siding, roof, floors, w, d, porch, along in styles:
        house(Part, "House" + n, siding, roof, floors, w, d, porch, along)
    for n, siding, roof in (("A", "SidingWhite", "RoofDark"), ("B", "SidingGrey", "ShingleBrown")):
        p = Part("Garage" + n)
        p.box(-3, 3, -3.4, 3.4, 0, 2.6, siding)
        gable(p, -3, 3, -3.4, 3.4, 2.6, 1.3, roof, siding, "y", 0.25)
        p.box(-2.3, 2.3, 3.4, 3.44, 0, 2.2, "PaintWhite")
        for z in (0.55, 1.1, 1.65):
            p.box(-2.3, 2.3, 3.44, 3.45, z, z + 0.03, "Shade")
        p.done()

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


SIGNS = (("Cafe", "COFFEE & PIE", "PaintNavy"), ("Food", "SUPPER CLUB", "PaintMaroon"), ("Tires", "TIRES", "PaintRed"), ("Bank", "COUNTY BANK", "PaintGreen"), ("Pizza", "PIZZA & SUBS", "PaintRed"), ("Tools", "HARDWARE", "PaintBlue"), ("Auto", "AUTO PARTS", "PaintBlack"))
GAS = "NORTH STAR"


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
        p.done()
    p = Part("HighwayLight")
    p.tube((0, 0, 0), (0, 0, 9.2), 0.12, "MetalSteel", 0.08, 9)
    p.tube((0, 0, 9.1), (2.4, 0, 9.7), 0.05, "MetalSteel", sides=6)
    p.box(2.2, 3.0, -0.16, 0.16, 9.62, 9.78, "MetalSteel")
    p.done()
    p = Part("LotLight")
    p.tube((0, 0, 0), (0, 0, 0.8), 0.3, "Concrete", sides=14)
    p.tube((0, 0, 0.8), (0, 0, 9), 0.09, "MetalDark", 0.07, 8)
    for s in (-1, 1):
        p.box(*sorted((s * 0.1, s * 0.85)), -0.18, 0.18, 8.9, 9.02, "MetalDark")
    p.done()
    p = Part("GasCanopy")
    p.box(-8, 8, -4.5, 4.5, 4.7, 5.7, "PaintWhite")
    p.box(-8.04, 8.04, -4.54, 4.54, 4.9, 5.25, "PaintRed")
    p.box(-7.9, 7.9, -4.4, 4.4, 4.66, 4.7, "MetalWhite")
    p.text(GAS, 0, 4.56, 5.48, 0.42, "PaintNavy", 0.03)
    for x in (-5, 5):
        p.box(x - 0.18, x + 0.18, -0.18, 0.18, 0, 4.7, "MetalWhite")
    for x in (-5, 0, 5):
        p.box(x - 1.5, x + 1.5, -0.6, 0.6, 0, 0.16, "Concrete")
        p.box(x + 0.4, x + 1.1, -0.3, 0.3, 0.16, 1.95, "MetalWhite")
        p.box(x + 0.45, x + 1.05, -0.32, 0.32, 1.2, 1.75, "PaintBlack")
        p.box(x + 0.4, x + 1.1, -0.31, 0.31, 1.8, 1.98, "PaintRed")
        for s in (-1, 1):
            p.tube((x + s * 1.75, 0, 0), (x + s * 1.75, 0, 1.0), 0.08, "PaintGold", sides=10)
    p.done()
    p = Part("GasSign")
    for x in (-0.9, 0.9):
        p.tube((x, 0, 0), (x, 0, 7.4), 0.1, "MetalWhite", sides=9)
    p.box(-1.5, 1.5, -0.16, 0.16, 5.7, 7.5, "PaintRed")
    p.text("NORTH", 0, 0.17, 6.95, 0.62, "PaintWhite", 0.02)
    p.text("STAR", 0, 0.17, 6.25, 0.62, "PaintWhite", 0.02)
    p.box(-1.5, 1.5, -0.14, 0.14, 4.1, 5.6, "PaintBlack")
    p.text("2.89", 0, 0.15, 5.15, 0.6, "PaintGold", 0.02)
    p.text("3.45", 0, 0.15, 4.5, 0.6, "PaintGold", 0.02)
    p.done()
    for name, words, paint in SIGNS:
        p = Part("Sign" + name)
        for x in (-1.2, 1.2):
            p.tube((x, 0, 0), (x, 0, 5.0), 0.1, "MetalDark", sides=9)
        p.box(-2.3, 2.3, -0.2, 0.2, 4.2, 6.2, "PaintWhite")
        p.box(-2.2, 2.2, -0.215, 0.215, 4.3, 6.1, paint)
        rows = words.split(" ", 1) if len(words) > 9 else [words]
        for i, row in enumerate(rows):
            p.text(row, 0, 0.225, 5.2 + (0.42 if i == 0 else -0.42) * (len(rows) > 1), min(0.95, 5.4 / len(row)) if len(rows) == 1 else min(0.72, 5.4 / len(row)), "PaintWhite", 0.015)
        p.done()
    for i, words in enumerate(STORES):
        p = Part(f"StoreName{i}")
        p.text(words, 0, 0.02, 0, min(2.0, 25 / len(words)), "PaintWhite", 0.12)
        p.done()
    for kind, names, size in (("Shop", [w for w, _ in SHOPS], 0.66), ("Works", WORKS, 0.95)):
        for i, words in enumerate(names):
            p = Part(f"{kind}Name{i}")
            p.text(words, 0, 0.02, 0, min(size, (13 if kind == "Shop" else 17) / len(words)), "PaintWhite" if kind == "Shop" else "PaintNavy", 0.03)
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
    p.box(-a - 0.15, a + 0.15, -b - 0.15, b + 0.15, 8.6, 9.0, "PaintGreen")
    p.box(-a, a, b, b + 0.1, 6.4, 7.6, "PaintGreen")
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
        p.box(x - 1.6, x + 1.6, b + 3, b + 7, 0, 0.9, ("Wood", "PaintGreen")[i % 2])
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


def road_width(r):
    line = LineString(r["p"])
    c = line.centroid
    if r["k"] == "trunk":
        return 15.0
    if r["k"] == "prim":
        return 15.0
    if abs(c.x) < 430 and abs(c.y - 5) < 9 and abs(r["p"][0][1] - r["p"][-1][1]) < 12 and r["w"] > 9:
        return CURB_N - CURB_S  # 5th Avenue downtown
    return 5.0 if r["w"] < 7 else min(11.0, max(8.2, r["w"]))


def town(Part, KIT, MATS, put):
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "antigo_map.json")) as f:
        M = json.load(f)
    repeated(Part, KIT, MATS)
    antigo_streets.things(Part)
    landmarks(Part)
    roads = [(LineString(r["p"]), road_width(r), r["k"]) for r in M["roads"] if len(r["p"]) > 1]
    pave = unary_union([l.buffer(w / 2, quad_segs=5) for l, w, _ in roads]).buffer(2.5, quad_segs=4).buffer(-2.5, quad_segs=4)
    land = {}
    for a in M["land"]:
        g = Polygon(a["p"], a["h"]).buffer(0)
        land.setdefault(a["k"], []).append(g)
    land = {k: unary_union(v) for k, v in land.items()}
    prints = [(Polygon(b["p"]).buffer(0), b["k"]) for b in M["buildings"]]
    middle = box(EDGE_W, -48, EDGE_E, 58)
    prints = [(tidy(g), k) for g, k in prints if g.geom_type == "Polygon"]
    prints = [(g, k) for g, k in prints if g.geom_type == "Polygon" and g.area > 14 and g.intersection(middle).area < 0.25 * g.area]
    limits = box(*M["edges"])  # Western Ave, Forrest Ave, Eastview Dr and the farm store on US 45, plus a little
    stalls = parking(land, prints, pave)

    houses = fill_homes(M, roads, prints, pave, land)
    sx, sy = M["marks"]["courthouse"]  # the walk up to the courthouse steps
    DRIVES["Concrete"] += [strip((sx + 14, sy), (sx + 75, sy), 2.2), strip((sx + 40, sy), (sx + 75, sy + 34), 1.8), strip((sx + 40, sy), (sx + 75, sy - 34), 1.8)]
    DRIVES["Lot"] += [box(x - 15, y - 12, x + 15, y + 12) for x, y in M["gas"]]
    for k, g in antigo_civic.walks() + antigo_works.walks() + antigo_parks.walks():
        DRIVES[k].append(g)
    drives = {k: simple(unary_union(v).difference(pave).difference(CORE)) for k, v in DRIVES.items()}
    walks = []
    central = box(-1000, -900, 1250, 1050)
    town_land = prep(limits.difference(unary_union([land[k] for k in ("farm", "forest", "water") if k in land])))
    for l, w, k in roads:
        if w >= 8 and k != "prim" and central.contains(l.centroid) and town_land.contains(l.centroid.buffer(0.5)):
            walks.append(l.buffer(w / 2 + 3.9, cap_style="flat").difference(l.buffer(w / 2 + 2.4, cap_style="flat")))
    water = land.get("water", MultiPolygon())
    walks = simple(unary_union(walks).difference(pave.buffer(0.3)).difference(water).difference(CORE))
    curbs = simple(pave.buffer(0.18, quad_segs=3).difference(pave).difference(CORE).difference(water))

    gutter = simple(pave.difference(pave.buffer(-0.45)).intersection(central).difference(CORE.buffer(1)).difference(water))
    country = unary_union([l.buffer(w / 2 + 1.3, cap_style="flat") for l, w, k in roads if w >= 8 and not central.contains(l.centroid)] or [Polygon()])
    shoulder = simple(country.difference(pave.buffer(0.18)).difference(water).difference(CORE))
    for k in drives:
        drives[k] = simple(drives[k].difference(walks).difference(water))
    look = {"farm": "Field", "yard": "Gravel", "forest": "ForestFloor", "pitch": "Turf", "lot": "Lot", "shop": "Lot", "works": "Gravel"}
    taken = unary_union([pave.buffer(0.18), walks, CORE, water])
    nx, ny = int((limits.bounds[2] - limits.bounds[0]) // CHUNK) + 1, int((limits.bounds[3] - limits.bounds[1]) // CHUNK) + 1
    layers = {k: (g.buffer(1.6).buffer(-0.4) if k in ("lot", "shop", "works") else g).simplify(0.4) for k, g in land.items()}
    # Outside downtown, only the ground around a building is paved. The rest of the lot is grass.
    downtown = box(-420, -330, 420, 330)
    for k, reach in (("shop", 17), ("works", 15)):
        yards = unary_union([g.buffer(reach, join_style="mitre") for g, _ in prints if g.area > 90 and layers[k].intersects(g)])
        layers[k] = layers[k].intersection(unary_union([yards, downtown]).buffer(7, join_style="mitre").buffer(-7, join_style="mitre")).buffer(0)
    lawn = unary_union([Point(M["marks"][k]).buffer(r) for k, r in LAWNS.items()])
    for k in ("shop", "works"):
        layers[k] = layers[k].difference(lawn)
    corner_spots = []
    antigo_streets.plan(roads, pave, prints, central, limits, corner_spots)
    order = [k for k in ("pitch", "lot", "shop", "works", "yard", "forest", "farm") if k in layers]
    count = 0
    for i in range(nx):
        for j in range(ny):
            ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
            cell = box(ax, ay, ax + CHUNK, ay + CHUNK).intersection(limits)
            if cell.is_empty:
                continue
            r = Raw(f"Ground_{i}_{j}", MATS)
            local = pave.intersection(cell).difference(CORE)
            r.flat(simple(local.difference(water).difference(gutter)), 0.0, "Road")
            r.flat(simple(gutter.intersection(cell), 0.02), 0.0, "Concrete")
            deck = simple(local.intersection(water.buffer(1)))  # bridges
            r.flat(deck, 0.0, "Road")
            free = cell.difference(taken)
            for k, g in (("Gravel", shoulder), *drives.items()):
                g = g.intersection(free)
                if not g.is_empty:
                    r.flat(simple(g), CURB, k)
                    free = free.difference(g)
            for k in order:
                g = layers[k].intersection(free)
                if g.is_empty:
                    continue
                r.flat(simple(g), CURB, look[k])
                free = free.difference(g)
            r.flat(simple(free), CURB, "Grass")
            r.flat(simple(walks.intersection(cell)), CURB + 0.01, "Concrete")
            r.flat(simple(curbs.intersection(cell), 0.02), CURB + 0.01, "Concrete")
            wet = water.intersection(cell).difference(CORE)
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

    big = place_buildings(prints, land, roads, M, KIT, MATS, put, limits)
    plant(land, roads, prints, houses, pave, walks, limits, M)
    clutter(M, roads, prints, pave, stalls, central, limits, KIT, MATS, put)
    park_cars(roads)
    for x, y, t, busy in stalls:
        if rnd.random() < busy:
            SPOTS.append((rnd.choice(CARS), x, y, CURB, math.degrees(t) + rnd.choice((0, 180)) + rnd.uniform(-2, 2), 1, 1, 1))
    for name, (x, y), yaw in (("WaterTower", M["marks"]["water_tower"], 20),):
        put(name, x, y, CURB, yaw)
    posts = STRtree([Point(q[1], q[2]) for q in corner_spots])  # signs and lights win over a hydrant or tree in the same place
    SPOTS[:] = [q for q in SPOTS if not (q[0].startswith(("Hydrant", "Tree", "Pine", "RedPine", "Shrub")) and len(posts.query(Point(q[1], q[2]), "dwithin", 0.9)))]
    SPOTS.extend(corner_spots)
    print(big, "larger buildings,", len(houses), "houses,", len(SPOTS), "repeated things")


EDGE_W, EDGE_E = -181.0, 147.0


def parking(land, prints, pave):
    """Stalls in the bigger mapped parking lots: (x, y, angle along the row, how busy)."""
    out = []
    blocked = prep(unary_union([g.buffer(2.5) for g, _ in prints] + [pave.buffer(0.6), CORE]))
    shops = unary_union([g for g, k in prints if g.area > 1800 and k in ("shop", "com", "retail", "parking")])
    for g in getattr(land.get("lot"), "geoms", []):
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
                    out.append((c[0], c[1], t, 0.34 if not shops.is_empty and shops.distance(Point(c)) < 70 else 0.14))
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
        main = k in ("trunk", "prim") or w > 10.4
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


def place_buildings(prints, land, roads, M, KIT, MATS, put, limits):
    lines = [l for l, _, _ in roads]
    tree = STRtree(lines)
    chunks, n = {}, 0
    special = {"courthouse": ("Courthouse", -90), "museum": ("Museum", -90), "farm_store": ("FarmStore", 83)}
    lots = [q for q in getattr(land.get("lot"), "geoms", []) if q.area > 900]
    done = set()
    for g, kind in prints:
        c = g.centroid
        _, _, toward = nearest_road(c, lines, tree)
        hit = next((k for k in special if Point(M["marks"][k]).distance(g) < 14), None)
        if hit:
            if hit not in done:
                done.add(hit)
                x, y = M["marks"][hit]
                put(special[hit][0], x, y, CURB, special[hit][1])
                if hit != "farm_store":  # that one collides with its real shape
                    SOLID.append((x - 12, x + 12, y - 12, y + 12, 0, 13))
            continue
        rect = np.array(g.minimum_rotated_rectangle.exterior.coords)[:4]
        e = [math.dist(rect[0], rect[1]), math.dist(rect[1], rect[2])]
        homey = kind in ("res", "bare", "farm", "yard", "grass") and g.area < 330
        if homey:  # a real house or garage outline: use a matching model
            angle = math.degrees(math.atan2(*(rect[1] - rect[0])[::-1]))
            turns = [angle + 90 * q for q in range(4)]
            yaw = min(turns, key=lambda t: abs((t - toward + 180) % 360 - 180)) - 90
            across = e[0] if abs(math.cos(math.radians(yaw - angle))) > 0.7 else e[1]
            deep = e[1] if across == e[0] else e[0]
            if g.area < 58:
                SPOTS.append((rnd.choice(("GarageA", "GarageB")), c.x, c.y, CURB, yaw, min(1.4, max(0.6, across / 6)), min(1.4, max(0.6, deep / 6.8)), 1))
            else:
                name, w, d = rnd.choice((("HouseB", 12.5, 8.2), ("HouseF", 11.8, 8.4), ("HouseG", 13.0, 8.6)) if across > deep * 1.15 else (("HouseA", 8.2, 10.5), ("HouseD", 8.6, 10.0), ("HouseH", 8.0, 11.0), ("HouseC", 8.0, 9.5)))
                SPOTS.append((name, c.x, c.y, CURB, yaw, min(1.7, max(0.7, across / w)), min(1.7, max(0.7, deep / d)), 1))
            continue
        n += 1
        i, j = int((c.x - limits.bounds[0]) // CHUNK), int((c.y - limits.bounds[1]) // CHUNK)
        r = chunks.setdefault((i, j), Raw(f"Blocks_{i}_{j}", MATS))
        if g.area > 1800 and kind in ("shop", "com", "retail", "parking") and lots:  # big stores face their parking lot
            q = min(lots, key=lambda v: v.distance(g)).centroid
            toward, kind = math.degrees(math.atan2(q.y - c.y, q.x - c.x)), "bigbox"
        if antigo_works.claims(g) or antigo_stores.claims(g) or antigo_parks.claims(g) or antigo_civic.replaces(g):
            kept = len(SPOTS)
            extrude(Raw("Unused", MATS), g, kind, toward)  # keeps the random numbers, and so the rest of town, the same
            del SPOTS[kept:]
            continue
        extrude(r, g, kind, toward)
        a = g.bounds
        SOLID.append((a[0], a[2], a[1], a[3], 0, 5)) if g.area > 0.8 * (a[2] - a[0]) * (a[3] - a[1]) else None
        if kind == "church":
            q = min(np.array(g.exterior.coords), key=lambda v: Point(v).distance(lines[tree.nearest(Point(v))]))
            m = np.array([c.x, c.y])
            q = m + (q - m) * 0.7
            SPOTS.append(("Steeple", q[0], q[1], CURB + 5, toward, 1, 1, 1))
    for (i, j), r in chunks.items():
        if not r.f:  # everything in this square is hand-built
            continue
        ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
        r.done(KIT, (ax, ay))
        put(r.name, ax, ay, CURB)
    return n


STORES = ("VALUE BARN", "NORTH FORK FOODS", "BUILDER'S YARD", "THE OUTFITTER", "DISCOUNT DEN")


# Made-up small businesses, as (sign, kind). The kind sets the front.
SHOPS = (("THE LUCKY PERCH", "bar"), ("BUBBLES LAUNDROMAT", "shop"), ("CLEAR CUT BARBERS", "shop"), ("DOT'S DINER", "diner"), ("ROY'S AUTO REPAIR", "garage"), ("MINNOW BUCKET BAIT", "shop"),
         ("SECOND SPIN THRIFT", "shop"), ("COZY PAWS VET", "office"), ("PINE LAKE DENTAL", "office"), ("TWO MOOSE TAVERN", "bar"), ("SWEET ROLL BAKERY", "shop"), ("QUICK LUBE & BRAKE", "garage"),
         ("THE FRYING PAN", "diner"), ("BUTTONS & YARN", "shop"), ("STEADY HAND TATTOO", "shop"), ("GOOD CENTS PAWN", "shop"), ("LAKELAND INSURANCE", "office"), ("BLOOM ROOM FLOWERS", "shop"),
         ("DENT DOCTOR BODY SHOP", "garage"), ("THE LAST CAST", "bar"), ("PAPER MOON BOOKS", "shop"), ("SPOKE & CHAIN BIKES", "shop"), ("GOLDEN WOK", "diner"), ("CURL UP & DYE", "shop"),
         ("NORTHERN TAX HELP", "office"), ("BIG STACK BURGERS", "diner"), ("TREADWELL TIRE", "garage"), ("SNOWSHOE CLEANERS", "shop"), ("SCOOPS ICE CREAM", "diner"), ("LOON LAKE REALTY", "office"))
WORKS = ("KETTLE WELDING", "NORTH END STORAGE", "CEDAR POST FENCE", "SLEDGE CONCRETE", "ACORN ELECTRIC", "PIKE PLUMBING", "TALL PINE TREE CO.", "GRANITE SUPPLY", "FROSTLINE HEATING", "BOBCAT RENTALS")


def pitched(r, g, h, roof, wall, slope):
    """A gable roof over a roughly square-cornered building. Its ridge runs the long way."""
    q = np.array(g.minimum_rotated_rectangle.exterior.coords)[:4]
    if Polygon(q).exterior.is_ccw is False:
        q = q[::-1]
    if math.dist(q[0], q[1]) < math.dist(q[1], q[2]):
        q = np.roll(q, -1, axis=0)
    along, over = q[1] - q[0], q[3] - q[0]
    L, W = np.hypot(*along), np.hypot(*over)
    along, over, rise, tile = along / L, over / W, W / 2 * slope, r.MATS[roof][1]
    at = lambda s, t, z: (*(q[0] + along * s + over * t), z)
    e, run = 0.5, math.hypot(W / 2 + 0.5, rise)
    low, top = h - e * slope + 0.06, h + rise + 0.06
    uv = [(0, 0), ((L + 2 * e) / tile, 0), ((L + 2 * e) / tile, run / tile), (0, run / tile)]
    for pts in ([at(-e, -e, low), at(L + e, -e, low), at(L + e, W / 2, top), at(-e, W / 2, top)], [at(L + e, W + e, low), at(-e, W + e, low), at(-e, W / 2, top), at(L + e, W / 2, top)]):
        r.face(pts, uv, roof)
        r.face([(x, y, z - 0.14) for x, y, z in pts[::-1]], uv[::-1], "PaintWhite")
        for a, b in zip(pts, pts[1:] + pts[:1]):
            r.face([(*a[:2], a[2] - 0.14), (*b[:2], b[2] - 0.14), b, a], [(0, 0)] * 4, "PaintWhite")
    t = r.MATS[wall][1]
    for s, a, b in ((0, W, 0), (L, 0, W)):
        r.face([at(s, a, h - 0.05), at(s, b, h - 0.05), at(s, W / 2, h + rise)], [(0, h / t), (W / t, h / t), (W / 2 / t, (h + rise) / t)], wall)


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


def extrude(r, g, kind, toward):
    """Walls, flat roof, windows and doors for one mapped building."""
    g = g.simplify(0.5)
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
        h, wall, floors = rnd.choice((5.5, 6.5, 8)), rnd.choice(("MetalWhite", "MetalSteel", "SidingTan", "SidingGrey", "SidingWhite")), 1
    elif shop:
        floors = 2 if rnd.random() < 0.4 and big < 900 else 1
        h, wall = 4.6 + 3.4 * (floors - 1), rnd.choice(("BrickRed", "BrickBrown", "PaleTan", "PaleCream", "StuccoCream", "StoneTan", "PaleTaupe", "SidingCream"))
    else:
        floors = 2 if big > 700 else 1
        h, wall = 3.8 * floors + 0.8, rnd.choice(("BrickRed", "BrickBrown", "PaleTan", "PaleTaupe", "StuccoLime"))
    q = [tuple(v) for v in np.array(g.exterior.coords)[:-1]]
    if not g.exterior.is_ccw:
        q = q[::-1]
    r.flat(g, h - 0.45, "Lot" if not works else "MetalSteel")
    trim = rnd.choice(("Concrete", "PaintWhite", "PaintBrown", "MetalDark"))
    band = rnd.choice(("PaintNavy", "PaintGreen", "PaintMaroon", "PaintBrown", "PaintBlue", "PaintRed"))
    own = random.Random(int(g.centroid.x * 7 + g.centroid.y * 13))  # small details have their own dice, so changing them leaves the town alone
    square = g.area > 0.93 * g.minimum_rotated_rectangle.area
    flats = kind == "res"
    if works and square and big < 1700 and own.random() < 0.8:
        pitched(r, g, h, own.choice(("MetalSteel", "MetalSteel", "MetalGreen", "MetalRed", "MetalWhite")), wall, 0.2)
    elif flats and square and own.random() < 0.8:
        pitched(r, g, h, "RoofDark", "SidingCream" if wall == "StuccoLime" else wall, 0.4)
    else:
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
            r.wall(at(s - w / 2 - 0.09), at(s + w / 2 + 0.09), z0 - 0.09, z1 + 0.09, frame, 0.03)
            r.wall(at(s - w / 2), at(s + w / 2), z0, z1, mat, 0.05)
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

        def shop_front(lo, hi, sign, trade):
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
            r.wall(at(lo + 0.2), at(hi - 0.2), 3.0, 3.85, paint, 0.08)
            if a == best and wide > 7:
                name((lo + hi) / 2, f"ShopName{sign}", 3.42)
            if trade == "diner":  # steel trim and a shingled brow
                r.wall(at(lo), at(hi), 0.05, 0.5, "MetalSteel", 0.06)
                r.block(at(lo), at(hi), 0, 1.3, 3.9, 4.6 if floors > 1 else h + 0.7, "RoofDark", low=4.05)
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
                n = (d[1], -d[0])
                SPOTS.append((f"StoreName{int(abs(at(m)[0])) % len(STORES)}", at(m)[0] + n[0] * 0.57, at(m)[1] + n[1] * 0.57, CURB + h - 0.8, face - 90, 1, 1, 1))
                r.wall(at(m + 9), at(m - 9), h - 0.5, h + 1.8, "StoneTan", 0.0)
                r.wall(at(m - 7), at(m + 7), h - 2.4, h + 0.8, band, 0.56)
                for i in range(6):
                    s = m + (i - 2.5) * 2.4
                    r.wall(at(s - 1.1), at(s + 1.1), 0.05, 3.1, "PaneDark", 0.56)
            elif L > 24:
                for i in range(int(L // 26)):
                    opening(L * (i + 0.5) / int(L // 26), 3.4, 0.1, 3.8, "MetalSteel", "MetalDark")
            continue

        def name(s, sign, z):
            SPOTS.append((sign, at(s)[0] + d[1] * 0.09, at(s)[1] - d[0] * 0.09, CURB + z, face - 90, 1, 1, 1))

        if works and a == best and L > 9:
            name(L / 2, f"WorksName{own.randrange(len(WORKS))}", h - 0.95)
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
                for u, (sign, trade) in enumerate(own.sample(list(enumerate(t for _, t in SHOPS)), units)):
                    shop_front(u * L / units, (u + 1) * L / units, sign, trade)
                continue
            z = 1.0 + fl * (3.5 if shop else 3.8)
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


DRIVES = {"Lot": [], "Gravel": [], "Concrete": []}


def strip(a, b, wide):
    return LineString([tuple(a), tuple(b)]).buffer(wide / 2, cap_style="flat")


def fill_homes(M, roads, prints, pave, land):
    """Puts a house on each empty lot along residential streets."""
    H = M["homes"]
    ox, oy = H["origin"]
    c, s, K = math.cos(H["angle"]), math.sin(H["angle"]), H["scale"]
    rows = H["rows"]

    def zone(x, y):
        dx, dy = x, -(y - 4.9)
        px, py = (dx * c - dy * s) / K + ox, (dx * s + dy * c) / K + oy
        i, j = int(py * K / H["cell"]), int(px * K / H["cell"])
        return int(rows[i][j]) if 0 <= i < len(rows) and 0 <= j < len(rows[0]) else 0

    keep_off = [g.buffer(4.5) for g, _ in prints] + [CORE] + [Point(M["marks"][k]).buffer(r) for k, r in LAWNS.items()]
    keep_off += [g for k in ("water", "forest", "pitch", "works", "shop", "lot", "farm") if k in land for g in getattr(land[k], "geoms", [land[k]])]
    tree = STRtree(keep_off)
    pave_p = prep(pave.buffer(3.0))
    taken, cells = [], {}

    def clear(g):
        if pave_p.intersects(g) or any(keep_off[i].intersects(g) for i in tree.query(g)):
            return False
        i, j = int(g.centroid.x // 30), int(g.centroid.y // 30)
        near = [q for a in (-1, 0, 1) for b in (-1, 0, 1) for q in cells.get((i + a, j + b), ())]
        return not any(q.intersects(g) for q in near)

    def claim(g):
        cells.setdefault((int(g.centroid.x // 30), int(g.centroid.y // 30)), []).append(g)

    sizes = {"HouseA": (8.2, 10.5), "HouseB": (12.5, 8.2), "HouseC": (8.0, 9.5), "HouseD": (8.6, 10.0), "HouseE": (9.5, 8.6), "HouseF": (11.8, 8.4), "HouseG": (13.0, 8.6), "HouseH": (8.0, 11.0)}
    for l, w, k in sorted(roads, key=lambda q: -q[0].length):
        if w < 8 or k == "prim":
            continue
        for side in (1, -1):
            t = 9 + rnd.random() * 6
            while t < l.length - 7:
                p, q = np.array(l.interpolate(t).coords[0]), np.array(l.interpolate(min(l.length, t + 1)).coords[0])
                d = q - p
                if np.hypot(*d) < 0.1:
                    break
                d /= np.hypot(*d)
                n = np.array([-d[1], d[0]]) * side
                old = abs(p[0]) < 900 and abs(p[1]) < 800
                name = rnd.choices(list(sizes), (5, 1, 4, 3, 3, 1, 1, 4) if old else (1, 5, 1, 1, 1, 5, 4, 1))[0]
                hw, hd = sizes[name]
                o = p + n * (w / 2 + 8.5 + hd / 2 + rnd.uniform(-0.8, 1.6))
                yaw = math.degrees(math.atan2(-n[1], -n[0])) - 90
                z = zone(*o)
                if z == 2 or (z == 1 and rnd.random() < 0.3 and abs(o[0]) < 900 and abs(o[1]) < 1500):
                    m = [o + d * a * (hw / 2 + 1.6) + n * b * (hd / 2 + 1.2) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                    g = Polygon(m)
                    if clear(g) and rnd.random() < 0.94:
                        claim(g)
                        taken.append((o[0], o[1], yaw, hd, hw))
                        SPOTS.append((name, o[0], o[1], CURB, yaw, 1, 1, 1))
                        edge = lambda q: q - n * ((q - p).dot(n) - w / 2 + 0.3)  # straight out to the street
                        DRIVES["Concrete"].append(strip(o - n * hd / 2, edge(o), 1.15))
                        for side_ in (-1, 1):  # bushes along the front
                            for q_ in range(rnd.choice((0, 1, 2, 3))):
                                b_ = o - n * (hd / 2 + 0.9 + (2.1 if name[-1] in "ACH" else 0)) + d * side_ * (1.5 + q_ * 1.15)
                                z_ = rnd.uniform(0.7, 1.35)
                                SPOTS.append(("Shrub", b_[0], b_[1], CURB, rnd.uniform(0, 360), z_, z_, z_))
                        if rnd.random() < 0.4:
                            b_ = edge(o + d * 2.2) + n * 0.9
                            SPOTS.append(("Mailbox", b_[0], b_[1], CURB, yaw, 1, 1, 1))
                        drive = rnd.choice((-1, 1))
                        e = o + d * drive * (hw / 2 + 4.4) + n * (hd / 2 + 5)
                        f = Polygon([e + d * a * 3.4 + n * b * 3.8 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                        if rnd.random() < 0.62 and clear(f) and zone(*e):
                            claim(f)
                            SPOTS.append((rnd.choice(("GarageA", "GarageB")), e[0], e[1], CURB, yaw, 1, 1, 1))
                            DRIVES[rnd.choice(("Lot", "Lot", "Concrete", "Gravel"))].append(strip(e - n * 3.4, edge(e), 3.6))
                            if rnd.random() < 0.5:
                                b_ = e - n * 3.0 + d * drive * 3.5
                                SPOTS.append(("TrashCart", b_[0], b_[1], CURB, yaw, 1, 1, 1))
                            if rnd.random() < 0.55:
                                v = e - n * (hd / 2 + 6)
                                SPOTS.append((rnd.choice(CARS), v[0], v[1], CURB, yaw + rnd.choice((0, 180)), 1, 1, 1))
                        t += hw + rnd.uniform(6.0, 10.5)
                        continue
                t += 4
    return taken


def plant(land, roads, prints, houses, pave, walks, limits, M):
    solid = [g.buffer(3) for g, _ in prints] + [Point(x, y).buffer(max(a, b) * 0.62) for x, y, _, a, b in houses] + [CORE]
    tree = STRtree(solid)
    pp, wp = prep(pave.buffer(1.2)), prep(land.get("water", MultiPolygon()).buffer(1.5))
    lots = prep(unary_union([land[k] for k in ("lot", "pitch") if k in land] + [land["shop"].intersection(box(-430, -340, 430, 340))]))
    near_road = prep(pave.buffer(110))

    def add(x, y, spruce, lo=0.7, hi=1.25, old=0.3):
        q = Point(x, y)
        if pp.contains(q) or wp.contains(q) or lots.contains(q) or any(solid[i].contains(q) for i in tree.query(q)):
            return
        z = rnd.uniform(lo, hi)
        kind = ("Pine" if rnd.random() < 0.6 else "RedPine") if rnd.random() < spruce else "TreeOld" if rnd.random() < old else "TreeRed" if rnd.random() < 0.07 else "Tree"
        SPOTS.append((kind, x, y, CURB, rnd.uniform(0, 360), z, z, z * rnd.uniform(0.9, 1.15)))

    for g in getattr(land["forest"], "geoms", [land["forest"]]):
        a, b, c, d = g.bounds
        inside = prep(g)
        for _ in range(int((c - a) * (d - b) / 190)):
            x, y = rnd.uniform(a, c), rnd.uniform(b, d)
            if inside.contains(Point(x, y)) and (near_road.contains(Point(x, y)) or rnd.random() < 0.4):  # thinner where nobody goes
                add(x, y, 0.42, 0.8, 1.5)
    open_ground = unary_union([land[k] for k in ("shop", "works") if k in land])  # loose clumps on business land
    a, b, c, d = open_ground.bounds
    inside, paved = prep(open_ground), prep(unary_union([g.buffer(19) for g, _ in prints]))
    for _ in range(int((c - a) * (d - b) / 5200)):
        x, y = rnd.uniform(a, c), rnd.uniform(b, d)
        if inside.contains(Point(x, y)) and not paved.contains(Point(x, y)) and not (abs(x) < 430 and abs(y) < 340):
            for _ in range(rnd.randint(1, 6)):
                add(x + rnd.gauss(0, 9), y + rnd.gauss(0, 9), 0.5, 0.6, 1.2)
    for x, y, yaw, hd, hw in houses:
        t = math.radians(yaw + 90)
        f, s = np.array([math.cos(t), math.sin(t)]), np.array([-math.sin(t), math.cos(t)])
        if rnd.random() < 0.55:
            q = np.array([x, y]) - f * (hd / 2 + rnd.uniform(6, 15)) + s * rnd.uniform(-7, 7)
            add(q[0], q[1], 0.35)
        if rnd.random() < 0.22:
            q = np.array([x, y]) + f * (hd / 2 + 4.5) + s * rnd.choice((-1, 1)) * hw * 0.5
            add(q[0], q[1], 0.3, 0.6, 1.0)
    for l, w, k in roads:
        if w < 8 or k == "prim" or not box(-1000, -900, 1250, 1050).contains(l.centroid):
            continue
        for side in (-1, 1):
            t = rnd.uniform(4, 16)
            while t < l.length - 6:
                p, q = np.array(l.interpolate(t).coords[0]), np.array(l.interpolate(t + 1).coords[0])
                d = (q - p) / max(np.hypot(*(q - p)), 1e-6)
                e = p + np.array([-d[1], d[0]]) * side * (w / 2 + 1.45)
                if rnd.random() < 0.55:
                    add(e[0], e[1], 0.0, 0.75, 1.1, 0.6)
                t += rnd.uniform(13, 24)
    sx, sy = M["marks"]["courthouse"]  # the shady courthouse square
    for _ in range(30):
        add(sx + rnd.uniform(20, 62), sy + rnd.choice((-1, 1)) * rnd.uniform(9, 50), 0.15, 0.8, 1.1, 0.75)


def clutter(M, roads, prints, pave, stalls, central, limits, KIT, MATS, put):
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
        if w < 8 or l.length < 40:
            continue
        big = k in ("trunk", "prim")
        if not big and not limits.buffer(-30).contains(l.centroid):
            continue
        t, last = 9.0, None
        while t < l.length - 4:
            p, q = np.array(l.interpolate(t).coords[0]), np.array(l.interpolate(t + 1).coords[0])
            d = (q - p) / max(np.hypot(*(q - p)), 1e-6)
            e = p + np.array([d[1], -d[0]]) * (w / 2 + (3.2 if big else 1.0))
            if free(*e):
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

    for x, y in M["gas"]:
        SPOTS.append(("GasCanopy", x, y, CURB if not pave.contains(Point(x, y)) else 0.0, 0, 1, 1, 1))
        SOLID.extend((x + dx - 1.5, x + dx + 1.5, y - 0.6, y + 0.6, 0, 2) for dx in (-5, 0, 5))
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

    for x, y in M["gas"]:
        sign("GasSign", Point(x, y).buffer(4))
    for g, kind in prints:
        if kind in ("shop", "com", "retail", "parking") and g.area > 220:
            sign("Sign" + rnd.choice(SIGNS)[0], g)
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
