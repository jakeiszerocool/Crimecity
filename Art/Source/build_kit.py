"""Builds the city kit (5th Avenue in Antigo, Wisconsin) and exports it. Units are meters.

  python build_kit.py            build and export Art/Export/CityKit*.glb plus the C++ layout and collision
  python build_kit.py market     also render Art/Previews/market.jpg  (any view name in VIEWS)

Blender is right-handed and Unreal is left-handed: Unreal (x, y, z) = Blender (x, -y, z) * 100.
The store sits at negative Y here so it lands on positive Y in the game.
"""
import math
import os
import random
import sys

import bpy  # has to come before bmesh
import bmesh
import numpy as np
from mathutils import Matrix, Vector, noise

import antigo
import antigo_civic
import antigo_halls
import antigo_homes
import antigo_jail
import antigo_jobs
import antigo_parks
import antigo_shops
import antigo_stores
import antigo_town
import antigo_works

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.dirname(HERE)
ROOT = os.path.dirname(ART)
FONT = "/usr/share/fonts/truetype/liberation/LiberationSansNarrow-Bold.ttf"
rnd = random.Random(5)
MATS, KIT, LAYOUT = {}, {}, []
WORDS = {"STOP", "OPEN", "ICE COLD", "DAILY DUST", "2 FOR 1", "ALL WEEK"}  # the only words that get drawn: street signs and shop goods, no business names


# ---------- materials ----------
def textured(name, texture, tile, tint=None):
    m = bpy.data.materials.new("M_" + name)
    m.use_nodes = True
    m.use_backface_culling = True
    nt = m.node_tree
    out = nt.nodes["Principled BSDF"]

    def image(kind, ext, data):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(os.path.join(HERE, "textures", f"T_{texture}_{kind}.{ext}"), check_existing=True)
        n.image.colorspace_settings.name = "Non-Color" if data else "sRGB"
        return n

    color = image("BC", "jpg", False)
    if tint:
        mul = nt.nodes.new("ShaderNodeMix")
        mul.data_type, mul.blend_type = "RGBA", "MULTIPLY"
        mul.inputs[0].default_value = 1
        nt.links.new(color.outputs[0], mul.inputs[6])
        mul.inputs[7].default_value = (*tint, 1)
        nt.links.new(mul.outputs[2], out.inputs["Base Color"])
    else:
        nt.links.new(color.outputs[0], out.inputs["Base Color"])
    split = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(image("ORM", "jpg", True).outputs[0], split.inputs[0])
    nt.links.new(split.outputs[1], out.inputs["Roughness"])
    nt.links.new(split.outputs[2], out.inputs["Metallic"])
    bump = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(image("N", "jpg", True).outputs[0], bump.inputs[1])
    nt.links.new(bump.outputs[0], out.inputs["Normal"])
    MATS[name] = (m, tile)


def picture(name, texture, tile):
    """One photo laid over the ground, with no bumps or shine."""
    m = bpy.data.materials.new("M_" + name)
    m.use_nodes = True
    m.use_backface_culling = True
    nt = m.node_tree
    n = nt.nodes.new("ShaderNodeTexImage")
    n.image = bpy.data.images.load(os.path.join(HERE, "textures", f"T_{texture}_BC.jpg"), check_existing=True)
    nt.links.new(n.outputs[0], nt.nodes["Principled BSDF"].inputs["Base Color"])
    nt.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.95
    MATS[name] = (m, tile)


def leafy(name, texture, tint):
    """See-through leaves, visible from both sides."""
    m = bpy.data.materials.new("M_" + name)
    m.use_nodes = True
    nt = m.node_tree
    out, pic, mul, cut = nt.nodes["Principled BSDF"], nt.nodes.new("ShaderNodeTexImage"), nt.nodes.new("ShaderNodeMix"), nt.nodes.new("ShaderNodeMath")
    pic.image = bpy.data.images.load(os.path.join(HERE, "textures", f"T_{texture}.png"), check_existing=True)
    mul.data_type, mul.blend_type = "RGBA", "MULTIPLY"
    mul.inputs[0].default_value, mul.inputs[7].default_value = 1, (*tint, 1)
    cut.operation = "ROUND"
    nt.links.new(pic.outputs[0], mul.inputs[6])
    nt.links.new(mul.outputs[2], out.inputs["Base Color"])
    nt.links.new(pic.outputs[1], cut.inputs[0])
    nt.links.new(cut.outputs[0], out.inputs["Alpha"])
    out.inputs["Roughness"].default_value = 0.75
    MATS[name] = (m, 1.0)


def plain(name, color, rough=0.5, metal=0.0, glow=0.0, alpha=1.0):
    m = bpy.data.materials.new("M_" + name)
    m.use_nodes = True
    m.use_backface_culling = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if glow:
        b.inputs["Emission Color"].default_value = (*color, 1)
        b.inputs["Emission Strength"].default_value = glow
    if alpha < 1:
        b.inputs["Alpha"].default_value = alpha
        m.surface_render_method = "BLENDED"
    MATS[name] = (m, 1.0)


def make_materials():
    textured("Brick", "Brick", 1.1)
    textured("BrickPale", "Brick", 1.1, (0.95, 0.90, 0.82))
    textured("Plaster", "Plaster", 3.0)
    textured("PlasterBlue", "Plaster", 3.0, (0.55, 0.72, 0.78))
    textured("Concrete", "Concrete", 3.0)
    textured("Asphalt", "AsphaltOld", 6.0, (0.45, 0.45, 0.46))
    textured("Lino", "Lino", 1.2)
    textured("Ceiling", "Ceiling", 1.2)
    textured("Wood", "Wood", 1.0)
    textured("Labels", "Labels", 1.0)
    for name, tint in {"White": (0.85, 0.84, 0.80), "Green": (0.045, 0.16, 0.11), "Red": (0.42, 0.045, 0.03), "Yellow": (0.75, 0.42, 0.04),
                       "Dark": (0.055, 0.06, 0.065), "Blue": (0.04, 0.12, 0.28), "Steel": (0.42, 0.43, 0.44)}.items():
        textured("Metal" + name, "PaintedMetal", 1.0, tint)
        if name in ("White", "Steel", "Blue"):
            textured("Rib" + name, "RibMetal", 2.0, tint)
    plain("Chrome", (0.62, 0.62, 0.62), 0.22, 1)
    plain("Rubber", (0.018, 0.018, 0.018), 0.75)
    plain("RoadPaint", (0.62, 0.60, 0.53), 0.8)
    plain("RoadYellow", (0.62, 0.36, 0.04), 0.8)
    plain("Screen", (0.01, 0.05, 0.03), 0.12)
    plain("Letters", (0.80, 0.70, 0.46), 0.45)
    plain("Curtain", (0.42, 0.37, 0.30), 0.9)
    plain("DarkRoom", (0.012, 0.013, 0.016), 0.9)
    plain("Cardboard", (0.36, 0.22, 0.11), 0.85)
    plain("Bag", (0.012, 0.012, 0.014), 0.32)
    plain("Tube", (1.0, 0.93, 0.80), glow=7)
    # TownSky.cpp finds every material called M_Night... and turns it up after dark. By day the windows look like PaneDark.
    plain("NightEarly", (0.02, 0.028, 0.035), 0.06)  # windows that are lit until bedtime
    plain("NightLate", (0.02, 0.028, 0.035), 0.06)  # windows that are lit all night
    plain("NightLamp", (0.55, 0.53, 0.48), 0.4)
    plain("NightStar", (0, 0, 0), 1.0)
    for name, color in (("NightEarly", (1.0, 0.62, 0.28)), ("NightLate", (0.80, 0.86, 1.0)), ("NightLamp", (1.0, 0.80, 0.52)), ("NightStar", (0.9, 0.95, 1.0))):
        b = MATS[name][0].node_tree.nodes["Principled BSDF"]
        b.inputs["Emission Color"].default_value = (*color, 1)
        b.inputs["Emission Strength"].default_value = 0.01  # enough to keep the color in the exported file
    plain("LampGlow", (1.0, 0.72, 0.38), glow=5)
    plain("NeonRed", (1.0, 0.07, 0.035), glow=9)
    plain("NeonBlue", (0.08, 0.35, 1.0), glow=8)
    plain("Glass", (0.55, 0.66, 0.64), 0.05, alpha=0.16)


# ---------- modelling ----------
class Part:
    """One exported mesh, assembled from beveled boxes, cylinders and text."""

    def __init__(self, name):
        self.name, self.bm, self.slots = name, bmesh.new(), []
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def _slot(self, mat):
        if mat not in self.slots:
            self.slots.append(mat)
        return self.slots.index(mat)

    def _take(self, src, mat, label=None, keep_uv=False):
        """Copies a finished piece in, with texture coordinates set by real-world size."""
        slot, tile = self._slot(mat), MATS[mat][1]
        src.normal_update()
        src_uv = src.loops.layers.uv.active
        verts = {v: self.bm.verts.new(v.co) for v in src.verts}
        lo = Vector((min(v.co[i] for v in src.verts) for i in range(3)))
        hi = Vector((max(v.co[i] for v in src.verts) for i in range(3)))
        for f in src.faces:
            try:
                g = self.bm.faces.new([verts[v] for v in f.verts])
            except ValueError:
                continue
            g.material_index, g.smooth = slot, True
            n = f.normal
            axis = max(range(3), key=lambda i: abs(n[i]))
            for a, b in zip(f.loops, g.loops):
                p = a.vert.co
                if keep_uv and src_uv:
                    b[self.uv].uv = a[src_uv].uv
                    continue
                q = p if label is None else Vector(((p[i] - lo[i]) / max(hi[i] - lo[i], 1e-5) for i in range(3)))
                u, v = ((q.y * (1 if n.x > 0 else -1), q.z), (q.x * (-1 if n.y > 0 else 1), q.z), (q.x, q.y))[axis]
                if label is None:
                    b[self.uv].uv = (u / tile, v / tile)
                else:
                    u = 1 + u if (axis == 0 and n.x < 0) or (axis == 1 and n.y > 0) else u  # mirrored sides
                    b[self.uv].uv = ((label % 8 + 0.02 + u * 0.96) / 8, 1 - (label // 8 + 1 - 0.01 - v * 0.98) / 4)
        src.free()

    def box(self, x0, x1, y0, y1, z0, z1, mat, bevel=0.0, label=None, spin=0.0):
        t = bmesh.new()
        bmesh.ops.create_cube(t, size=1)
        size, mid = Vector((x1 - x0, y1 - y0, z1 - z0)), Vector(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
        for v in t.verts:
            v.co = Vector((v.co.x * size.x, v.co.y * size.y, v.co.z * size.z))
        if bevel:
            bmesh.ops.bevel(t, geom=t.edges[:], offset=min(bevel, min(size) * 0.45), segments=2, profile=0.6, affect="EDGES", clamp_overlap=True)
        turn = Matrix.Rotation(math.radians(spin), 3, "Z")
        for v in t.verts:
            v.co = turn @ v.co + mid
        self._take(t, mat, label)

    def tube(self, a, b, r, mat, r2=None, sides=20, label=None):
        a, b = Vector(a), Vector(b)
        t = bmesh.new()
        bmesh.ops.create_cone(t, cap_ends=True, segments=sides, radius1=r, radius2=r if r2 is None else r2, depth=(b - a).length)
        turn = (b - a).to_track_quat("Z", "Y").to_matrix()
        for v in t.verts:
            v.co = turn @ v.co + (a + b) / 2
        if label is None:
            self._take(t, mat)
            return
        # Wrap one product label around the side.
        uv = t.loops.layers.uv.new("w")
        for f in t.faces:
            cap = abs(f.normal.z) > 0.9
            angles = [math.atan2(l.vert.co.y - a.y, l.vert.co.x - a.x) / math.tau + 0.5 for l in f.loops]
            if max(angles) - min(angles) > 0.5:
                angles = [x + 1 if x < 0.5 else x for x in angles]
            for l, u in zip(f.loops, angles):
                v = 0.02 if cap else (l.vert.co.z - a.z) / (b.z - a.z)
                u = 0.1 if cap else (u * 2) % 1 if max(angles) * 2 % 1 >= min(angles) * 2 % 1 else 0.98
                l[uv].uv = ((label % 8 + 0.02 + u * 0.96) / 8, 1 - (label // 8 + 1 - 0.01 - v * 0.98) / 4)
        self._take(t, mat, keep_uv=True)

    def ball(self, c, r, mat, squash=1.0, lumps=0.0, detail=2):
        t = bmesh.new()
        bmesh.ops.create_icosphere(t, subdivisions=detail, radius=r)
        for v in t.verts:
            v.co *= 1 + lumps * noise.noise(v.co * (2.0 / r) + Vector(c) * 3)
            v.co.z *= squash
            v.co += Vector(c)
        self._take(t, mat)

    def text(self, words, x, y, z, size, mat, depth=0.03):
        """Letters centered on x, facing +Y (toward the street). Business names and slogans are left off for now, so their boards stay blank."""
        if words not in WORDS and not words.replace(".", "").isdigit():
            return
        curve = bpy.data.curves.new("t", "FONT")
        curve.body, curve.size, curve.extrude = words, size, depth
        curve.resolution_u = 2
        curve.bevel_depth, curve.align_x, curve.align_y = 0, "CENTER", "CENTER"
        if os.path.exists(FONT):
            curve.font = bpy.data.fonts.load(FONT, check_existing=True)
        o = bpy.data.objects.new("t", curve)
        bpy.context.collection.objects.link(o)
        mesh = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        t = bmesh.new()
        t.from_mesh(mesh)
        turn = Matrix.Rotation(math.pi, 3, "Z") @ Matrix.Rotation(math.pi / 2, 3, "X")
        for v in t.verts:
            v.co = turn @ v.co + Vector((x, y, z))
        bpy.data.objects.remove(o)
        self._take(t, mat)

    def wall(self, x0, x1, z0, z1, y0, y1, holes, mat):
        """A wall along X with rectangular openings (x0, x1, z0, z1)."""
        xs = sorted({x0, x1, *[v for h in holes for v in h[:2]]})
        zs = sorted({z0, z1, *[v for h in holes for v in h[2:]]})
        for a, b in zip(xs, xs[1:]):
            start = None
            for c, d in zip(zs, zs[1:]):
                open_here = any(h[0] <= a and b <= h[1] and h[2] <= c and d <= h[3] for h in holes)
                if open_here and start is not None:
                    self.box(a, b, y0, y1, start, c, mat)
                    start = None
                elif not open_here and start is None:
                    start = c
            if start is not None:
                self.box(a, b, y0, y1, start, z1, mat)

    def done(self, round_all=False):
        mesh = bpy.data.meshes.new("SM_" + self.name)
        self.bm.normal_update()
        self.bm.to_mesh(mesh)
        self.bm.free()
        for s in self.slots:
            mesh.materials.append(MATS[s][0])
        if not round_all:
            mesh.set_sharp_from_angle(angle=math.radians(35))
        KIT[self.name] = mesh
        return mesh


def put(name, x, y, z=0.0, yaw=0.0, size=1.0):
    LAYOUT.append((name, x, y, z, yaw, size if isinstance(size, tuple) else (size, size, size)))


def stage(eyes, reach=1100.0):
    """Sets out everything within reach of the given cameras, for previews. Buildings and ground are always there."""
    for i, (name, x, y, z, yaw, scale) in enumerate(LAYOUT):
        if "_" not in name and not name.startswith("Blocks") and all(math.hypot(x - a, y - b) > max(reach, 2.5 * c) for a, b, c in eyes):
            continue
        o = bpy.data.objects.new(f"{name}_{i}", KIT[name])
        o.location, o.rotation_euler, o.scale = (x, y, z), (0, 0, math.radians(yaw)), scale
        bpy.context.collection.objects.link(o)


CURB = 0.12  # sidewalk height


def store():
    p = Part("CornerStore")
    f, b = -8.0, -14.0  # front and back of the building
    door, left, right = (-0.75, 0.75, 0, 2.45), (-4.4, -1.15, 0.65, 2.45), (1.15, 4.4, 0.65, 2.45)
    p.wall(-5, 5, 0, 3.9, f - 0.25, f, [door, left, right], "BrickBrown")
    p.box(-5, -4.75, b, f - 0.25, 0, 4.0, "Brick")
    p.box(4.75, 5, b, f - 0.25, 0, 4.0, "Brick")
    p.box(-4.75, 4.75, b, b + 0.25, 0, 4.0, "Brick")
    for x0, x1, y0, y1 in ((-4.75, -4.72, b + 0.25, f - 0.25), (4.72, 4.75, b + 0.25, f - 0.25), (-4.72, 4.72, b + 0.25, b + 0.28)):
        p.box(x0, x1, y0, y1, 0, 3.1, "Plaster")
    p.box(-4.75, 4.75, b + 0.25, f - 0.25, -0.02, 0.012, "Lino")
    p.box(-4.75, 4.75, b + 0.25, f - 0.25, 3.0, 3.06, "Ceiling")
    p.box(-4.75, 4.75, b + 0.25, f - 0.25, 3.7, 3.8, "Asphalt")
    for x0, x1, _, _ in (left, right):  # windows
        p.box(x0 - 0.08, x1 + 0.08, f - 0.1, f + 0.13, 0.55, 0.66, "Concrete", 0.012)
        for a, c in ((x0, x0 + 0.06), (x1 - 0.06, x1), ((x0 + x1) / 2 - 0.025, (x0 + x1) / 2 + 0.025)):
            p.box(a, c, f - 0.17, f - 0.09, 0.66, 2.45, "MetalGreen", 0.006)
        for a, c in ((0.66, 0.72), (2.39, 2.45), (2.02, 2.06)):
            p.box(x0, x1, f - 0.17, f - 0.09, a, c, "MetalGreen", 0.006)
    for a, c in ((-0.75, -0.68), (0.68, 0.75)):
        p.box(a, c, f - 0.2, f - 0.06, 0, 2.45, "MetalGreen", 0.006)
    p.box(-0.75, 0.75, f - 0.2, f - 0.06, 2.38, 2.45, "MetalGreen", 0.006)
    # Door, propped open into the shop.
    for x0, x1, z0, z1 in ((0, 0.10, 0.03, 2.3), (0.93, 1.03, 0.03, 2.3), (0.1, 0.93, 0.03, 0.28), (0.1, 0.93, 2.18, 2.3), (0.1, 0.93, 0.98, 1.05)):
        p.box(-0.70, -0.655, f - 0.2 - x1, f - 0.2 - x0, z0, z1, "MetalGreen", 0.006)
    p.tube((-0.60, f - 1.08, 0.85), (-0.60, f - 1.08, 1.25), 0.013, "Chrome")
    # Sign board under the shingle canopy
    p.box(-3.4, 3.4, f, f + 0.12, 2.95, 3.6, "MetalGreen", 0.015)
    for z in (2.97, 3.55):
        p.box(-3.36, 3.36, f + 0.12, f + 0.135, z, z + 0.03, "Letters")
    p.text("SUNDIAL MARKET", 0, f + 0.135, 3.28, 0.5, "Letters", 0.02)
    for x in (-2.6, 0.9 + 1.7):  # ceiling lights
        for y in (-9.6, -12.0):
            p.box(x - 0.65, x + 0.65, y - 0.15, y + 0.15, 2.94, 3.0, "MetalWhite", 0.006)
            for d in (-0.07, 0.07):
                p.tube((x - 0.6, y + d, 2.93), (x + 0.6, y + d, 2.93), 0.02, "Tube", sides=10)
    p.done()

    g = Part("StoreGlass")
    for x0, x1 in ((left[0], left[1]), (right[0], right[1])):
        g.box(x0 + 0.05, x1 - 0.05, f - 0.135, f - 0.127, 0.70, 2.41, "Glass")
    g.done()

    n = Part("OpenSign")  # neon, hangs inside the window
    n.box(-0.42, 0.42, -0.03, -0.02, -0.2, 0.2, "Rubber", 0.004)
    n.text("OPEN", 0, 0.0, 0, 0.27, "NeonRed", 0.008)
    for a, c in (((-0.39, 0, -0.17), (0.39, 0, -0.17)), ((0.39, 0, -0.17), (0.39, 0, 0.17)), ((0.39, 0, 0.17), (-0.39, 0, 0.17)), ((-0.39, 0, 0.17), (-0.39, 0, -0.17))):
        n.tube(a, c, 0.009, "NeonBlue", sides=8)
    for x in (-0.3, 0.3):
        n.tube((x, -0.025, 0.2), (x, -0.025, 0.55), 0.003, "Chrome", sides=6)
    n.done()


def goods(p, x0, x1, y_front, depth, z, facing, room=0.34):
    """Fills one shelf level with a row of products."""
    x = x0 + 0.02
    while x < x1 - 0.12:
        kind, label, count = rnd.choice("bbcco"), rnd.randrange(32), rnd.randint(2, 4)
        w = {"b": rnd.uniform(0.13, 0.19), "c": 0.078, "o": 0.085}[kind]
        h = min(room, {"b": rnd.uniform(0.22, 0.31), "c": 0.12, "o": 0.27}[kind])
        for _ in range(count):
            if x + w > x1 - 0.02:
                break
            if rnd.random() > 0.06:  # a few gaps, like a real shop
                back = rnd.uniform(0.005, 0.035)
                y = y_front - facing * back
                y0, y1 = sorted((y, y - facing * min(depth - 0.05, 0.07 if kind == "b" else w)))
                if kind == "b":
                    p.box(x, x + w, y0, y1, z, z + h, "Labels", label=label)
                else:
                    c = (x + w / 2, (y0 + y1) / 2)
                    top = h if kind == "c" else h * 0.66
                    p.tube((*c, z), (*c, z + top), w / 2, "Labels", sides=14, label=label)
                    if kind == "o":
                        p.tube((*c, z + top), (*c, z + h * 0.88), w / 2, "MetalWhite", 0.016, 14)
                        p.tube((*c, z + h * 0.88), (*c, z + h), 0.017, "MetalRed", sides=10)
                    else:
                        p.tube((*c, z + top), (*c, z + top + 0.004), w / 2 * 0.93, "Chrome", sides=14)
            x += w + 0.008
        x += rnd.uniform(0.01, 0.05)


def props():
    p = Part("Shelf")  # two-sided aisle shelf, 2.4 m long
    p.box(-1.2, 1.2, -0.42, 0.42, 0, 0.12, "MetalDark", 0.008)
    p.box(-1.2, 1.2, -0.02, 0.02, 0.12, 1.55, "MetalWhite")
    for x in (-1.2, 0, 1.2):
        p.box(x - 0.02, x + 0.02, -0.04, 0.04, 0.1, 1.6, "MetalSteel", 0.004)
    for level, z in enumerate((0.12, 0.50, 0.88, 1.24)):
        d = 0.42 if level == 0 else 0.36
        p.box(-1.2, 1.2, -d, d, z, z + 0.022, "MetalWhite", 0.004)
        for s in (-1, 1):
            y0, y1 = sorted((s * d, s * (d + 0.008)))
            p.box(-1.19, 1.19, y0, y1, z - 0.012, z + 0.032, "MetalYellow")
            goods(p, -1.18, 1.18, s * (d - 0.01), 0.3, z + 0.022, s, 0.32)
    p.done()

    p = Part("DrinksFridge")  # 1.8 m, two doors, front faces +Y
    p.box(-0.9, 0.9, -0.7, -0.64, 0, 2.1, "MetalWhite", 0.01)
    for x0, x1 in ((-0.9, -0.84), (0.84, 0.9)):
        p.box(x0, x1, -0.64, 0, 0, 2.1, "MetalWhite", 0.01)
    p.box(-0.84, 0.84, -0.64, 0, 0, 0.22, "MetalDark", 0.01)
    p.box(-0.9, 0.9, -0.64, 0.03, 1.84, 2.1, "MetalBlue", 0.012)
    p.text("ICE COLD", 0, 0.035, 1.97, 0.18, "Letters", 0.006)
    for i in range(6):
        p.box(-0.8, 0.8, 0.0, 0.006, 0.05 + i * 0.026, 0.06 + i * 0.026, "Rubber")
    for z in (0.26, 0.64, 1.02, 1.40):
        p.box(-0.84, 0.84, -0.6, -0.08, z, z + 0.012, "Chrome")
        for y in (-0.12, -0.26):
            goods(p, -0.82, 0.82, y, 0.14, z + 0.012, 1, 0.30)
    p.tube((-0.8, -0.1, 1.80), (0.8, -0.1, 1.80), 0.018, "Tube", sides=8)
    for x0, x1 in ((-0.84, 0), (0, 0.84)):
        for a, c, e, g in ((x0, x0 + 0.045, 0.24, 1.84), (x1 - 0.045, x1, 0.24, 1.84), (x0, x1, 0.24, 0.29), (x0, x1, 1.79, 1.84)):
            p.box(a, c, -0.05, 0, e, g, "MetalDark", 0.005)
        p.box(x0 + 0.045, x1 - 0.045, -0.028, -0.022, 0.29, 1.79, "Glass")
    for x in (-0.08, 0.08):
        p.tube((x, 0.04, 0.85), (x, 0.04, 1.3), 0.012, "Chrome")
        for z in (0.88, 1.27):
            p.tube((x, 0, z), (x, 0.04, z), 0.008, "Chrome", sides=8)
    p.done()

    p = Part("Counter")  # customers stand on +Y
    p.box(-1.3, 1.3, -0.32, 0.3, 0.1, 0.92, "Wood", 0.008)
    p.box(-1.28, 1.28, -0.30, 0.26, 0, 0.1, "Rubber")
    p.box(-1.36, 1.36, -0.37, 0.38, 0.92, 0.97, "MetalGreen", 0.014)
    for x in (-0.86, 0, 0.86):
        p.box(x - 0.38, x + 0.38, 0.3, 0.315, 0.2, 0.84, "Wood", 0.01)
    p.box(0.62, 1.22, 0.02, 0.32, 0.97, 0.99, "MetalDark", 0.004)
    for row in range(3):  # candy rack
        p.box(0.62, 1.22, 0.02 + row * 0.1, 0.035 + row * 0.1, 0.97, 1.24 - row * 0.08, "MetalWhite", 0.003)
        for i in range(7):
            p.box(0.635 + i * 0.083, 0.705 + i * 0.083, 0.04 + row * 0.1, 0.075 + row * 0.1, 0.99, 1.20 - row * 0.08, "Labels", label=(i * 5 + row * 11) % 32)
    p.done()

    p = Part("CashRegister")  # clerk side is -Y
    p.box(-0.21, 0.21, -0.22, 0.2, 0, 0.11, "MetalDark", 0.01)
    p.box(-0.19, 0.19, -0.235, -0.22, 0.02, 0.09, "MetalSteel", 0.004)
    p.tube((0, -0.245, 0.055), (0, -0.235, 0.055), 0.012, "Chrome")
    p.box(-0.18, 0.18, -0.1, 0.18, 0.11, 0.21, "MetalWhite", 0.016)
    for i in range(5):
        for j in range(4):
            p.box(-0.15 + i * 0.045, -0.115 + i * 0.045, -0.085 + j * 0.042, -0.053 + j * 0.042, 0.208, 0.222, "MetalRed" if i == 4 else "MetalSteel", 0.003)
    p.box(-0.1, 0.1, 0.10, 0.17, 0.2, 0.36, "MetalWhite", 0.014)
    p.box(-0.08, 0.08, 0.17, 0.174, 0.27, 0.34, "Screen")
    p.box(-0.08, 0.08, 0.096, 0.10, 0.27, 0.34, "Screen")
    p.text("12.50", 0, 0.175, 0.305, 0.055, "NeonBlue", 0.001)
    p.done()

    p = Part("Hydrant")
    for a, c, r, r2 in ((0, 0.05, 0.16, 0.16), (0.05, 0.52, 0.105, 0.095), (0.52, 0.56, 0.13, 0.13), (0.72, 0.77, 0.03, 0.025)):
        p.tube((0, 0, a), (0, 0, c), r, "MetalRed", r2)
    p.ball((0, 0, 0.56), 0.115, "MetalRed", 1.35, detail=3)
    for d in ((1, 0), (-1, 0), (0, 1)):
        r = 0.065 if d == (0, 1) else 0.048
        p.tube((0, 0, 0.40), (d[0] * 0.15, d[1] * 0.16, 0.40), r * 0.85, "MetalRed")
        p.tube((d[0] * 0.14, d[1] * 0.15, 0.40), (d[0] * 0.18, d[1] * 0.19, 0.40), r, "MetalYellow", sides=8)
    p.done()

    p = Part("Dumpster")
    p.box(-0.95, 0.95, -0.6, 0.6, 0.14, 1.12, "MetalBlue", 0.015)
    p.box(-1.0, 1.0, -0.65, 0.65, 1.1, 1.18, "MetalBlue", 0.015)
    for x in (-0.7, -0.35, 0, 0.35, 0.7):
        for s in (-1, 1):
            y0, y1 = sorted((s * 0.59, s * 0.64))
            p.box(x - 0.035, x + 0.035, y0, y1, 0.16, 1.12, "MetalBlue", 0.008)
    for x0 in (-0.98, 0.02):
        p.box(x0, x0 + 0.96, -0.62, 0.66, 1.18, 1.215, "Rubber", 0.012)
        for k in range(3):
            p.box(x0 + 0.12 + k * 0.29, x0 + 0.22 + k * 0.29, -0.55, 0.58, 1.21, 1.23, "Rubber", 0.008)
    for x in (-0.8, 0.8):
        for y in (-0.45, 0.45):
            p.tube((x - 0.025, y, 0.08), (x + 0.025, y, 0.08), 0.08, "Rubber")
        p.box(x - 0.3 if x > 0 else x - 0.32, x + 0.32 if x > 0 else x + 0.3, -0.12, 0.12, 0.62, 0.74, "MetalBlue", 0.01)
    p.done()

    p = Part("TrashBags")
    for x, y, r in ((0, 0, 0.32), (0.48, 0.1, 0.27), (0.2, 0.36, 0.24)):
        p.ball((x, y, r * 0.72), r, "Bag", 0.82, 0.24, 4)
        p.tube((x, y, r * 1.42), (x + 0.02, y, r * 1.42 + 0.1), 0.025, "Bag", 0.06, 9)
    p.done()

    p = Part("Boxes")
    for x, y, z, w, d, h, a in ((0, 0, 0, 0.6, 0.45, 0.4, 4), (0.05, 0.02, 0.4, 0.45, 0.4, 0.3, -12), (0.62, 0.05, 0, 0.42, 0.42, 0.35, 21)):
        p.box(x - w / 2, x + w / 2, y - d / 2, y + d / 2, z, z + h, "Cardboard", 0.006, spin=a)
        p.box(x - 0.03, x + 0.03, y - d / 2 - 0.002, y + d / 2 + 0.002, z + h - 0.09, z + h + 0.002, "Letters", spin=a)
    p.done()

    p = Part("NewsBox")
    for x in (-0.17, 0.17):
        for y in (-0.14, 0.14):
            p.box(x - 0.018, x + 0.018, y - 0.018, y + 0.018, 0, 0.42, "MetalDark")
    p.box(-0.22, 0.22, -0.2, 0.2, 0.40, 1.02, "MetalYellow", 0.02)
    p.box(-0.18, 0.18, 0.2, 0.212, 0.5, 0.86, "MetalDark", 0.008)
    p.box(-0.15, 0.15, 0.212, 0.216, 0.53, 0.83, "Letters")
    p.text("DAILY DUST", 0, 0.203, 0.94, 0.066, "MetalDark", 0.003)
    p.box(0.02, 0.18, -0.1, 0.1, 1.02, 1.13, "MetalYellow", 0.012)
    p.done()

    p = Part("WallShelf")  # behind the counter, 3.6 m, front faces +Y
    for x in (-1.8, -0.6, 0.6, 1.8):
        p.box(x - 0.015, x + 0.015, -0.3, 0, 0.9, 2.35, "Wood", 0.004)
    p.box(-1.8, 1.8, -0.3, -0.29, 0.9, 2.35, "Wood")
    for z in (0.9, 1.26, 1.62, 1.98):
        p.box(-1.8, 1.8, -0.3, 0.01, z, z + 0.025, "Wood", 0.004)
        for x in (-1.8, -0.6, 0.6):
            goods(p, x + 0.02, x + 1.18, -0.02, 0.2, z + 0.025, 1, 0.30)
    p.box(-1.8, 1.8, -0.3, 0, 0.1, 0.9, "MetalWhite", 0.01)
    for x in (-1.2, 0, 1.2):
        p.box(x - 0.57, x + 0.57, 0, 0.012, 0.14, 0.86, "MetalGreen", 0.006)
        p.tube((x - 0.1, 0.03, 0.78), (x + 0.1, 0.03, 0.78), 0.008, "Chrome", sides=8)
    p.done()

    p = Part("Poster")  # shop poster, 0.6 x 0.8, front faces +Y
    p.box(-0.3, 0.3, 0, 0.004, 0, 0.8, "Letters")
    p.box(-0.27, 0.27, 0.004, 0.005, 0.03, 0.5, "MetalRed")
    p.text("2 FOR 1", 0, 0.005, 0.64, 0.17, "MetalDark", 0.001)
    p.text("ALL WEEK", 0, 0.006, 0.27, 0.115, "Letters", 0.001)
    p.done()

    p = Part("UtilityPole")
    p.tube((0, 0, 0), (0, 0, 9), 0.16, "Wood", 0.11)
    for z in (7.7, 8.5):
        p.box(-1.1, 1.1, -0.06, 0.06, z, z + 0.12, "Wood", 0.008)
        for x in (-1, -0.45, 0.45, 1):
            p.tube((x, 0, z + 0.12), (x, 0, z + 0.26), 0.035, "MetalDark", 0.025, 10)
    p.tube((0.32, 0.1, 6.2), (0.32, 0.1, 7.1), 0.2, "MetalSteel")
    p.done()

    p = Part("RoofAC")
    p.box(-0.6, 0.6, -0.45, 0.45, 0.1, 0.95, "MetalSteel", 0.02)
    for x in (-0.5, 0.5):
        p.box(x - 0.06, x + 0.06, -0.45, 0.45, 0, 0.1, "Rubber")
    for i in range(14):
        p.box(-0.52, 0.52, 0.45, 0.462, 0.2 + i * 0.048, 0.222 + i * 0.048, "MetalDark")
    p.tube((0, 0, 0.95), (0, 0, 1.0), 0.34, "MetalDark", sides=28)
    p.done()


def layout():
    put("Street", 0, 0)
    put("CornerStore", 0, 0, CURB)
    put("StoreGlass", 0, 0, CURB)
    put("OpenSign", 3.2, -8.3, CURB + 1.55)
    put("Counter", 0, -11.5, CURB)
    put("CashRegister", 0, -11.45, CURB + 0.97)
    for x in (-3.2, 3.2):
        put("Shelf", x, -10.1, CURB, 90)
        put("DrinksFridge", x * 1.0625, -13.0, CURB)
    put("WallShelf", 0, -13.42, CURB)
    put("Poster", 2.15, -13.715, CURB + 1.5)
    put("Poster", 1.62, -8.13, CURB + 0.8)
    put("RoofAC", -2.5, -11.0, CURB + 3.8)


# ---------- export ----------
MOST_MB = 95  # GitHub refuses files over 100 MB


def stars():
    """A shell of stars facing inward, 1 km out. TownSky.cpp makes it 40 times bigger and shows it at night."""
    own = np.random.default_rng(3)
    d = own.normal(size=(1800, 3))
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    verts, faces = [], []
    for v in d:
        a = np.cross(v, (0, 0, 1) if abs(v[2]) < 0.9 else (1, 0, 0))
        a /= np.linalg.norm(a)
        b, size = np.cross(v, a), 0.45 + 0.9 * own.random() ** 5  # few bright ones
        n = len(verts)
        verts += [tuple(v * 1000 + a * x * size + b * y * size) for x, y in ((-1, -1), (-1, 1), (1, 1), (1, -1))]
        faces.append((n, n + 1, n + 2, n + 3))
    mesh = bpy.data.meshes.new("SM_Stars")
    mesh.from_pydata(verts, [], faces)
    mesh.uv_layers.new(name="UVMap")
    mesh.materials.append(MATS["NightStar"][0])
    mesh.update()
    if mesh.polygons[0].normal.dot(mesh.polygons[0].center) > 0:
        mesh.flip_normals()
    KIT["Stars"] = mesh


def kit_file(name):
    """Which file a mesh is exported to. The town is too big for one."""
    if name.startswith("Ground_"):
        return "CityKitGround"
    if name.startswith("Houses_"):
        return "CityKitHouses" + ("West" if int(name.split("_")[1]) < 5 else "East")
    if name.startswith("Blocks_"):
        return "CityKitBlocks"  # ordinary shops, offices and works, by map square
    if name.startswith("Blocks"):
        return "CityKitLandmarks"
    if name.startswith(("Shop", "Jail")):
        return "CityKitInside"
    return "CityKit"  # houses, trees, cars, signs, props and downtown


def split_glass():
    """Takes the glass out of every mesh into one of its own. Unreal's fast way of drawing (Nanite) can't do glass, and one
    window would shut a whole building out of it."""
    clear = {m for m, _ in MATS.values() if m.surface_render_method == "BLENDED"}
    split = set()
    for name in sorted(KIT):
        mesh = KIT[name]
        slots = {i for i, m in enumerate(mesh.materials) if m in clear}
        if not slots or len(slots) == len(mesh.materials):
            continue
        for part, out in ((name + "Glass", True), (name, False)):
            bm = bmesh.new()
            bm.from_mesh(mesh)
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if (f.material_index in slots) != out], context="FACES")
            piece = mesh.copy()
            bm.to_mesh(piece)
            bm.free()
            for i in reversed(range(len(piece.materials))):
                if (i in slots) != out:
                    piece.materials.pop(index=i)
            piece.name = "SM_" + part
            KIT[part] = piece
        split.add(name)
    LAYOUT.extend([(name + "Glass", *rest) for name, *rest in LAYOUT if name in split])
    print(len(split), "meshes had their glass taken out")


def export():
    names = sorted(KIT)
    os.makedirs(os.path.join(ART, "Export"), exist_ok=True)
    for file in sorted({kit_file(n) for n in names}):
        for o in list(bpy.context.scene.objects):
            o.select_set(False)
        kit = []
        for n in names:  # one clean copy of each mesh at the origin
            if kit_file(n) != file:
                continue
            o = bpy.data.objects.new("SM_" + n, KIT[n])
            bpy.context.collection.objects.link(o)
            o.select_set(True)
            kit.append(o)
        path = os.path.join(ART, "Export", file + ".glb")
        bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_format="GLB", export_apply=False,
                                  export_tangents=False, export_yup=True, export_animations=False)
        for o in kit:
            bpy.data.objects.remove(o)
        size = os.path.getsize(path) / 1e6
        print(f"{file}.glb: {len(kit)} meshes, {size:.1f} MB")
        if size > MOST_MB:
            raise SystemExit(f"{file}.glb is too big for GitHub. Split it further in kit_file().")
    def number(v):
        return f"{float(f'{v:.3g}')}f"  # without the f, Windows warns about every line until the build fails
    lines = ["// Made by Art/Source/build_kit.py. Do not edit by hand.", "// mesh, X, Y, Z (Unreal units), yaw, scale X, Y, Z"]
    lines += [f'{{TEXT("SM_{n}"), {x * 100:.1f}f, {-y * 100 + 0.0:.1f}f, {z * 100:.1f}f, {-a + 0.0:.1f}f, {number(s[0])}, {number(s[1])}, {number(s[2])}}},' for n, x, y, z, a, s in LAYOUT]
    with open(os.path.join(ROOT, "Source", "CrimeTown", "World", "CityKitLayout.inl"), "w") as f:
        f.write("\n".join(lines) + "\n")
    # Solid boxes: center and size, in Unreal units.
    solid = ["// Made by Art/Source/build_kit.py. Do not edit by hand.", "// center X, Y, Z, size X, Y, Z, and whether you can see through it"]
    solid += [f"{{{(a + b) * 50:.0f}.f, {-(c + d) * 50 + 0.0:.0f}.f, {(e + g) * 50:.0f}.f, {(b - a) * 100:.0f}.f, {(d - c) * 100:.0f}.f, {(g - e) * 100:.0f}.f, {'true' if clear else 'false'}}},"
              for boxes, clear in ((antigo.SOLID, False), (antigo.GLASS, True)) for a, b, c, d, e, g in boxes]
    with open(os.path.join(ROOT, "Source", "CrimeTown", "World", "CityKitSolid.inl"), "w") as f:
        f.write("\n".join(solid) + "\n")
    # Houses people live in. The number comes from the position, so saved games still find the house after the town is rebuilt.
    homes, used = ["// Made by Art/Source/build_kit.py. Do not edit by hand.", "// number, middle X, Y, front X, Y (Unreal units)"], set()
    for x, y, front_x, front_y in sorted(antigo_town.HOMES):
        number = round(x + 2500) * 8000 + round(y + 2500)
        while number in used:
            number += 1
        used.add(number)
        homes.append(f"{{{number}, {x * 100:.0f}.f, {-y * 100 + 0.0:.0f}.f, {front_x * 100:.0f}.f, {-front_y * 100 + 0.0:.0f}.f}},")
    with open(os.path.join(ROOT, "Source", "CrimeTown", "World", "CityKitHouses.inl"), "w") as f:
        f.write("\n".join(homes) + "\n")
    print(sum(len(q.vertices) - 2 for n in names for q in KIT[n].polygons), "triangles in total")
    for n in names:
        print(f"SM_{n}: {sum(len(q.vertices) - 2 for q in KIT[n].polygons)} triangles, {len(KIT[n].materials)} materials")


# ---------- previews ----------
VIEWS = {  # camera position, look-at, lens, exposure
    "main_street": ((-70, 4.0, 2.2), (0, 3.2, 4.2), 30, 0.0),
    "market": ((-10.5, 7.5, 1.75), (3, -8.5, 4.0), 24, 0.0),
    "north_800": ((-92, -3.0, 1.8), (-84, 17.6, 4.4), 20, 0.0),
    "south_800": ((-112, 12.5, 1.8), (-114, -8, 4.4), 20, 0.2),
    "bank": ((76, -1.5, 1.8), (100, 17, 5.2), 24, 0.0),
    "south_700": ((50, 12.5, 1.8), (44, -8, 4.6), 20, 0.2),
    "from_above": ((-330, -420, 300), (60, 60, 0), 24, 0.0),
    "side_street": ((-330, -512, 2.0), (-420, -440, 3), 24, 0.0),
    "real_blocks": ((-520, -560, 70), (-400, -430, 0), 28, 0.0),
    "neighborhood": ((-483.9, 221.9, 2.3), (-484.6, 311.9, 5.2), 20, 0.0),
    "gas_station": ((395, 2272, 2.0), (367, 2255, 3.4), 24, 0.0),
    "lake": ((330, 60, 40), (560, 210, 0), 24, 0.0),
    "museum": ((133, -268, 1.8), (98, -268, 5), 24, 0.0),
    "courthouse": ((-24, 374, 2), (-98, 390, 8), 24, 0.3),
    "farm_store": ((455, 3020, 7), (570, 3037, 7), 24, 0.2),
    "highway_45": ((235, 1880, 190), (560, 2700, 0), 24, 0.0),
    "hospital": ((1178, 84, 6), (1140, 165, 5), 22, 0.0),
    "high_school": ((-1728, -862, 5), (-1692, -790, 5), 22, 0.0),
    "stone_church": ((-9, -147, 2.2), (-46, -129, 5.5), 24, 0.2),
    "wood_church": ((755, 468, 2), (729, 449, 7.5), 18, 0.0),
    "brick_church": ((545, -150, 2.2), (534, -185, 13), 18, 0.0),
    "aframe_church": ((343, 1378, 3), (327, 1412, 6), 24, 0.0),
    "middle_school": ((-20, -452, 3), (-40, -408, 6.5), 20, 0.0),
    "library": ((-36, 77, 3), (0, 95, 4), 20, 0.0),
    "post_office": ((-33, -139, 2.2), (-5, -126, 4), 22, 0.0),
    "fairgrounds": ((585, 1412, 14), (632, 1500, 3), 20, 0.0),
    "value_barn": ((1395, 2362, 9), (1355, 2290, 4), 22, 0.0),
    "plaza": ((640, 2375, 9), (595, 2308, 3), 20, 0.0),
    "outfitter": ((463, 2909, 5), (512, 2899, 4), 20, 0.0),
    "bowling": ((562, 1222, 5), (537, 1261, 4), 20, 0.0),
    "crossroads": ((882, 2415, 8), (912, 2446, 0), 22, 0.0),
    "motel": ((1177, 2262, 3.0), (1132, 2222, 3.6), 22, 0.0),
    "lake_park": ((728, 230, 3.5), (712, 185, 0.5), 20, 0.0),
    "picnic_shelter": ((410, 680, 4), (380, 706, 2), 20, 0.0),
    "tennis": ((-1450, -975, 9), (-1480, -930, 0), 20, 0.0),
    "care_home": ((1608, 818, 7), (1572, 775, 2), 20, 0.0),
    "glove_works": ((440, 250, 24), (530, 345, 2), 22, 0.0),
    "feed_mill": ((-162, -664, 6), (-150, -735, 8), 22, 0.0),
    "truck_terminal": ((122, 2702, 12), (50, 2655, 0), 22, 0.0),
    "foundry": ((-352, 1470, 9), (-388, 1550, 5), 22, 0.0),
    "dairy": ((-655, 1352, 6), (-705, 1318, 3), 22, 0.0),
    "shop_row": ((-10, 2270, 5), (18, 2296, 2), 22, 0.0),
    "stadium": ((-1640, -1110, 40), (-1750, -1000, 0), 22, 0.0),
    "whole_town": ((-900, -3300, 2700), (-100, 560, 0), 25, 0.0),
    "diner": ((65.0, 18.9, 1.8), (60.5, 28, 1.2), 16, 0.6),
    "bank_inside": ((44.3, 23, 1.9), (34, 30, 1.2), 16, 0.6),
    "jewelry_store": ((-101.4, -17.5, 1.9), (-104.5, -9, 1.0), 16, 0.6),
    "pool_hall": ((-90.5, 20, 1.9), (-93.5, 30, 0.9), 16, 1.2),
    "jail": ((3302, -2992.5, 1.9), (3297, -3006, 1.4), 16, 0.6),
    "cell_house": ((3281, -3308, 1.9), (3306, -3319, 2.3), 16, 0.6),
    "prison": ((3360, -3222, 34), (3300, -3300, 0), 24, 0.0),
    "fire_station": ((-206.4, 170.1, 6), (-216.4, 200.1, 2.5), 20, 0.0),
    "police_station": ((-58.6, 478.3, 5), (-76.6, 450.3, 2.5), 20, 0.0),
    "college": ((1430.0, -1402.5, 8), (1467.6, -1384.6, 2.5), 20, 0.0),
    "dairy_farm": ((-1620.0, 1372.0, 13), (-1660.0, 1330.0, 2), 22, 0.0),
    "milking_parlor": ((-1648.0, 1339.0, 1.9), (-1648.0, 1324.0, 1.3), 16, 0.6),
    "cattle_yard": ((-469.0, 2092.0, 12), (-495.0, 2130.0, 1), 22, 0.0),
    "potato_farm": ((-1929.0, 979.0, 10), (-1885.0, 975.0, 2.5), 18, 0.0),
    "saw_shed": ((-216.0, 1738.0, 9), (-190.0, 1712.0, 2), 22, 0.0),
    "inside": ((0.25, -8.75, 1.8), (-0.75, -13.2, 1.2), 19, 1.2),
}


def glow_through():
    """Lets light through the leaves in previews. Unreal needs its own Two Sided Foliage setting for this."""
    for name in ("Grass", "Field", "Turf", "ForestFloor", "Gravel", "Road", "Lot", "Concrete"):  # rough ground has next to no shine
        MATS[name][0].node_tree.nodes["Principled BSDF"].inputs["Specular IOR Level"].default_value = 0.08
    for name in ("Leaves", "LeavesDark", "LeavesRed", "Needles", "NeedlesPine"):
        nt = MATS[name][0].node_tree
        body, out = nt.nodes["Principled BSDF"], nt.nodes["Material Output"]
        color, alpha = body.inputs["Base Color"].links[0].from_socket, body.inputs["Alpha"].links[0].from_socket
        thin, both, hole, clear = nt.nodes.new("ShaderNodeBsdfTranslucent"), nt.nodes.new("ShaderNodeMixShader"), nt.nodes.new("ShaderNodeMixShader"), nt.nodes.new("ShaderNodeBsdfTransparent")
        nt.links.remove(body.inputs["Alpha"].links[0])
        body.inputs["Alpha"].default_value = 1
        nt.links.new(color, thin.inputs[0])
        both.inputs[0].default_value = 0.45
        nt.links.new(body.outputs[0], both.inputs[1])
        nt.links.new(thin.outputs[0], both.inputs[2])
        nt.links.new(alpha, hole.inputs[0])
        nt.links.new(clear.outputs[0], hole.inputs[1])
        nt.links.new(both.outputs[0], hole.inputs[2])
        nt.links.new(hole.outputs[0], out.inputs["Surface"])


def render(view, width=1600, samples=64):
    scene = bpy.context.scene
    pos, at, lens, exposure = VIEWS[view]
    for o in [o for o in scene.objects if o.type in ("LIGHT", "CAMERA")]:
        bpy.data.objects.remove(o)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    cam.location, cam.data.lens, cam.data.clip_end = pos, lens, 12000
    cam.rotation_euler = (Vector(at) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    sun.data.energy, sun.data.angle, sun.data.color = 5.2, math.radians(0.6), (1.0, 0.92, 0.80)
    sun.rotation_euler = Vector((0.82, -0.45, -0.80)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(sun)
    world = bpy.data.worlds.new("Sky")
    world.use_nodes = True
    nt = world.node_tree
    sky, coord, turn = nt.nodes.new("ShaderNodeTexEnvironment"), nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeMapping")
    sky.image = bpy.data.images.load(os.path.join(HERE, "textures", "T_Sky_BC.jpg"), check_existing=True)
    turn.inputs["Rotation"].default_value[2] = math.radians(29)
    nt.links.new(coord.outputs["Generated"], turn.inputs[0])
    nt.links.new(turn.outputs[0], sky.inputs[0])
    rich, path, power = nt.nodes.new("ShaderNodeHueSaturation"), nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeMapRange")
    rich.inputs["Saturation"].default_value = 1.4
    nt.links.new(sky.outputs[0], rich.inputs["Color"])
    nt.links.new(rich.outputs[0], nt.nodes["Background"].inputs[0])
    power.inputs["To Min"].default_value, power.inputs["To Max"].default_value = 1.6, 1.35  # lights the scene, then what the camera sees
    nt.links.new(path.outputs["Is Camera Ray"], power.inputs["Value"])
    nt.links.new(power.outputs[0], nt.nodes["Background"].inputs[1])
    scene.world = world
    # Soft fill where the ceiling tubes are, so the shop interior renders cleanly.
    for x in (-2.6, 2.6):
        for y in (-9.6, -12.0):
            a = bpy.data.objects.new("Fill", bpy.data.lights.new("Fill", "AREA"))
            a.data.shape, a.data.size, a.data.size_y, a.data.energy, a.data.color = "RECTANGLE", 1.2, 0.3, 45, (1, 0.93, 0.82)
            a.location = (x, y, CURB + 2.88)
            scene.collection.objects.link(a)
    for name, x, y, z, yaw, _ in LAYOUT:  # the same in the other shops and in the cells
        if name in ("ShopTube", "ShopPendant") and math.dist((x, y), pos[:2]) < 45:
            tube = name == "ShopTube"
            a = bpy.data.objects.new("Fill", bpy.data.lights.new("Fill", "AREA"))
            a.data.shape, a.data.size, a.data.size_y, a.data.energy, a.data.color = "RECTANGLE", 1.2 if tube else 0.25, 0.3, 70 if tube else 40, (1, 0.93, 0.82)
            a.location, a.rotation_euler = (x, y, z - (0.12 if tube else 0.88)), (0, 0, math.radians(yaw))
            scene.collection.objects.link(a)
    scene.render.engine = "CYCLES"
    c = scene.cycles
    c.samples, c.use_adaptive_sampling, c.adaptive_threshold, c.use_denoising = samples, True, 0.03, True
    c.max_bounces, c.transparent_max_bounces, c.sample_clamp_indirect = 6, 24, 4
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = exposure
    scene.render.resolution_x, scene.render.resolution_y = width, width * 9 // 16
    scene.render.filepath = os.path.join(ART, "Previews", view + ".jpg")
    scene.render.image_settings.file_format, scene.render.image_settings.quality = "JPEG", 90
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    make_materials()
    antigo.materials(textured, plain)
    antigo_shops.materials(textured, plain)
    antigo_jail.materials(textured, plain)
    antigo_jobs.materials(textured, plain)
    antigo_halls.materials(textured, plain)
    antigo_town.materials(textured, plain, leafy, picture)
    antigo_homes.materials(textured, plain)
    antigo_civic.materials(textured, plain)
    antigo_parks.materials(textured, plain)
    MATS["Wire"][0].use_backface_culling = False
    store()
    props()
    antigo.street(Part)
    layout()
    antigo.buildings(Part, put)
    antigo_shops.shops(Part, put, KIT)
    antigo_jail.build(Part, put)
    stars()
    antigo_town.town(Part, KIT, MATS, put)  # first, because downtown uses its trees
    antigo_civic.build(Part, put, KIT, MATS)
    antigo_works.build(antigo_civic.site_class(Part), put)
    antigo_stores.build(antigo_civic.site_class(Part), put)
    antigo_parks.build(antigo_civic.site_class(Part), put)
    antigo_jobs.build(Part, put)
    antigo_halls.build(Part, put)
    antigo.furniture(Part, put)
    for name, x, y, z, yaw, a, b, c in antigo_civic.tidy_spots(antigo_town.SPOTS):  # last, once every building has said what to keep clear
        put(name, x, y, z, yaw, (a, b, c))
    split_glass()
    export()
    glow_through()
    # Any number of view names, then optional width and samples.
    size = [int(a) for a in sys.argv[1:] if a.isdigit()]
    views = [a for a in sys.argv[1:] if not a.isdigit()]
    if views:
        stage([VIEWS[v][0] for v in views], 1100 if len(views) < 5 else 450)
    for view in views:
        render(view, *size)
