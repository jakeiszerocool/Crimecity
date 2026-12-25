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
from antigo import CURB, CURB_N, CURB_S, EAST, SOLID, WEST, arch, profile, quad, window

CORE = box(WEST, -48, EAST, 58)
CHUNK = 420.0
LAWNS = {"courthouse": 78, "museum": 34}  # grass around landmarks, no houses
HOUSE_VARIANT_COUNT = 4
rnd = random.Random(1878)
SPOTS = []  # (mesh, x, y, z, yaw, scale x, y, z): the many repeated things


def house_variant_name(style, x, y):
    seed = f"{x:.2f}:{y:.2f}"
    variant = random.Random(seed).randrange(HOUSE_VARIANT_COUNT)
    return f"{style}_{variant}"


def materials(textured, plain, leafy):
    leafy("Leaves", "LeafBroad", (0.95, 1.0, 0.8))
    leafy("Needles", "LeafNeedle", (0.85, 1.0, 0.95))
    for n, t in {"Road": (0.92, 0.88, 0.84), "Lot": (0.50, 0.49, 0.48), "Gravel": (1.0, 0.95, 0.86)}.items():
        textured(n, "Asphalt", 3.0, t)
    for n, t in {"Field": (0.95, 0.88, 0.42), "ForestFloor": (0.50, 0.46, 0.34), "Turf": (0.72, 1.0, 0.62)}.items():
        textured(n, "Grass", 4.0, t)
    textured("Bark", "Wood", 0.8, (0.45, 0.42, 0.40))
    textured("RoofOrange", "PaintedMetal", 1.0, (0.62, 0.17, 0.05))
    textured("RoofDark", "Shingle", 1.5, (0.20, 0.20, 0.21))
    textured("SidingSage", "Siding", 1.0, (0.50, 0.56, 0.44))
    textured("SidingSky", "Siding", 1.0, (0.48, 0.60, 0.70))
    plain("Water", (0.012, 0.035, 0.045), 0.04)
    plain("Tire", (0.02, 0.02, 0.02), 0.8)
    plain("CarGlass", (0.015, 0.02, 0.025), 0.04)
    for n, c in {"White": (0.70, 0.70, 0.69), "Black": (0.015, 0.015, 0.018), "Red": (0.30, 0.012, 0.015), "Blue": (0.02, 0.07, 0.24), "Silver": (0.36, 0.37, 0.39)}.items():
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
    bar = max(0.035, min(w, h) * 0.04)
    p.box(x - bar / 2, x + bar / 2, y + 0.07, y + 0.11, z, z + h, "PaintWhite")
    p.box(x - w / 2, x + w / 2, y + 0.07, y + 0.11, z + h / 2 - bar / 2, z + h / 2 + bar / 2, "PaintWhite")
    p.box(x - w / 2 - 0.12, x + w / 2 + 0.12, y + 0.02, y + 0.22, z - 0.16, z - 0.07, "PaintWhite")


def house(Part, name, siding, roof, floors, w, d, porch, along, variant=0):
    """Front faces +Y, centered on the origin."""
    p = Part(name)
    style = name[5]
    trim = ("PaintWhite", "PaintCream", "PaintWhite", "PaintGreen")[variant]
    a, b, y0, y1 = -w / 2, w / 2, -d / 2, d / 2
    eave = 0.5 + 2.75 * floors
    p.box(a - 0.03, b + 0.03, y0 - 0.03, y1 + 0.03, 0, 0.5, "Concrete")
    p.box(a, b, y0, y1, 0.5, eave, siding)
    p.box(a - 0.07, b + 0.07, y0 - 0.07, y1 + 0.07, 0.42, 0.58, "Concrete")
    for x in (a, b):
        for y in (y0, y1):
            p.box(x - 0.055, x + 0.055, y - 0.035, y + 0.035, 0.58, eave, trim)
    if along == "y":
        for x in (a - 0.08, b + 0.08):
            p.box(x - 0.08, x + 0.08, y0 - 0.35, y1 + 0.35, eave - 0.16, eave + 0.04, trim)
    else:
        for y in (y0 - 0.08, y1 + 0.08):
            p.box(a - 0.35, b + 0.35, y - 0.08, y + 0.08, eave - 0.16, eave + 0.04, trim)
    rise = (w if along == "y" else d) * (0.42 if floors == 1.5 or floors == 2 else 0.27)
    gable(p, a, b, y0, y1, eave, rise, roof, siding, along)
    for fl in range(int(floors)):
        z = 1.35 + fl * 2.75
        for u in (-0.3, 0.3) if fl == 0 else (-0.28, 0.28):
            x, front_w, back_w = u * w, 1.15, 0.95
            pane(p, x, z, front_w, 1.35, y1)
            pane(p, x, z, back_w, 1.2, y0 - 0.07)
            if variant in (1, 3) and fl == 0:
                shutter = "PaintNavy" if variant == 1 else "PaintMaroon"
                for face_y, width, height in ((y1 + 0.08, front_w, 1.35), (y0 - 0.15, back_w, 1.2)):
                    for side in (-1, 1):
                        sx = x + side * (width / 2 + 0.12)
                        p.box(sx - 0.09, sx + 0.09, face_y, face_y + 0.08, z - 0.02, z + height + 0.02, shutter)
        side_windows(p, a, b, (-d * 0.28, d * 0.22), z, 1.0, 1.3)
    if along == "y":
        if variant == 3:
            vent_z = eave + rise * 0.48
            p.box(-0.24, 0.24, y1 + 0.02, y1 + 0.09, vent_z, vent_z + 0.18, trim)
            for z in (vent_z + 0.04, vent_z + 0.09, vent_z + 0.14):
                p.box(-0.17, 0.17, y1 + 0.09, y1 + 0.11, z, z + 0.02, "Shade")
        else:
            pane(p, 0, eave + 0.45, 1.1, 1.15, y1)
    p.box(-0.55, 0.55, y1, y1 + 0.05, 0.5, 2.7, "PaintWhite")
    door = ("PaintMaroon", "PaintNavy", "PaintGreen", "Wood")[variant]
    p.box(-0.45, 0.45, y1, y1 + 0.08, 0.5, 2.6, door)
    for z in (0.68, 1.45):
        p.box(-0.34, 0.34, y1 + 0.08, y1 + 0.11, z, z + 0.06, trim)
    for x in (-0.34, 0.34):
        p.box(x - 0.03, x + 0.03, y1 + 0.08, y1 + 0.11, 0.68, 1.51, trim)
    p.ball((0.32, y1 + 0.13, 1.55), 0.045, "Chrome", detail=1)
    if porch:
        x0, x1 = (a, b) if porch == "wide" else (-1.6, 1.6)
        p.box(x0, x1, y1, y1 + 2.1, 0.2, 0.5, "Wood")
        for x in np.linspace(x0 + 0.1, x1 - 0.1, 4 if porch == "wide" else 2):
            p.box(x - 0.07, x + 0.07, y1 + 1.93, y1 + 2.07, 0.5, 2.85, "PaintWhite")
        quad(p, [(x0 - 0.2, y1, 3.45), (x0 - 0.2, y1 + 2.35, 2.85), (x1 + 0.2, y1 + 2.35, 2.85), (x1 + 0.2, y1, 3.45)], roof, 0.1)
        p.box(-0.7, 0.7, y1 + 2.1, y1 + 2.55, 0.12, 0.3, "Concrete")
        p.box(-0.58, 0.58, y1 + 2.55, y1 + 2.88, 0.02, 0.14, "Concrete")
        if variant in (2, 3):
            rail_y = y1 + 1.92
            for lo, hi in ((x0 + 0.12, -0.68), (0.68, x1 - 0.12)):
                if lo < hi:
                    p.box(lo, hi, rail_y - 0.04, rail_y + 0.04, 0.86, 0.95, trim)
                    for x in np.linspace(lo + 0.06, hi - 0.06, max(2, int((hi - lo) / 0.32))):
                        p.box(x - 0.025, x + 0.025, rail_y - 0.035, rail_y + 0.035, 0.5, 0.87, trim)
        if variant == 2:
            p.box(0.74, 0.88, y1 + 0.09, y1 + 0.16, 2.0, 2.32, "PaintGold")
            p.box(0.77, 0.85, y1 + 0.16, y1 + 0.20, 2.04, 2.25, "Bulb")
    else:
        p.box(-0.8, 0.8, y1, y1 + 0.58, 0, 0.2, "Concrete")
        p.box(-0.68, 0.68, y1 + 0.58, y1 + 0.92, 0, 0.12, "Concrete")
    if style in "ACEG" or variant in (1, 3):
        chimney_x = a + w * (0.68 if variant % 2 else 0.18)
        chimney_y = y0 + d * (0.22 if variant < 2 else 0.72)
        chimney_base = eave + rise * 0.52
        p.box(chimney_x, chimney_x + 0.48, chimney_y, chimney_y + 0.48, chimney_base, eave + rise + 0.95, "BrickRed")
        p.box(chimney_x - 0.08, chimney_x + 0.56, chimney_y - 0.08, chimney_y + 0.56, eave + rise + 0.9, eave + rise + 1.02, "BrickRed")
    p.done()


def car(Part, name, paint, kind):
    """Points along +Y, 4.6 to 5.6 m long."""
    p = Part(name)
    L, roof, wide = {"sedan": (4.7, 1.45, 0.90), "suv": (4.7, 1.72, 0.94), "truck": (5.6, 1.85, 0.98)}[kind]
    h = L / 2
    hood = {"sedan": 0.92, "suv": 1.05, "truck": 1.16}[kind]

    def slab(outline, half, mat, taper=1.0):
        import bmesh
        t = bmesh.new()
        rows = [[t.verts.new((s * half * (taper if z > hood + 0.05 else 1), y, z)) for y, z in outline] for s in (-1, 1)]
        t.faces.new(rows[0])
        t.faces.new(rows[1][::-1])
        for i in range(len(outline)):
            j = (i + 1) % len(outline)
            t.faces.new((rows[0][i], rows[1][i], rows[1][j], rows[0][j]))
        bmesh.ops.recalc_face_normals(t, faces=t.faces[:])
        bmesh.ops.bevel(t, geom=t.edges[:], offset=0.05, segments=1, affect="EDGES", clamp_overlap=True)
        p._take(t, mat)

    slab([(-h, 0.35), (-h + 0.02, hood - 0.12), (-h + 0.2, hood), (h - 1.1, hood), (h - 0.12, hood - 0.16), (h, 0.6), (h - 0.05, 0.3)], wide, paint)
    cab = {"sedan": (-h + 0.75, -h + 1.35, 0.35, 1.1), "suv": (-h + 0.12, -h + 0.45, 0.35, 1.1), "truck": (-0.75, -0.6, 0.75, 1.45)}[kind]
    slab([(cab[0], hood - 0.03), (cab[1], roof - 0.05), (cab[2], roof - 0.05), (cab[3], hood - 0.03)], wide - 0.05, "CarGlass", 0.84)
    slab([(cab[1] + 0.02, roof - 0.07), (cab[1] + 0.05, roof), (cab[2] - 0.05, roof), (cab[2] - 0.02, roof - 0.07)], wide - 0.16, paint, 0.95)
    if kind == "truck":
        p.box(-wide + 0.12, wide - 0.12, -h + 0.12, -0.85, hood - 0.02, hood + 0.012, "Rubber")
    for y in (-h + 0.95, h - 0.9):
        for s in (-1, 1):
            p.tube((s * (wide - 0.2), y, 0.34), (s * (wide + 0.02), y, 0.34), 0.34, "Tire", sides=18)
            p.tube((s * wide, y, 0.34), (s * (wide + 0.03), y, 0.34), 0.2, "Chrome", sides=12)
    for s in (-1, 1):
        p.box(s * wide * 0.72 - 0.2, s * wide * 0.72 + 0.2, h - 0.12, h - 0.02, 0.62, 0.78, "Shade")
        p.box(s * wide * 0.78 - 0.14, s * wide * 0.78 + 0.14, -h - 0.02, -h + 0.05, 0.62, 0.82, "PaintRed")
        p.box(s * (wide + 0.08) - 0.08, s * (wide + 0.08) + 0.08, cab[3] - 0.5, cab[3] - 0.38, hood, hood + 0.14, paint)
    p.box(-0.26, 0.26, -h - 0.02, -h + 0.03, 0.5, 0.63, "PaintWhite")
    p.done()


def tree(KIT, MATS, name, spruce):
    """Trunk and branches plus cards of leaves. The shading follows the whole crown, so it looks soft."""
    r, g = Raw(name, MATS), random.Random(9 + spruce)

    def limb(a, b, ra, rb, n=7):
        a, b = np.array(a, float), np.array(b, float)
        d = (b - a) / np.linalg.norm(b - a)
        u = np.cross(d, (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0))
        u /= np.linalg.norm(u)
        v = np.cross(d, u)
        ring = lambda c, q, k: tuple(c + (u * math.cos(math.tau * k / n) + v * math.sin(math.tau * k / n)) * q)
        for k in range(n):
            r.face([ring(a, ra, k), ring(a, ra, k + 1), ring(b, rb, k + 1), ring(b, rb, k)], [(k / n, 0), ((k + 1) / n, 0), ((k + 1) / n, 2), (k / n, 2)], "Bark")

    def card(c, right, up, w, h, mat):
        c, right, up = np.array(c), np.array(right) * w / 2, np.array(up) * h / 2
        r.face([tuple(c - right - up), tuple(c + right - up), tuple(c + right + up), tuple(c - right + up)], [(0, 0), (1, 0), (1, 1), (0, 1)], mat)

    if spruce:
        limb((0, 0, 0), (0, 0, 9.6), 0.2, 0.03)
        for i in range(15):
            z, reach = 1.2 + i * 0.57, 2.5 * (1 - i / 16)
            for k in range(7):
                t = math.tau * k / 7 + i * 0.9 + g.uniform(-0.2, 0.2)
                out = np.array((math.cos(t) * 0.94, math.sin(t) * 0.94, -0.30))
                side = np.array((-math.sin(t), math.cos(t), 0))
                card(out * reach * 0.55 + (0, 0, z), out, side, reach * 1.1, reach * 1.15, "Needles")
        for k in range(3):
            t = math.pi * k / 3
            card((0, 0, 9.4), (0, 0, 1), (math.cos(t), math.sin(t), 0), 1.6, 0.9, "Needles")
        middle = np.array((0, 0, 2.0))
    else:
        limb((0, 0, 0), (0, 0, 3.0), 0.27, 0.19, 9)
        for k in range(6):
            t = math.tau * k / 6 + 0.4
            limb((0, 0, 2.7), (math.cos(t) * 1.9, math.sin(t) * 1.9, 5.6 + (k % 2)), 0.13, 0.04, 5)
        limb((0, 0, 3.0), (0, 0, 7.4), 0.18, 0.05)
        for i in range(170):
            t, q = g.uniform(0, math.tau), g.uniform(-0.72, 1)
            d = np.array((math.cos(t) * math.sqrt(1 - q * q), math.sin(t) * math.sqrt(1 - q * q), q))
            c = d * np.array((2.9, 2.9, 3.1)) * g.uniform(0.60, 0.88) * (1 + 0.13 * math.sin(3 * t + 5 * q)) + (0, 0, 6.2)
            a = np.array([g.gauss(0, 1) for _ in range(3)])
            a -= d * a.dot(d) * 0.75
            a /= np.linalg.norm(a)
            b = np.cross(d + np.array([g.gauss(0, 0.35) for _ in range(3)]), a)
            b /= np.linalg.norm(b)
            size = g.uniform(1.5, 2.2)
            card(c, a, b, size, size, "Leaves")
        middle = np.array((0, 0, 5.0))
    r.done(KIT)
    mesh = KIT[name]
    bark = r.slots.index("Bark")
    normals = [None] * len(mesh.vertices)
    for f in mesh.polygons:
        for v in f.vertices:
            p = np.array(mesh.vertices[v].co) - (middle if f.material_index != bark else np.array((0, 0, mesh.vertices[v].co.z)))
            normals[v] = tuple(p / max(np.linalg.norm(p), 1e-6))
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    mesh.normals_split_custom_set_from_vertices(normals)


def repeated(Part, KIT, MATS):
    styles = (("A", "SidingWhite", "RoofDark", 1.5, 8.2, 10.5, "wide", "y"), ("B", "SidingCream", "ShingleBrown", 1, 12.5, 8.2, None, "x"), ("C", "SidingGrey", "RoofDark", 2, 8.0, 9.5, "wide", "y"),
              ("D", "SidingSage", "ShingleGrey", 1.5, 8.6, 10.0, "small", "y"), ("E", "SidingWhite", "ShingleGrey", 2, 9.5, 8.6, "small", "x"), ("F", "SidingSky", "RoofDark", 1, 11.8, 8.4, "small", "x"),
              ("G", "BrickRed", "RoofDark", 1, 13.0, 8.6, None, "x"), ("H", "SidingTan", "ShingleBrown", 1.5, 8.0, 11.0, "wide", "y"))
    for n, siding, roof, floors, w, d, porch, along in styles:
        for variant in range(HOUSE_VARIANT_COUNT):
            house(Part, f"House{n}_{variant}", siding, roof, floors, w, d, porch, along, variant)
    for n, siding, roof in (("A", "SidingWhite", "RoofDark"), ("B", "SidingGrey", "ShingleBrown")):
        p = Part("Garage" + n)
        p.box(-3, 3, -3.4, 3.4, 0, 2.6, siding)
        gable(p, -3, 3, -3.4, 3.4, 2.6, 1.3, roof, siding, "y", 0.25)
        p.box(-2.3, 2.3, 3.4, 3.44, 0, 2.2, "PaintWhite")
        for z in (0.55, 1.1, 1.65):
            p.box(-2.3, 2.3, 3.44, 3.45, z, z + 0.03, "Shade")
        p.done()

    tree(KIT, MATS, "Tree", False)
    tree(KIT, MATS, "Pine", True)

    for paint, kind in (("White", "suv"), ("Silver", "sedan"), ("Black", "truck"), ("Red", "sedan"), ("Blue", "truck"), ("Silver", "suv"), ("White", "truck")):
        car(Part, "Car" + paint + kind.capitalize(), "Car" + paint, kind)
    p = Part("Steeple")
    p.box(-1.6, 1.6, -1.6, 1.6, 0, 6, "SidingWhite")
    p.box(-1.8, 1.8, -1.8, 1.8, 6, 6.3, "PaintWhite")
    p.tube((0, 0, 6.3), (0, 0, 13.5), 2.1, "RoofDark", 0.05, 4)
    p.box(-0.05, 0.05, -0.05, 0.05, 13.4, 15, "PaintGold")
    p.box(-0.4, 0.4, -0.05, 0.05, 14.3, 14.4, "PaintGold")
    p.done()


CARS = ("CarWhiteSuv", "CarSilverSedan", "CarBlackTruck", "CarRedSedan", "CarBlueTruck", "CarSilverSuv", "CarWhiteTruck")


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

    walks = []
    central = box(-1000, -900, 1250, 1050)
    town_land = prep(limits.difference(unary_union([land[k] for k in ("farm", "forest", "water") if k in land])))
    for l, w, k in roads:
        if w >= 8 and k != "prim" and central.contains(l.centroid) and town_land.contains(l.centroid.buffer(0.5)):
            walks.append(l.buffer(w / 2 + 3.9, cap_style="flat").difference(l.buffer(w / 2 + 2.4, cap_style="flat")))
    water = land.get("water", MultiPolygon())
    walks = simple(unary_union(walks).difference(pave.buffer(0.3)).difference(water).difference(CORE))
    curbs = simple(pave.buffer(0.18, quad_segs=3).difference(pave).difference(CORE).difference(water))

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
            r.flat(simple(local.difference(water)), 0.0, "Road")
            deck = simple(local.intersection(water.buffer(1)))  # bridges
            r.flat(deck, 0.0, "Road")
            free = cell.difference(taken)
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
    houses = fill_homes(M, roads, prints, pave, land)
    plant(land, roads, prints, houses, pave, walks, limits, M)
    park_cars(roads)
    for x, y, t, busy in stalls:
        if rnd.random() < busy:
            SPOTS.append((rnd.choice(CARS), x, y, CURB, math.degrees(t) + rnd.choice((0, 180)) + rnd.uniform(-2, 2), 1, 1, 1))
    for name, (x, y), yaw in (("WaterTower", M["marks"]["water_tower"], 20),):
        put(name, x, y, CURB, yaw)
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
                name = house_variant_name(name, c.x, c.y)
                SPOTS.append((name, c.x, c.y, CURB, yaw, min(1.7, max(0.7, across / w)), min(1.7, max(0.7, deep / d)), 1))
            continue
        n += 1
        i, j = int((c.x - limits.bounds[0]) // CHUNK), int((c.y - limits.bounds[1]) // CHUNK)
        r = chunks.setdefault((i, j), Raw(f"Blocks_{i}_{j}", MATS))
        if g.area > 1800 and kind in ("shop", "com", "retail", "parking") and lots:  # big stores face their parking lot
            q = min(lots, key=lambda v: v.distance(g)).centroid
            toward, kind = math.degrees(math.atan2(q.y - c.y, q.x - c.x)), "bigbox"
        extrude(r, g, kind, toward)
        a = g.bounds
        SOLID.append((a[0], a[2], a[1], a[3], 0, 5)) if g.area > 0.8 * (a[2] - a[0]) * (a[3] - a[1]) else None
        if kind == "church":
            q = min(np.array(g.exterior.coords), key=lambda v: Point(v).distance(lines[tree.nearest(Point(v))]))
            m = np.array([c.x, c.y])
            q = m + (q - m) * 0.7
            SPOTS.append(("Steeple", q[0], q[1], CURB + 5, toward, 1, 1, 1))
    for (i, j), r in chunks.items():
        ax, ay = limits.bounds[0] + i * CHUNK, limits.bounds[1] + j * CHUNK
        r.done(KIT, (ax, ay))
        put(r.name, ax, ay, CURB)
    return n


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

        if kind == "bigbox":
            r.wall(a, b, 0, 1.1, "StoneTan", 0.06)
            if front and L > 24:
                r.wall(a, b, h - 2.2, h - 1.0, band, 0.08)
                m = L / 2
                r.wall(at(m - 9), at(m + 9), 0, h + 1.8, "StoneTan", 0.5)  # entrance
                r.wall(at(m + 9), at(m - 9), h - 0.5, h + 1.8, "StoneTan", 0.0)
                r.wall(at(m - 7), at(m + 7), h - 2.4, h + 0.8, band, 0.56)
                for i in range(6):
                    s = m + (i - 2.5) * 2.4
                    r.wall(at(s - 1.1), at(s + 1.1), 0.05, 3.1, "PaneDark", 0.56)
            elif L > 24:
                for i in range(int(L // 26)):
                    opening(L * (i + 0.5) / int(L // 26), 3.4, 0.1, 3.8, "MetalSteel", "MetalDark")
            continue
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
                k = max(1, int(L // 3.4))
                for i in range(k):
                    if i == k // 2:
                        opening(L * (i + 0.5) / k, 1.1, 0.05, 2.3, frame="PaintBlack")
                    else:
                        opening(L * (i + 0.5) / k, min(2.7, L / k - 0.5), 0.6, 2.75, frame="PaintBlack")
                r.wall(at(0.2), at(L - 0.2), 3.0, 3.85, band, 0.08)
                continue
            z = 1.0 + fl * (3.5 if shop else 3.8)
            k = int(L // (5.2 if shop else 3.4))
            for i in range(k):
                if kind == "church":
                    opening(L * (i + 0.5) / k, 1.0, 1.6, 5.4, "PaintNavy")
                elif front and fl == 0 and i == k // 2:
                    opening(L * (i + 0.5) / k, 1.8, 0.05, 2.4, frame="PaintBlack")
                else:
                    opening(L * (i + 0.5) / k, 1.5, z, z + 1.6)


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
                        SPOTS.append((house_variant_name(name, o[0], o[1]), o[0], o[1], CURB, yaw, 1, 1, 1))
                        drive = rnd.choice((-1, 1))
                        e = o + d * drive * (hw / 2 + 4.4) + n * (hd / 2 + 5)
                        f = Polygon([e + d * a * 3.4 + n * b * 3.8 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                        if rnd.random() < 0.62 and clear(f) and zone(*e):
                            claim(f)
                            SPOTS.append((rnd.choice(("GarageA", "GarageB")), e[0], e[1], CURB, yaw, 1, 1, 1))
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

    def add(x, y, spruce, lo=0.7, hi=1.25):
        q = Point(x, y)
        if pp.contains(q) or wp.contains(q) or lots.contains(q) or any(solid[i].contains(q) for i in tree.query(q)):
            return
        z = rnd.uniform(lo, hi)
        SPOTS.append(("Pine" if rnd.random() < spruce else "Tree", x, y, CURB, rnd.uniform(0, 360), z, z, z * rnd.uniform(0.9, 1.15)))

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
                if rnd.random() < 0.4:
                    add(e[0], e[1], 0.0, 0.8, 1.35)
                t += rnd.uniform(13, 24)
        t = 12.0
        while t < l.length - 8 and k != "trunk":  # power poles down one side
            p, q = np.array(l.interpolate(t).coords[0]), np.array(l.interpolate(t + 1).coords[0])
            d = (q - p) / max(np.hypot(*(q - p)), 1e-6)
            e = p + np.array([d[1], -d[0]]) * (w / 2 + 1.0)
            if not CORE.contains(Point(e)) and not pave.contains(Point(e)):
                SPOTS.append(("UtilityPole", e[0], e[1], CURB, math.degrees(math.atan2(d[1], d[0])) + 90, 1, 1, 1))
            t += 46
    sx, sy = M["marks"]["courthouse"]  # the shady courthouse square
    for _ in range(46):
        add(sx + rnd.uniform(18, 74), sy + rnd.uniform(-52, 26), 0.25, 0.9, 1.4)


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
