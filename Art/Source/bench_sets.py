"""The mini-game stages for bench.py: what each one is made of and what moves. Lengths are centimeters, x right, y away, z up."""
import math
import random
import bmesh


def materials():
    from build_kit import plain, textured
    # ("Bench" keeps these apart from the town's own materials, and out of the weathering.)
    for name, texture, tile, tint in (
            ("Steel", "Brushed", 0.22, None), ("Dark", "Brushed", 0.22, (0.20, 0.205, 0.215)), ("Mid", "Brushed", 0.22, (0.45, 0.46, 0.48)),
            ("Brass", "Brushed", 0.22, (1.0, 0.72, 0.33)), ("Copper", "Brushed", 0.22, (1.0, 0.50, 0.32)),
            ("Green", "PaintedMetal", 0.9, (0.10, 0.17, 0.145)), ("Gray", "PaintedMetal", 0.7, (0.42, 0.44, 0.46)), ("Safe", "PaintedMetal", 0.6, (0.13, 0.15, 0.165)),
            ("Cream", "PaintedMetal", 0.8, (0.95, 0.90, 0.76)), ("Yellow", "PaintedMetal", 0.8, (1.0, 0.62, 0.09)), ("Red", "PaintedMetal", 0.8, (0.72, 0.09, 0.06)),
            ("Blue", "PaintedMetal", 0.8, (0.10, 0.24, 0.42)), ("White", "PaintedMetal", 0.9, (1.0, 1.0, 1.0)),
            ("Table", "Wood", 0.75, (1.0, 0.95, 0.9)), ("Pine", "Grain", 0.5, (1.0, 0.92, 0.78)), ("Oak", "Grain", 0.4, (0.75, 0.52, 0.34)), ("Walnut", "Grain", 0.35, (0.42, 0.25, 0.16)),
            ("Skin", "Skin", 0.16, None), ("Burlap", "Weave", 0.10, (0.72, 0.55, 0.33)), ("Shirt", "Weave", 0.14, (0.30, 0.38, 0.46)), ("Gauze", "Weave", 0.10, (1.0, 1.0, 1.0)),
            ("Dirt", "Dirt", 0.5, None), ("Turf", "Grass", 0.5, (0.8, 0.8, 0.8)), ("Sand", "Dirt", 0.25, (1.9, 2.05, 2.0)),
            ("Lino", "Lino", 0.8, None), ("Plaster", "Plaster", 0.9, None), ("Paint", "Plaster", 1.4, (0.75, 0.98, 1.15)), ("Shingle", "Shingle", 0.55, (0.34, 0.34, 0.37)),
            ("Bark", "Bark", 0.6, None), ("Straw", "Grain", 0.06, (1.0, 0.83, 0.42))):
        textured("Bench" + name, texture, tile, tint)
    for name, color, rough, metal, glow, alpha in (
            ("Black", (0.012, 0.012, 0.013), 0.42, 0, 0, 1), ("Rubber", (0.02, 0.02, 0.021), 0.75, 0, 0, 1), ("Concrete", (0.30, 0.30, 0.285), 0.45, 0, 0, 1), ("Fiberglass", (0.86, 0.36, 0.42), 0.95, 0, 0, 1), ("Bone", (0.80, 0.76, 0.66), 0.5, 0, 0, 1),
            ("Ivory", (0.88, 0.86, 0.80), 0.35, 0, 0, 1), ("Ink", (0.02, 0.02, 0.022), 0.5, 0, 0, 1), ("Paper", (0.90, 0.88, 0.82), 0.8, 0, 0, 1), ("Card", (0.72, 0.53, 0.33), 0.85, 0, 0, 1),
            ("RedPlastic", (0.62, 0.03, 0.02), 0.35, 0, 0, 1), ("Orange", (1.0, 0.20, 0.02), 0.4, 0, 0, 1), ("GreenBoard", (0.012, 0.12, 0.06), 0.35, 0, 0, 1),
            ("Chrome", (0.85, 0.86, 0.88), 0.12, 1, 0, 1), ("Milk", (0.92, 0.90, 0.84), 0.28, 0, 0, 1), ("Blood", (0.22, 0.008, 0.006), 0.22, 0, 0, 1), ("Flesh", (0.42, 0.06, 0.045), 0.3, 0, 0, 1),
            ("Bud", (0.12, 0.22, 0.045), 0.9, 0, 0, 1), ("BudLight", (0.26, 0.36, 0.10), 0.9, 0, 0, 1), ("Potato", (0.42, 0.27, 0.13), 0.8, 0, 0, 1), ("Meat", (0.24, 0.09, 0.045), 0.38, 0, 0, 1),
            ("Mud", (0.055, 0.034, 0.018), 0.35, 0, 0, 1), ("Dung", (0.075, 0.05, 0.022), 0.6, 0, 0, 1), ("Rust", (0.33, 0.10, 0.03), 0.9, 0.2, 0, 1), ("Water", (0.30, 0.45, 0.50), 0.05, 0, 0, 0.45),
            ("GlowRed", (1.0, 0.035, 0.02), 0.4, 0, 4, 1), ("GlowGreen", (0.05, 0.9, 0.16), 0.4, 0, 3, 1), ("GlowAmber", (1.0, 0.36, 0.03), 0.4, 0, 3.5, 1), ("Molten", (1.0, 0.16, 0.012), 0.5, 0, 5, 1),
            ("Lcd", (0.42, 0.50, 0.36), 0.25, 0, 0.25, 1), ("Film", (0.02, 0.05, 0.08), 0.2, 0, 0.3, 1), ("FilmBone", (0.72, 0.88, 0.96), 0.3, 0, 0.7, 1), ("Flame", (1.0, 0.24, 0.02), 0.5, 0, 6, 1), ("FlameHot", (1.0, 0.58, 0.12), 0.5, 0, 10, 1),
            ("Glass", (0.85, 0.93, 0.95), 0.04, 0, 0, 0.16), ("Bag", (0.92, 0.95, 0.97), 0.12, 0, 0, 0.22), ("Off", (0.10, 0.02, 0.02), 0.3, 0, 0, 1)):
        plain("Bench" + name, color, rough, metal, glow, alpha)


def build(bench):
    globals().update({k: getattr(bench, k) for k in ("Prop", "stage", "piece", "turn", "move", "grow", "show")})
    for make in (locks, safes, wires, fills, swings, floors, papers):
        make()


def M(name):
    return "Bench" + name


def screw(p, x, y, z, r=0.42, mat="Steel", spin=30):
    """A round-headed screw facing you."""
    p.lathe([(r, 0), (r, 0.08), (r * 0.8, 0.2), (0, 0.26)], M(mat), (x, y, z), (90, 0, 0), 24)
    p.block(x, y - 0.24, z, r * 1.4, 0.06, r * 0.26, M("Black"), 0, turn=(0, spin, 0))


# ---------- locks and dials ----------
def locks():
    p = Prop("Door")
    p.block(0, 2.2, 0, 92, 4.4, 130, M("Green"), 0)
    for x0, x1, z0, z1 in ((-38, -9, -52, -7), (-38, -9, 9, 60)):  # raised panels
        p.block((x0 + x1) / 2, 0.2, (z0 + z1) / 2, x1 - x0, 1.0, z1 - z0, M("Green"), 0.9)
        p.block((x0 + x1) / 2, -0.2, (z0 + z1) / 2, x1 - x0 - 5, 1.0, z1 - z0 - 5, M("Green"), 0.9)
    p.block(17.6, 1.5, 0, 1.2, 4.6, 130, M("Dark"), 0.2)
    p.block(38, 3.6, 0, 39, 4.4, 130, M("Cream"), 0.4)
    p.block(20.6, 1.4, 0, 4.4, 2.4, 130, M("Cream"), 0.5)
    p.lathe([(3.3, 0), (3.3, 0.35), (2.9, 0.7), (1.25, 0.9), (1.15, 3.2), (1.7, 3.6), (2.55, 4.3), (2.85, 5.3), (2.65, 6.3), (1.8, 6.9), (0, 7.05)], M("Brass"), (5, 0, -13), (90, 0, 0))
    p.done()
    p = Prop("LockRing")
    p.lathe([(3.4, 0), (3.4, 0.5), (3.15, 0.95), (2.75, 1.5), (2.55, 1.6), (1.62, 1.6), (1.56, 1.5), (1.56, 0.2)], M("Brass"), turn=(90, 0, 0), sides=96)
    p.done()
    p = Prop("LockPlug")
    # The face is two halves around the keyway, with the slot itself dark behind it.
    p.disc(1.5, 0.3, M("Ink"), (0, -0.9, 0), sides=48)
    slot = [(-0.17, 1.02), (0.17, 1.02), (0.17, 0.55), (0.34, 0.4), (0.34, 0.12), (0.15, -0.02), (0.15, -0.9), (-0.15, -0.9), (-0.15, -0.35), (-0.32, -0.5), (-0.32, -0.72)]
    slot = [(-0.17, 1.02), (0.17, 1.02), (0.17, 0.5), (0.36, 0.38), (0.36, 0.1), (0.17, 0.0), (0.17, -0.92), (-0.17, -0.92), (-0.17, 0.62)]
    ring = [(1.5 * math.cos(math.radians(a)), 1.5 * math.sin(math.radians(a))) for a in range(90, 451, 6)]
    outline = [(0.0, 1.5)] + [(x, z) for x, z in ring[1:-1]] + [(0.0, 1.5)]
    keyed(p, 1.5, slot, 0.36, M("Brass"), (0, -1.2, 0))
    p.done()
    p = Prop("Pick")
    p.cord([(0, 1.0, 0.55), (0, 0.5, 0.42), (0, -0.4, 0.4), (0, -2.0, 0.4), (0, -9.0, 0.4)], 0.1, M("Steel"), 10, 5)
    p.block(0, -13.2, 0.4, 0.75, 8.4, 0.95, M("Black"), 0.3)
    p.block(0, -9.1, 0.4, 0.5, 0.6, 0.7, M("Steel"), 0.1)
    p.done()
    p = Prop("Wrench")
    p.cord([(0, 0.6, -0.78), (0, -0.9, -0.78), (0, -1.35, -1.0), (0.05, -1.5, -1.7), (0.35, -1.7, -8.8)], 0.13, M("Steel"), 8, 6)
    p.block(0.42, -1.75, -11.4, 0.62, 0.34, 5.6, M("RedPlastic"), 0.12, turn=(0, -2.5, 0))
    p.done()
    stage("PickLock", (-15, -40, 11), (0.9, -1, -1.5), [
        piece("Door"), piece("LockRing"),
        piece("LockPlug", (0, 0, 0), (0, 0, 0), turn("Give", "Y", 0, 90)),
        piece("Wrench", (0, 0, 0), (0, 0, 0), turn("Give", "Y", 0, 90)),
        piece("Pick", (0, -1.0, 0), (14, 0, -16), turn("Dial", "Y", -72, 72), turn("Act", "X", 0, 5)),
    ], fov=36)

    gauge(12)
    p = Prop("Knob")
    p.lathe([(3.1, 0), (3.1, 0.35), (2.5, 0.5), (2.4, 2.2), (2.15, 2.5), (0, 2.6)], M("Black"), turn=(90, 0, 0), sides=24)
    p.block(0, -2.45, 1.35, 0.32, 0.5, 1.9, M("Ivory"), 0.1)
    p.done()
    p = Prop("FurnacePanel")
    p.block(0, 2, 0, 80, 4, 60, M("Safe"), 0.3)
    p.block(-15.5, -0.6, 0.5, 24, 1.4, 21, M("Mid"), 0.5)
    p.block(-15.5, -1.0, 0.5, 19.5, 1.2, 16.5, M("Molten"), 0.3)
    for i in range(6):
        p.block(-24 + 3.4 * i, -1.7, 0.5, 0.9, 1.0, 17.5, M("Dark"), 0.25)
    for x in (-26, -5):
        for z in (-8.7, 9.7):
            screw(p, x, -1.3, z, 0.6)
    for z in (-17, 18):
        p.cord([(-40, -2.6, z), (40, -2.6, z)], 1.3, M("Copper"), 20, 2)
        for x in (-22, 4, 27):
            p.block(x, -1.4, z, 1.6, 3.6, 3.6, M("Mid"), 0.3)
    p.words("COLD", (3.6, -0.06, -11.5), 1.1, M("Ivory"))
    p.words("HOT", (18.6, -0.06, -11.5), 1.1, M("Ivory"))
    p.done()
    stage("SetFurnace", (-9, -72, 8), (-0.5, 0, -1.6), [
        piece("FurnacePanel"), piece("Gauge", (11, 0, 5.2)), piece("Needle", (11, -1.9, 5.2), (0, 0, 0), turn("Give", "Y", -120, 120)),
        piece("Knob", (11, 0, -8.8), (0, 0, 0), turn("Dial", "Y", -135, 135)),
    ], fov=38, light=(1.0, 0.82, 0.62))

    p = Prop("SawBench")
    p.block(0, 6, -13.5, 90, 40, 3, M("Mid"), 0.3)
    p.block(0, -13.4, -22, 90, 2, 15, M("Yellow"), 0.4)
    p.block(-9, 6, -11.8, 1.2, 38, 0.5, M("Ink"), 0)
    p.block(21, 4, -9.6, 5, 38, 5, M("Yellow"), 0.5)
    for i in range(21):
        p.block(-7 + i * 1.2, -11.9, -11.96, 0.14, 1.6 if i % 5 else 3.0, 0.1, M("Ink"), 0)
    p.block(0, 40, 6, 120, 4, 70, M("Safe"), 0.2)
    p.done()
    p = Prop("SawBlade")
    teeth = []
    for i in range(48):
        a, b = math.tau * i / 48, math.tau * (i + 0.62) / 48
        teeth += [(19.5 * math.cos(a), 19.5 * math.sin(a)), (17.9 * math.cos(b), 17.9 * math.sin(b))]
    p.sheet(teeth, 0.32, M("Steel"), bevel=0)
    p.disc(5.2, 0.7, M("Dark"), (0, -0.3, 0))
    p.done()
    stage("SetSaw", (6, -72, 25), (3, 0, -5), [
        piece("SawBench"), piece("SawBlade", (-9, 6, -13), (0, 0, 90), turn("Wave", "Y", 0, 7)),
        piece("Gauge", (12.5, 0, 1), size=0.9), piece("Needle", (12.5, -1.7, 1), (0, 0, 0), turn("Give", "Y", -120, 120), size=0.9),
        piece("Knob", (0, -14.4, -20), (0, 0, 0), turn("Dial", "Y", -135, 135)),
    ], fov=42)

    p = Prop("Cabinet")
    p.block(0, 12, 0, 62, 26, 44, M("Oak"), 0.4)
    for x in (-15.6, 15.6):
        p.block(x, -1.6, 0, 29.6, 1.8, 41, M("Oak"), 0.4)
        p.block(x, -2.3, 0, 20, 1.0, 31, M("Walnut"), 0.6)
        p.cord([(x * 0.22, -2.6, -11), (x * 0.22, -5, -10.4), (x * 0.22, -5, -4.6), (x * 0.22, -2.6, -4)], 0.45, M("Chrome"), 12, 5)
    p.done()
    p = Prop("Level")
    p.block(0, 0, 0, 38, 2.6, 5.2, M("Yellow"), 0.35)
    p.block(0, 0, 0, 34, 2.8, 2.6, M("Dark"), 0.3)
    p.block(0, 0.4, 0.3, 9, 2.8, 3.4, M("Lcd"), 0.3)
    for x in (-16.2, 16.2):
        p.disc(1.2, 0.3, M("Ink"), (x, -1.2, 0))
    p.done()
    p = Prop("LevelVial")
    p.cord([(-3.9, 0, 0), (0, 0, 0.18), (3.9, 0, 0)], 0.95, M("Glass"), 20, 6)
    for x in (-1.45, 1.45):
        p.lathe([(0.98, -0.07), (1.0, -0.07), (1.0, 0.07), (0.98, 0.07)], M("Ink"), (x, 0, 0.12), (0, 90, 0), 32)
    p.done()
    p = Prop("LevelBubble")
    p.lump((0, 0, 0), 1.0, M("GlowGreen"), (1.2, 0.5, 0.5))
    p.done()
    p = Prop("KitchenWall")
    p.block(0, 30, 0, 200, 4, 120, M("Plaster"), 0)
    p.block(0, 27.4, 20, 200, 2, 7, M("Pine"), 0.2)
    p.done()
    stage("HangCabinets", (-10, -92, 26), (0, 0, 7), [
        piece("KitchenWall"), piece("Cabinet", (0, 0, -6), (0, -5, 0), turn("Give", "Y", 0, 5)),
        piece("Level", (0, -0.4, 24.7), (0, 0, 0), on=1), piece("LevelVial", (0, -1.15, 0.3), on=2),
        piece("LevelBubble", (-2.6, -1.45, 0.62), (0, 0, 0), move("Give", "X", 0, 2.6), on=2),
        piece("Knob", (25.6, -1.5, 25.5), (0, 0, 0), turn("Dial", "Y", -135, 135), size=0.62),
    ], fov=42)

    p = Prop("LightBox")
    p.block(0, 2, 0, 76, 4, 54, M("Gray"), 0.6)
    p.block(0, -0.2, 0, 66, 1, 46, M("Black"), 0.4)
    p.block(0, -0.75, 0, 62, 0.4, 43, M("Film"), 0.05)
    for x in (-24, 24):
        p.block(x, -1.4, 22.4, 7, 1.6, 2.2, M("Chrome"), 0.3)
    # The heel of the hand and its fingers, faint.
    p.done()
    p = Prop("BoneNear")
    bone(p, (0, 0, 0), 20, -1)
    p.done()
    p = Prop("BoneFar")
    bone(p, (0, 0, 0), 20, 1)
    hand(p)
    p.done()
    p = Prop("PullStrap")
    p.block(0, 0, 0, 1.6, 0.5, 9, M("Orange"), 0.2)
    p.sheet([(-2.4, 4.5), (2.4, 4.5), (0, 8.2)], 0.5, M("Orange"), (0, 0.25, 0))
    p.done()
    stage("SetBone", (0, -58, 0), (0, 0, 0), [
        piece("LightBox"), piece("BoneNear", (-2.2, -1.2, 1)),
        piece("BoneFar", (3.4, -1.2, -1.8), (0, -11, 0), turn("Give", "Y", 0, 11), move("Give", "X", 0, -4.0), move("Give", "Z", 0, 2.8)),
        piece("PullStrap", (1.5, -3, 10.5), (0, 0, 0), turn("Dial", "Y", 90 - 60, 90 + 60)),
    ], fov=40, light=(0.7, 0.88, 1.0))


def keyed(p, r, slot, thick, mat, where):
    """A disc facing you with a keyway cut through it."""
    from build_kit import bpy
    a = bpy.data.meshes.new("a")
    t = bmesh.new()
    bmesh.ops.create_cone(t, cap_ends=True, segments=64, radius1=r, radius2=r, depth=thick)
    from mathutils import Matrix
    bmesh.ops.rotate(t, verts=t.verts, matrix=Matrix.Rotation(math.pi / 2, 3, "X"))
    t.to_mesh(a)
    t.free()
    b = bpy.data.meshes.new("b")
    t = bmesh.new()
    face = t.faces.new([t.verts.new((x, -2, z)) for x, z in slot])
    out = bmesh.ops.extrude_face_region(t, geom=[face])
    for v in [g for g in out["geom"] if isinstance(g, bmesh.types.BMVert)]:
        v.co.y += 4
    bmesh.ops.recalc_face_normals(t, faces=t.faces[:])
    t.to_mesh(b)
    t.free()
    oa, ob = bpy.data.objects.new("a", a), bpy.data.objects.new("b", b)
    for o in (oa, ob):
        bpy.context.scene.collection.objects.link(o)
    cut = oa.modifiers.new("cut", "BOOLEAN")
    cut.operation, cut.object, cut.solver = "DIFFERENCE", ob, "EXACT"
    edge = oa.modifiers.new("edge", "BEVEL")
    edge.width, edge.segments, edge.limit_method = 0.045, 2, "ANGLE"
    bpy.context.view_layer.update()
    done = bpy.data.meshes.new_from_object(oa.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    for o in (oa, ob):
        bpy.data.objects.remove(o)
    t = bmesh.new()
    t.from_mesh(done)
    p.place(t, where, (0, 0, 0), mat)


def gauge(ticks):
    p = Prop("Gauge")
    p.lathe([(7.2, 0), (7.2, 1.6), (6.9, 2.2), (6.5, 2.3), (6.3, 1.9), (6.3, 1.0)], M("Chrome"), turn=(90, 0, 0), sides=96)
    p.disc(6.35, 1.1, M("Ivory"), sides=96)
    for i in range(41):
        a = math.radians(-120 + 6 * i)
        long = i % 5 == 0
        r = 5.6 - (0.45 if long else 0.2)
        p.block(math.sin(a) * r, -1.14, math.cos(a) * r, 0.14 if long else 0.07, 0.08, 0.9 if long else 0.4, M("Ink"), 0, turn=(0, math.degrees(a), 0))
        if long:
            p.words(str(i // 5 * 2), (math.sin(a) * 4.25, -1.14, math.cos(a) * 4.25), 1.05, M("Ink"))
    for i in range(12):  # the green stretch at the end
        a = math.radians(98 + 2 * i)
        p.block(math.sin(a) * 5.85, -1.13, math.cos(a) * 5.85, 0.24, 0.06, 0.36, M("GlowGreen"), 0, turn=(0, math.degrees(a), 0))
    p.lathe([(6.4, 0), (4, 0.5), (0, 0.72)], M("Glass"), (0, -1.95, 0), (90, 0, 0), 48)
    p.done()
    p = Prop("Needle")
    p.sheet([(-0.22, -1.3), (0.22, -1.3), (0.07, 5.0), (-0.07, 5.0)], 0.1, M("Orange"), bevel=0)
    p.disc(0.62, 0.35, M("Dark"), (0, 0.1, 0))
    p.done()


def bone(p, at, long, way):
    """Half of a forearm on an x-ray film: two bones, broken at x=0."""
    rnd = random.Random(4)
    for z, r, size in ((3.1, 1.55, 1.0), (-2.9, 1.15, 0.85)):
        shape = [(0.0, r * 0.98), (0.12, r), (0.5, r * 0.88), (0.85, r * 1.05), (0.95, r * 1.6), (1.0, r * 1.5), (1.03, 0)]
        edge = [(way * x * long, z + w) for x, w in shape] + [(way * x * long, z - w) for x, w in reversed(shape[:-1])]
        jag = [(way * rnd.uniform(-0.9, 0.9), z + r * k) for k in (-0.6, -0.2, 0.25, 0.65)]
        p.sheet(edge + jag, 0.25, M("FilmBone"), at, bevel=0)


def hand(p):
    for i, (dz, long) in enumerate(((5.2, 7), (2.4, 8.4), (-0.3, 8.0), (-3.0, 6.6))):
        p.lump((22.2, 0, dz * 0.8), 1.25, M("FilmBone"), (1, 0.12, 0.9))
        x = 24.2
        for k, part in enumerate((0.5, 0.3, 0.2)):
            size = long * part
            p.block(x + size / 2, 0, dz * (1 + 0.06 * k), size - 0.35, 0.3, 1.15 - 0.18 * k, M("FilmBone"), 0.12)
            x += size


# ---------- safes and tweezers ----------
def safes():
    p = Prop("SafeDoor")
    p.block(0, 3, 0, 100, 6, 74, M("Safe"), 0.4)
    p.block(0, -0.4, 0, 60, 1.4, 56, M("Safe"), 1.0)
    for x, z in ((-26, 24), (26, 24), (-26, -24), (26, -24)):
        p.lathe([(1.5, 0), (1.5, 0.4), (1.1, 0.9), (0, 1.1)], M("Mid"), (x, -1, z), (90, 0, 0), 24)
    for z in (-19, 19):
        p.lathe([(1.9, -5.5), (2.0, -5.3), (2.0, 5.3), (1.9, 5.5), (0, 5.5)], M("Mid"), (-36, -1.6, z), sides=32)
    p.lathe([(9.2, 0), (9.2, 0.5), (8.7, 1.0), (7.9, 1.05)], M("Chrome"), (-6, -1, 2), (90, 0, 0), 96)
    p.sheet([(-0.7, 1.6), (0.7, 1.6), (0, -0.2)], 0.4, M("Orange"), (-6, -1.6, 9.4))
    p.done()
    p = Prop("SafeDial")
    p.lathe([(7.8, 0), (7.8, 0.5), (7.2, 1.3), (5.0, 1.75), (3.4, 1.9)], M("Black"), turn=(90, 0, 0), sides=96)
    p.lathe([(3.4, 1.7), (3.3, 3.9), (3.0, 4.3), (2.2, 4.4), (0, 4.4)], M("Chrome"), turn=(90, 0, 0), sides=40)
    for i in range(50):
        a = math.radians(7.2 * i)
        long = i % 5 == 0
        r = 7.0 if long else 7.15
        p.block(math.sin(a) * r, -1.28 - (0.0 if long else -0.04), math.cos(a) * r, 0.16 if long else 0.08, 0.3, 0.9 if long else 0.5, M("Ivory"), 0, turn=(-32, 0, 0) if False else (0, math.degrees(a), 0))
        if long:
            b = 5.35
            p.words(str(i * 2), (math.sin(a) * b, -1.74, math.cos(a) * b), 1.25, M("Ivory"), turn=(90, math.degrees(a), 0))
    for i in range(24):
        a = math.tau * i / 24
        p.block(math.sin(a) * 3.35, -2.9, math.cos(a) * 3.35, 0.35, 2.2, 0.35, M("Chrome"), 0.12, turn=(0, math.degrees(a), 0))
    p.done()
    p = Prop("SafeHandle")
    p.lathe([(3.2, 0), (3.2, 0.5), (2.2, 1.0), (1.7, 3.0), (2.2, 3.4), (2.2, 4.4), (1.8, 4.8), (0, 4.9)], M("Chrome"), turn=(90, 0, 0), sides=40)
    for k in range(3):
        a = math.radians(120 * k)
        tip = (math.sin(a) * 9.5, -4.6, math.cos(a) * 9.5)
        p.cord([(0, -3.9, 0), (tip[0] * 0.5, -4.0, tip[2] * 0.5), tip], 0.62, M("Chrome"), 16, 5)
        p.lump(tip, 1.15, M("Black"))
    p.done()
    p = Prop("Listener")
    p.block(0, -1.5, 0, 7.6, 3, 13, M("Black"), 0.6)
    p.block(0, -3.05, 0, 6.4, 0.3, 11.6, M("Dark"), 0.12)
    for i in range(8):
        p.disc(0.42, 0.18, M("Off"), (0, -3.15, -4.4 + 1.25 * i), sides=20)
    p.cord([(0, -1.5, -6.4), (0, -2.4, -9), (-6, -2.2, -11), (-13, -1.6, -9), (-15.2, -1.2, -6.8)], 0.28, M("Rubber"), 10, 8)
    p.disc(1.7, 1.1, M("Steel"), (-15.4, -1, -6.0))
    p.done()
    for color in ("Green", "Amber", "Red"):
        p = Prop("Led" + color)
        p.disc(0.44, 0.24, M("Glow" + color), sides=20)
        p.done()
    lights = [piece("Led" + ("Green" if i < 4 else "Amber" if i < 6 else "Red"), (0, -3.16, -4.4 + 1.25 * i), (0, 0, 0), show("Click", (i + 0.35) / 8, 2), on=3) for i in range(8)]
    stage("CrackSafe", (-10, -78, 12), (3.6, 0, -0.6), [
        piece("SafeDoor"), piece("SafeDial", (-6, -1.4, 2), (0, 0, 0), turn("Dial", "Y", 0, -330)),
        piece("SafeHandle", (15.5, -1, -8), (0, 0, 0), turn("Good", "Y", 0, 40), turn("Round", "Y", 0, 35)),
        piece("Listener", (16.5, -1, 11.6))] + lights, fov=40, light=(1.0, 0.93, 0.84))

    skin("SkinWound", 0.0)
    p = Prop("Wound")
    p.lump((0, 0, 0.1), 2.1, M("Flesh"), (1.25, 0.9, 0.20), 0.25, seed=2)
    p.lump((0, 0, 0.32), 1.35, M("Blood"), (1.3, 0.8, 0.16), 0.2, seed=5)
    p.lump((0.3, 0.1, 0.4), 0.42, M("Brass"), (1.2, 0.9, 0.5))
    for k in range(9):
        p.lump((2.6 * math.cos(k * 2.4) * (1 + 0.12 * k), 1.8 * math.sin(k * 2.4) * (1 + 0.12 * k), 0.12), 0.22 + 0.05 * (k % 3), M("Blood"), (1, 1, 0.25))
    p.done()
    p = Prop("Tweezers")
    for side in (-1, 1):
        p.cord([(0.05 * side, 0, 0), (0.35 * side, 0.2, 2.2), (0.95 * side, 0.6, 6.5), (0.8 * side, 1.0, 11), (0.1 * side, 1.3, 14.4)], 0.24, M("Chrome"), 8, 6)
    p.lump((0, 1.3, 14.6), 0.45, M("Chrome"), (1, 0.8, 1.4))
    p.done()
    p = Prop("Tray")
    p.block(0, 0, 0.3, 15, 9, 0.5, M("Steel"), 0.2)
    p.lathe([(1.5, 0), (2.4, 1.8), (2.5, 1.8), (2.4, 1.6), (1.4, 0.3), (0, 0.3)], M("Chrome"), (4.4, 0.6, 0.55), sides=40)
    p.cord([(-6, -2.4, 0.9), (-1, -2.6, 0.9), (1.4, -2.3, 1.0)], 0.22, M("Chrome"), 8, 4)
    p.block(-3.6, 1.6, 1.0, 4.6, 4.0, 0.9, M("Gauze"), 0.3)
    p.done()
    stage("DigOut", (0, -27, 31), (1.5, 0.6, 2.2), [
        piece("SkinWound"), piece("Wound", (0, 0, 1.55)), piece("Tray", (13.5, 7, -0.6), (0, 0, -18)),
        piece("Tweezers", (0, 0, 2.2), (-18, 0, 0), turn("Dial", "Y", -38, 38), move("Act", "Z", 0, -0.7)),
    ], fov=40)


def skin(name, cut):
    """A patch of forearm in a green surgical cloth. cut is how long the slit is."""
    p = Prop(name)
    p.hill(46, 24, lambda x, y: 1.6 * math.sqrt(max(0.0, 1 - (y / 12.6) ** 2)) * 1.0 - 0.02 * abs(x) * 0.1, M("Skin"), steps=(60, 40))
    p.hill(90, 70, lambda x, y: -0.4 + 0.18 * math.sin(x * 0.35 + y * 0.12) + 0.14 * math.sin(y * 0.5 - x * 0.1), M("Shirt"), (0, 0, 0), (70, 50))
    for y in (-10.6, 10.6):
        p.hill(90, 5.0, lambda x, v: 1.5 * math.exp(-(v / 1.6) ** 2) + 0.15 * math.sin(x * 0.6), M("Shirt"), (0, y, -0.2), (70, 14))
    p.done()


# ---------- wires ----------
def wires():
    p = Prop("WireEnd")
    p.block(0, 0, 0, 3.4, 3.0, 2.6, M("Black"), 0.3)
    screw(p, -0.4, -1.5, 0, 0.72, "Brass")
    p.done()
    p = Prop("WireLamp")
    p.block(0, 0, 0, 3.4, 3.0, 2.6, M("Black"), 0.3)
    p.lathe([(1.0, 0), (1.0, 0.5), (0.8, 0.9), (0.8, 0.3)], M("Chrome"), (0.4, -1.5, 0), (90, 0, 0), 32)
    p.lump((0.4, -1.8, 0), 0.72, M("Off"))
    p.done()
    for color in ("Red", "Amber"):
        p = Prop("WireOn" + color)
        p.lump((0.4, -1.85, 0), 0.82, M("Glow" + color))
        p.done()
    p = Prop("Cutters")
    for side in (-1, 1):
        p.sheet([(0, 0.3), (0.25 * side, 2.4), (1.15 * side, 1.2), (1.1 * side, -0.9), (0.3 * side, -1.0)], 0.5, M("Steel"), (0, 0.25, 0))
        p.cord([(-0.5 * side, 0, -0.6), (1.4 * side, 0, -4.0), (1.7 * side, 0, -8.5), (1.2 * side, 0, -13)], 0.58, M("RedPlastic"), 14, 6)
    p.disc(0.7, 0.8, M("Dark"), (0, 0.4, -0.2))
    p.done()

    p = Prop("AlarmBox")
    p.block(0, 6, 0, 60, 1, 42, M("Cream"), 0.2)
    for x0, z0, w, t in ((0, 20.5, 60, 1.2), (0, -20.5, 60, 1.2)):
        p.block(x0, 1.5, z0, w, 10, t, M("Cream"), 0.3)
    for x in (-29.5, 29.5):
        p.block(x, 1.5, 0, 1.2, 10, 42, M("Cream"), 0.3)
    p.block(0, 4.9, 0, 36, 0.6, 34, M("GreenBoard"), 0.1)
    rnd = random.Random(8)
    for _ in range(26):
        x, z = rnd.uniform(-13, 13), rnd.uniform(-15, 15)
        w, t = rnd.choice(((3.2, 1.2), (1.1, 0.5), (1.1, 0.5), (0.6, 0.6)))
        p.block(x, 4.3, z, w, 0.7, t, M(rnd.choice(("Black", "Black", "Ivory", "Mid"))), 0.08)
    for _ in range(16):
        x, z = rnd.uniform(-15, 15), rnd.uniform(-15, 15)
        p.block(x, 4.58, z, rnd.uniform(3, 10), 0.05, 0.14, M("Brass"), 0)
    p.done()
    p = Prop("SteelBox")
    p.block(0, 6, 0, 60, 1, 42, M("Gray"), 0.2)
    for z in (-20.5, 20.5):
        p.block(0, 1.5, z, 60, 10, 1.2, M("Gray"), 0.3)
    for x in (-29.5, 29.5):
        p.block(x, 1.5, 0, 1.2, 10, 42, M("Gray"), 0.3)
    for x in (-8, 8):
        p.block(x, 4.6, 0, 1.4, 1.2, 36, M("Copper"), 0.2)
        for z in range(-15, 16, 6):
            screw(p, x, 4.0, z, 0.7, "Steel", z * 7)
    p.block(0, 4.9, 17.4, 14, 1.2, 2.4, M("Yellow"), 0.2)
    p.done()
    p = Prop("Machine")
    p.block(0, 6, 0, 70, 1.5, 46, M("Dark"), 0.2)
    for x, z, r in ((-6, 9, 5.5), (6.5, 1, 7.5), (-5, -10, 4.4)):
        teeth = []
        for i in range(int(r * 4)):
            for k, q in ((0, r), (0.45, r), (0.55, r * 1.12), (0.95, r * 1.12)):
                a = math.tau * (i + k) / int(r * 4)
                teeth.append((q * math.cos(a), q * math.sin(a)))
        p.sheet(teeth, 1.2, M("Mid"), (x, 5.2, z), bevel=0)
        p.disc(r * 0.35, 2.2, M("Steel"), (x, 5.2, z))
    for x in (-32, 32):
        p.block(x, 2, 0, 3, 9, 46, M("Red"), 0.5)
    for z in (-22, 22):
        p.block(0, 2, z, 67, 9, 2.4, M("Red"), 0.5)
    p.done()
    p = Prop("FencePosts")
    for x in (-20, 20):
        p.lathe([(4.4, -30), (4.6, 0), (4.3, 24), (3.7, 26), (0, 26.4)], M("Bark"), (x, 5, 0), sides=28)
    p.done()
    p = Prop("RadioChassis")
    p.block(0, 6, 0, 62, 1.2, 42, M("Card"), 0.1)
    for z in (-20.5, 20.5):
        p.block(0, 0.5, z, 64, 12, 2.2, M("Walnut"), 0.6)
    for x in (-31, 31):
        p.block(x, 0.5, 0, 2.2, 12, 42, M("Walnut"), 0.6)
    p.lathe([(8.5, 0), (8.5, 0.8), (7.6, 1.0), (4, 3.4), (3.6, 3.6), (0, 3.2)], M("Black"), (1, 5.2, 6), (90, 0, 0), 48)
    for x in (-9, -3, 4, 10):
        p.lathe([(1.5, 0), (1.5, 0.8), (1.25, 1.2), (1.25, 5), (0.6, 6), (0, 6.2)], M("Glass"), (x, 3.4, -17.5), sides=24)
        p.lathe([(0.7, 0.6), (0.7, 4)], M("GlowAmber"), (x, 3.4, -17.5), sides=12)
    p.done()
    p = Prop("StudBay")
    p.block(0, 9, 0, 90, 1, 60, M("Card"), 0)
    for x in (-24, 24):
        p.block(x, 4, 0, 4.2, 9, 60, M("Pine"), 0.3)
    p.block(0, 4, -22, 44, 9, 4, M("Pine"), 0.3)
    for x, side in ((-38, -1), (38, 1)):
        p.block(x, -1.4, 0, 24, 1.6, 60, M("Plaster"), 0.15)
    rnd = random.Random(2)
    for z in (-8, 14):  # insulation between the studs
        p.lump((0, 9, z), 13, M("Fiberglass"), (1.75, 0.32, 0.95), 0.25, 5, z)
    p.done()
    for board, tasks, lamp, eye, look in (("AlarmBox", "CutAlarm", "Red", (-7, -66, 4), (-7, 0, -3.4)), ("SteelBox", "CutPower", "Red", (-7, -66, 4), (-7, 0, -3.4)), ("Machine", "FixPins", "Amber", (-7, -66, 3), (-7, 0, -3.4)),
                                    ("FencePosts", "MendFence", "Amber", (-7, -66, 4), (-7, 0, -3.4)), ("RadioChassis", "FixJunk", "Amber", (-7, -66, 3), (-7, 0, -3.4)), ("StudBay", "WireRoom", "Amber", (-7, -66, 3), (-7, 0, -3.4))):
        stage(tasks, eye, look, [piece(board)], fov=42, area=((-20, 1.4, 14), (20, 1.4, -14)))


# ---------- things that fill up ----------
def table(p, mat="Table", z=0.0):
    p.block(0, 10, z - 2, 170, 90, 4, M(mat), 0.3)


def fills():
    rnd = random.Random(12)
    p = Prop("TableTop")
    table(p)
    p.done()

    p = Prop("Scale")
    p.block(0, 0, 1.3, 19, 24, 2.6, M("Black"), 0.7)
    p.block(0, 2.4, 2.9, 17, 16.6, 0.5, M("Steel"), 0.2)
    p.block(0, -9.1, 2.62, 11, 3.8, 0.3, M("Dark"), 0.12)
    p.block(0, -9.1, 2.78, 9.6, 2.9, 0.08, M("Lcd"), 0)
    for x in (-7.6, 7.6):
        p.lathe([(0.8, 0), (0.8, 0.25), (0.6, 0.4), (0, 0.42)], M("Mid"), (x, -9.1, 2.6), sides=24)
    p.done()
    p = Prop("BagFront")  # a zip bag standing open on the scale, seen through
    for y, lean in ((-1.9, 4), (1.9, -4)):
        p.block(0, y, 8.4, 13, 0.06, 13.6, M("Bag"), 0, turn=(lean, 0, 0))
        p.cord([(-6.5, y * 1.24, 14.7), (0, y * 1.5, 14.8), (6.5, y * 1.24, 14.7)], 0.16, M("Ivory"), 8, 4)
        p.cord([(-6.5, y * 1.2, 14.1), (0, y * 1.46, 14.2), (6.5, y * 1.2, 14.1)], 0.14, M("GreenBoard"), 8, 4)
    p.done()
    p = Prop("BagFill")  # one high, so it can be stretched to how full it is
    for i in range(150):
        z = rnd.random()
        x = rnd.uniform(-5.4, 5.4)
        p.lump((x, rnd.uniform(-1.3, 1.3), z), rnd.uniform(0.75, 1.15), M("Bud" if i % 3 else "BudLight"), (1, 0.9, 0.085), 0.8, 2, i)
    p.done()
    p = Prop("Jar")
    p.lathe([(0, 0), (5.2, 0), (5.6, 0.5), (5.6, 12), (4.6, 13.6), (4.6, 15)], M("Glass"), sides=48)
    for i in range(130):
        a, r = rnd.uniform(0, math.tau), 4.5 * math.sqrt(rnd.random())
        p.lump((r * math.cos(a), r * math.sin(a), rnd.uniform(0.8, 8.4)), rnd.uniform(0.8, 1.2), M("Bud" if i % 3 else "BudLight"), (1, 1, 0.8), 0.8, 2, i)
    p.done()
    p = Prop("Bags")
    for i in range(3):
        p.block(rnd.uniform(-1, 1), rnd.uniform(-1, 1), 0.7 + 1.5 * i, 9, 8, 0.1, M("Bag"), 0, spin=rnd.uniform(-25, 25))
        for k in range(26):
            p.lump((rnd.uniform(-3.2, 3.2), rnd.uniform(-2.6, 2.6), 0.75 + 1.5 * i), rnd.uniform(0.6, 0.9), M("Bud" if k % 3 else "BudLight"), (1, 1, 0.75), 0.8, 2, k + 40 * i)
    p.done()
    stage("BagUp", (-9, -52, 34), (1.0, 0, 6.6), [
        piece("TableTop"), piece("Scale"), piece("BagFill", (0, 2.4, 3.4), (0, 0, 0), grow("Level", "Z", 0.3, 11.5)), piece("BagFront", (0, 2.4, 1.6)),
        piece("Jar", (-19, 9, 0)), piece("Bags", (18, 4, 0), (0, 0, 18))],
        fov=38, area=((-7.6, 0.4, 14.9), (7.6, 0.4, 3.4)), screen=((-4.6, -10.5, 2.85), (4.6, -7.7, 2.85)))

    p = Prop("Foundry")
    p.block(0, 0, -2, 200, 120, 4, M("Dirt"), 0)
    p.block(0, 55, 40, 220, 4, 90, M("Safe"), 0)
    p.done()
    p = Prop("Mold")  # the front is cut away, so the hollow shows
    p.block(-15, 0, 9, 10, 14, 18, M("Sand"), 0.4)
    p.block(15, 0, 9, 10, 14, 18, M("Sand"), 0.4)
    p.block(0, 0, 1.6, 40, 14, 3.2, M("Sand"), 0.4)
    p.block(0, 6, 9, 40, 2.4, 18, M("Sand"), 0.3)
    for x in (-20.6, 20.6):
        p.block(x, 0, 9, 1.4, 15.4, 18.6, M("Dark"), 0.3)
        p.cord([(x, -4, 13), (x * 1.16, -4, 13), (x * 1.16, 4, 13), (x, 4, 13)], 0.6, M("Mid"), 12, 4)
    p.block(0, 7.6, 9, 42.6, 1.4, 18.6, M("Dark"), 0.3)
    p.block(0, 0, 0.3, 42.6, 15.4, 1.2, M("Dark"), 0.3)
    p.done()
    p = Prop("MoltenFill")
    p.block(0, 0, 0.5, 20, 11, 1, M("Molten"), 0)
    p.done()
    p = Prop("MoltenStream")
    p.lathe([(0.75, 0), (0.6, 0.4), (0.7, 0.75), (1.0, 1.0), (0, 1)], M("Molten"), sides=20)
    p.done()
    p = Prop("Ladle")
    p.lathe([(0, 0), (5.6, 0), (7.2, 1.2), (8.0, 11), (8.6, 11.2), (8.6, 11.8), (7.4, 11.8), (6.6, 2), (0, 1.6)], M("Dark"), sides=48)
    p.lathe([(0, 9.2), (7.1, 9.2)], M("Molten"), sides=40)
    p.sheet([(-2.2, -1.6), (2.2, -1.6), (1.2, 2.6), (-1.2, 2.6)], 0.6, M("Dark"), (-8.6, 0, 11), (70, 0, 90))
    p.cord([(8, 0, 9), (20, 0, 12), (46, 0, 17)], 0.9, M("Mid"), 14, 5)
    p.done()
    stage("PourMetal", (-16, -76, 34), (3, 0, 14.5), [
        piece("Foundry"), piece("Mold"), piece("MoltenFill", (0, -0.6, 3.2), (0, 0, 0), grow("Level", "Z", 0.05, 14)),
        piece("MoltenStream", (0, 0, 3.4), (0, 0, 0), show("Pour", 0.5, 2), grow("Pour", "Z", 1, 25)),
        piece("Ladle", (10.5, 0, 24), (0, -8, 0), turn("Pour", "Y", 0, -34))],
        fov=38, area=((-10, -7, 17.2), (10, -7, 3.2)), light=(1.0, 0.72, 0.46))

    p = Prop("Parlor")
    p.block(0, 34, 30, 220, 2, 130, M("White"), 0)
    for x in range(-90, 91, 15):
        p.block(x, 32.9, 30, 0.35, 0.3, 130, M("Gray"), 0)
    for z in range(-30, 91, 15):
        p.block(0, 32.9, z, 220, 0.3, 0.35, M("Gray"), 0)
    for z in (48, 53):
        p.cord([(-100, 24, z), (100, 24, z)], 1.7, M("Chrome"), 20, 2)
    p.block(0, 20, 0.6, 24, 9, 1.2, M("Steel"), 0.3)
    p.block(0, 27, 12, 2.2, 6, 50, M("Steel"), 0.3)
    p.cord([(24, 24, 48), (24, 14, 30), (23, 9, 10), (19, 6, 1)], 1.2, M("Rubber"), 16, 8)
    p.done()
    p = Prop("MilkJar")
    p.lathe([(0, 0.4), (8.6, 0.4), (9.5, 1.4), (9.5, 26), (8, 30), (4.2, 31.5), (4.2, 33)], M("Glass"), sides=64)
    p.lathe([(4.7, 32), (4.7, 35), (4.3, 35.4), (0, 35.4)], M("Steel"), sides=48)
    p.lathe([(9.9, 0), (9.9, 1.0), (9.6, 1.2), (9.6, 0.4)], M("Steel"), sides=64)
    p.cord([(0, 0, 35), (0, 0, 39), (0, 8, 44), (0, 22, 48)], 1.1, M("Rubber"), 16, 6)
    for i in range(1, 9):
        p.block(0, -9.56, 1.8 + 3 * i, 4.4 if i % 2 == 0 else 2.4, 0.1, 0.22, M("Red"), 0)
    p.done()
    p = Prop("MilkFill")
    p.lathe([(0, 0), (9.1, 0), (9.15, 1), (0, 1)], M("Milk"), sides=64)
    p.done()
    p = Prop("MilkStream")
    p.lathe([(0.55, 0), (0.42, 0.5), (0.5, 1), (0, 1)], M("Milk"), sides=16)
    p.done()
    stage("MilkCows", (-14, -74, 24), (3, 0, 18), [
        piece("Parlor"), piece("MilkFill", (0, 0, 1.6), (0, 0, 0), grow("Level", "Z", 0.1, 27)), piece("MilkStream", (0, 0, 1.6), (0, 0, 0), show("Pour", 0.5, 2), grow("Pour", "Z", 1, 32)), piece("MilkJar")],
        fov=38, area=((-9.6, -7, 28.6), (9.6, -7, 1.6)), light=(0.94, 0.97, 1.0))

    # Seen from the belt: an open truck box with its near side cut away.
    p = Prop("TruckBox")
    p.block(0, 0, -7, 220, 130, 1, M("Dirt"), 0)
    p.block(0, 12, 8, 64, 1.4, 22, M("Blue"), 0.3)
    p.block(0, 0, -2.6, 64, 25, 1.4, M("Blue"), 0.3)
    p.block(0, -11.6, -1, 64, 1.4, 4.6, M("Blue"), 0.4)
    for x in (-32, 32):
        p.block(x, 0, 8, 1.4, 25, 22, M("Blue"), 0.3)
    for x in range(-28, 29, 8):
        p.block(x, -12.3, -1, 1.2, 0.8, 4.8, M("Blue"), 0.2)
        p.block(x, 11.0, 8, 1.2, 0.8, 21, M("Blue"), 0.2)
    p.done()
    p = Prop("Spuds")
    for i in range(420):
        x, y = rnd.uniform(-30.4, 30.4), rnd.uniform(-10.4, 10.4)
        top = 1.0 - 0.012 * abs(x) - 0.01 * abs(y)
        layer = rnd.choice((top, top, top, rnd.random() * top))
        p.lump((x, y, layer), rnd.uniform(1.25, 1.9), M("Potato"), (1.3, 1, 0.08), 0.35, 2, i, (0, 0, rnd.uniform(0, 180)))
    p.done()
    p = Prop("Belt")
    p.block(-20, 0, 0, 44, 9, 0.8, M("Rubber"), 0.3, turn=(0, -18, 0))
    for y in (-5.2, 5.2):
        p.block(-20, y, -0.4, 45, 1.2, 3.4, M("Yellow"), 0.4, turn=(0, -18, 0))
    p.lathe([(1.7, -5), (1.7, 5)], M("Steel"), (0.8, 0, 6.2), (90, 0, 0), 24)
    for i in range(30):
        x = -40 + 1.35 * i
        p.lump((x, rnd.uniform(-3, 3), 0.325 * (x + 20) + 1.8), rnd.uniform(1.2, 1.8), M("Potato"), (1.3, 1, 1), 0.35, 2, i)
    p.done()
    p = Prop("SpudFall")
    for i in range(12):
        p.lump((rnd.uniform(-1.6, 1.6), rnd.uniform(-2.6, 2.6), (i + 0.5) / 12), rnd.uniform(1.2, 1.7), M("Potato"), (1.2, 1, 0.045), 0.35, 2, i + 60)
    p.done()
    stage("FillTruck", (-20, -92, 46), (0, 0, 9), [
        piece("TruckBox"), piece("Spuds", (0, 0, -2), (0, 0, 0), grow("Level", "Z", 1, 18.5)),
        piece("SpudFall", (3.5, 0, 3), (0, 0, 0), show("Pour", 0.5, 2), grow("Pour", "Z", 1, 21), move("Wave", "Z", -1, 1)), piece("Belt", (0, 0, 24))],
        fov=38, area=((-31, -11, 17.6), (31, -11, -2)))

    p = Prop("LogTruck")
    p.block(0, 0, -13, 220, 130, 1, M("Dirt"), 0)
    p.block(0, 0, -4.4, 110, 5, 3, M("Dark"), 0.4)
    for x in (-24, 24):
        p.block(x, 0, -1.6, 4, 34, 3, M("Red"), 0.5)
        for y in (-16, 16):
            p.block(x, y, 9, 2.6, 2.0, 24, M("Red"), 0.5)
    for k, (y, z, r) in enumerate(((-10.6, 5, 4.8), (-0.6, 5.1, 5.0), (10, 4.8, 4.7))):
        log(p, (0, y, z), r, 78)
    p.done()
    p = Prop("Grapple")
    log(p, (0, 0, -7), 5, 78)
    for x in (-3.4, 3.4):
        for y in (-1, 1):
            p.cord([(x, 1.2 * y, 7), (x, 6.6 * y, 2), (x, 6.6 * y, -6), (x, 2.6 * y, -12.6)], 0.85, M("Yellow"), 12, 6)
    p.block(0, 0, 8.4, 11, 6, 4, M("Yellow"), 0.6)
    p.lathe([(2, 0), (2, 5), (1.2, 6), (1.2, 40)], M("Dark"), (0, 0, 10), sides=24)
    p.done()
    stage("LoadLogs", (-40, -104, 42), (0, 0, 14), [
        piece("LogTruck"), piece("Grapple", (0, -0.4, 22), (0, 0, 0), move("Level", "Z", 0, 30), turn("Wave", "X", -2, 2))],
        fov=40, area=((-44, -8, 45), (44, -8, 15)))

    p = Prop("Sandbag")
    rim = []
    p.lathe([(8.5, 0), (10.5, 1.5), (11.3, 8), (10.8, 17), (10.0, 21.6), (10.9, 23.4), (10.7, 24.2), (9.7, 23.6), (9.2, 21.4), (10, 17), (10.2, 8), (9.2, 2.2), (0, 1.6)], M("Burlap"), sides=56)
    p.done()
    p = Prop("SandFill")
    p.hill(18, 18, lambda x, y: 0.9 * math.cos(min(1.5, math.hypot(x, y) / 6)) + 0.12 * math.sin(x * 2) * math.cos(y * 2.3) - 30 * max(0, math.hypot(x, y) - 9.2), M("Sand"), steps=(50, 50))
    p.done()
    p = Prop("SandPile")
    p.block(0, 0, -2, 240, 160, 4, M("Dirt"), 0)
    p.hill(90, 60, lambda x, y: 26 * math.exp(-((x / 24) ** 2 + (y / 17) ** 2)) + 0.5 * math.sin(x * 0.7) * math.cos(y * 0.6) - 0.6, M("Sand"), (-10, 44, 0), (80, 60))
    for i, (x, y, z, a) in enumerate(((36, 26, 4, 10), (39, 40, 4, -14), (36, 33, 11, 4), (64, 28, 4, 20))):
        p.lump((x, y, z), 9.5, M("Burlap"), (1.55, 0.95, 0.46), 0.18, 3, i, (0, 0, a))
        p.cord([(x - 15, y - 1, z), (x - 13.4, y, z + 1.4), (x - 12.6, y + 1, z)], 0.35, M("Ivory"), 8, 3)
    p.done()
    p = Prop("Shovel")
    p.sheet([(-4.2, 0), (4.2, 0), (4.4, -7), (2.6, -11.4), (0, -13.2), (-2.6, -11.4), (-4.4, -7)], 0.3, M("Steel"), (0, 0, 0), (0, 0, 0), 0.1)
    p.cord([(0, -0.2, -3), (0, -0.7, 4), (0, -0.4, 40), (0, 0, 74)], 0.95, M("Oak"), 14, 5)
    p.lump((0, -1.8, -5.5), 3.8, M("Sand"), (1.05, 0.6, 1.3), 0.4, 3, 3)
    p.done()
    p = Prop("SandStream")
    p.lathe([(1.1, 0), (0.8, 0.5), (1.5, 1), (0, 1)], M("Sand"), sides=14)
    p.done()
    stage("FillSandbags", (-14, -58, 58), (4, 1, 14.5), [
        piece("SandPile"), piece("Sandbag"), piece("SandFill", (0, 0, 2.4), (0, 0, 0), move("Level", "Z", 0, 19.6)),
        piece("SandStream", (0, 0, 14), (0, 0, 0), show("Pour", 0.5, 2), grow("Pour", "Z", 1, 16)),
        piece("Shovel", (5.5, 0, 31), (0, 64, 0), turn("Wave", "Y", -5, 6))],
        fov=38, area=((-11, 0, 22.4), (11, 0, 2.8)))

    p = Prop("SlabForm")
    p.block(0, 0, -7, 300, 200, 4, M("Dirt"), 0)
    p.block(0, 0, -4.4, 74, 44, 1.2, M("Concrete"), 0)
    p.block(0, 23.4, 1, 82, 3.4, 13, M("Pine"), 0.25)
    for x in (-38.8, 38.8):
        p.block(x, 0, 1, 3.4, 50, 13, M("Pine"), 0.25)
    p.block(0, -23.4, -3.2, 82, 3.4, 4.6, M("Pine"), 0.25)  # the near board is cut low, so you can see in
    for x in (-30, -10, 10, 30):
        p.block(x, 27, 0, 3.6, 3.4, 20, M("Pine"), 0.3)
    for x in range(-30, 31, 10):
        p.cord([(x, -20, -1), (x, 20, -1)], 0.45, M("Rust"), 8, 2)
    for y in range(-15, 16, 10):
        p.cord([(-36, y, -0.3), (36, y, -0.3)], 0.45, M("Rust"), 8, 2)
    p.done()
    p = Prop("SlabFill")
    p.hill(74, 43.4, lambda x, y: 0.1 * math.sin(x * 0.4 + y * 0.2) + 0.09 * math.sin(y * 0.6) + 0.9 * math.exp(-(((x - 6) / 9) ** 2 + ((y - 2) / 8) ** 2)), M("Concrete"), steps=(70, 46), skirt=12)
    p.done()
    p = Prop("Chute")
    for i in range(9):
        a = math.radians(-80 + 20 * i)
        p.block(30, math.sin(a) * 7, 7 - math.cos(a) * 7, 62, 2.7, 0.7, M("Mid"), 0.1, turn=(math.degrees(a), 0, 0))
    p.lump((26, 0, 2.1), 5, M("Concrete"), (5.4, 0.8, 0.34), 0.3, 3, 6)
    p.done()
    p = Prop("SlabStream")
    p.lathe([(3.4, 0), (2.4, 0.3), (2.7, 0.7), (3.6, 1), (0, 1)], M("Concrete"), sides=18)
    p.done()
    stage("PourSlab", (-26, -92, 56), (2, 0, 3), [
        piece("SlabForm"), piece("SlabFill", (0, 0, -3.4), (0, 0, 0), move("Level", "Z", 0, 10.6)),
        piece("SlabStream", (6, 2, -2), (0, 0, 0), show("Pour", 0.5, 2), grow("Pour", "Z", 1, 22)), piece("Chute", (4, 2, 18), (0, -20, 0))],
        fov=38, area=((-37, -21.6, 7.2), (37, -21.6, -3.4)))

    p = Prop("Stove")
    p.block(0, 6, -2, 170, 90, 4, M("White"), 0.5)
    p.block(0, 40, 14, 170, 4, 40, M("White"), 0.4)
    for x in (-20, 22):
        p.lathe([(12, 0), (12, 0.5), (6, 0.8), (0, 0.8)], M("Dark"), (x, 4, 0), sides=48)
        for k in range(4):
            a = math.radians(45 + 90 * k)
            p.block(x + math.cos(a) * 8, 4 + math.sin(a) * 8, 1.9, 12, 1.1, 1.2, M("Black"), 0.3, spin=45 + 90 * k)
        for k in range(24):
            a = math.tau * k / 24
            if x < 0:
                p.lathe([(0.32, 0), (0.2, 0.7), (0, 1.3)], M("Film"), (x + 5.4 * math.cos(a), 4 + 5.4 * math.sin(a), 0.7), sides=8)
    p.done()
    p = Prop("Pan")
    p.lathe([(0, 0), (10.4, 0), (11.2, 0.5), (12.6, 4.2), (13.1, 4.3), (13.1, 4.7), (12.4, 4.7), (10.7, 0.9), (0, 0.7)], M("Black"), sides=72)
    p.block(20.5, 0, 4.0, 16, 2.4, 1.0, M("Black"), 0.45, turn=(0, -4, 0))
    p.lathe([(0, 0.74), (10.2, 0.74)], M("Chrome"), sides=48)
    p.done()
    p = Prop("Steak")
    p.lump((0, 0, 1.2), 7.4, M("Meat"), (1.05, 0.68, 0.17), 0.35, 4, 3)
    p.done()
    p = Prop("SteakTrim")
    for k in range(5):
        p.block(-4.6 + 2.4 * k, 0.2, 2.42, 0.42, 6.6 - abs(k - 2) * 1.2, 0.12, M("Black"), 0.05, spin=28)
    p.cord([(-6.6, 1.8, 1.7), (-4, 4.2, 1.7), (0, 4.95, 1.7), (4.4, 3.9, 1.7)], 0.5, M("Ivory"), 10, 6)
    p.done()
    p = Prop("Probe")
    p.lathe([(0.16, 0), (0.16, 13), (0.5, 13.2)], M("Steel"), sides=12)
    p.done()
    p = Prop("SizzleDrop")
    for k in range(16):
        a, r = rnd.uniform(0, math.tau), rnd.uniform(6.6, 9.6)
        p.lump((r * math.cos(a), r * math.sin(a), 0), rnd.uniform(0.12, 0.3), M("Glass"), (1, 1, 1), 0, 1)
    p.done()
    stage("Cook", (-10, -48, 40), (0.5, 0, 5), [
        piece("Stove", (20, 0, 0)), piece("Pan", (0, 4, 2.4)), piece("Steak", (0, 4, 3.0)), piece("SteakTrim", (0, 4, 3.0), (0, 0, 0), show("Level", 0.3, 2)),
        piece("SizzleDrop", (0, 4, 3.4), (0, 0, 0), move("Wave", "Z", 0, 1.2), turn("Wave", "Z", 0, 25)),
        piece("Probe", (2.5, 4, 3.6), (0, 32, 0)), piece("Gauge", (10.0, 4, 15.6), (0, 0, 0), size=0.72), piece("Needle", (10.0, 2.6, 15.6), (0, 0, 0), turn("Level", "Y", -120, 120), size=0.72)],
        fov=40)

    p = Prop("PipeWall")
    p.block(0, 16, 0, 170, 2, 100, M("Card"), 0)
    for x in (-34, 34):
        p.block(x, 9, 0, 5, 13, 100, M("Pine"), 0.3)
    p.block(0, 14.6, -38, 90, 6, 8, M("Pine"), 0.3)
    p.cord([(-80, 0, 0), (-3, 0, 0)], 2.4, M("Copper"), 28, 2)
    p.cord([(3, 0, 0), (16, 0, 0), (19.6, 0, -1.4), (21, 0, -5), (21, 0, -60)], 2.4, M("Copper"), 28, 6)
    for x in (-13, 13):
        p.lathe([(3.0, -1.4), (3.2, -1.2), (3.2, 1.2), (3.0, 1.4)], M("Copper"), (x, 0, 0), (0, 90, 0), 40)
    p.done()
    p = Prop("PipeNut")
    six = [(4.5 * math.cos(math.radians(60 * k)), 4.5 * math.sin(math.radians(60 * k))) for k in range(6)]
    p.sheet(six, 7, M("Brass"), (-3.5, 0, 0), (0, 0, 90), 0.4)
    p.done()
    p = Prop("PipeWrench")
    p.block(0, 0, -13, 1.8, 3.2, 26, M("Red"), 0.6)
    p.block(0, 1.6, 1.4, 1.9, 9.6, 4.6, M("Dark"), 0.5)
    p.block(0, -3.6, 5.2, 1.9, 1.8, 7, M("Dark"), 0.4)
    p.block(0, 5.8, 5.2, 1.9, 1.9, 7.6, M("Mid"), 0.4)
    p.block(0, 1.2, 8.4, 1.9, 8.8, 1.8, M("Mid"), 0.4)
    p.done()
    p = Prop("Drip")
    for z, r in ((0, 0.55), (-5, 0.7), (-13, 0.8), (-24, 0.85)):
        p.lump((0, 0, z), r, M("Water"), (0.8, 0.8, 1.3), 0, 2)
    p.done()
    stage("FixPipes", (-22, -64, 20), (1.6, 0, -1), [
        piece("PipeWall"), piece("PipeNut", (0, 0, 0), (0, 0, 0), turn("Level", "X", 0, 300)), piece("PipeWrench", (0, 0, 0), (0, 0, 0), turn("Level", "X", 60, -30), size=1.0),
        piece("Drip", (1, -1, -5), (0, 0, 0), show("Pour", 0.5, 2), move("Wave", "Z", 0, -6)),
        piece("Gauge", (-13, -3.2, 12)), piece("Needle", (-13, -5.1, 12), (0, 0, 0), turn("Level", "Y", -120, 120))],
        fov=40)


def log(p, at, r, long):
    x, y, z = at
    p.lathe([(r, -long / 2), (r * 1.03, 0), (r * 0.97, long / 2)], M("Bark"), at, (0, 90, 0), 36)
    for side in (-1, 1):
        p.disc(r * 0.99, 0.5, M("Pine"), (x + side * (long / 2 - 0.2), y, z), (90, 0, 90 * side), 0.05, 36)
        for k in (0.75, 0.5, 0.28):
            p.lathe([(r * k, 0), (r * k + 0.12, 0.06), (r * k + 0.24, 0)], M("Oak"), (x + side * (long / 2 + 0.3), y, z), (0, 90 * side, 0), 32)


# ---------- things to time ----------
def swings():
    rnd = random.Random(21)
    p = Prop("Trunk")
    p.lathe([(15.5, -60), (14.6, -20), (14.2, 20), (14.0, 60)], M("Bark"), sides=56)
    p.done()
    p = Prop("Notch")  # pale wood where the chips came out
    # It can't go into the trunk, so it lies on it: a dark roof above and a bright floor below look like a cut.
    for mat, low, high in (("Walnut", 0.0, 1.0), ("Pine", -0.8, 0.0)):
        t = bmesh.new()
        rows = []
        for k in range(33):
            side, open_ = -52 + 104 * k / 32, 5.0 * (1 - (k / 16 - 1) ** 2) * (1 + 0.12 * math.sin(k * 2.3)) + 0.02
            around = math.radians(side)
            rows.append([t.verts.new((14.62 * math.sin(around), -14.62 * math.cos(around), open_ * h)) for h in (low, high)])
        for left, right in zip(rows, rows[1:]):
            t.faces.new((left[0], right[0], right[1], left[1]))
        p.place(t, (0, 0, 0), (0, 0, 0), M(mat))
    p.done()
    p = Prop("Axe")
    p.sheet([(-3, 2.6), (3.6, 2.2), (9.5, 5.6), (10.6, 0), (9.5, -5.6), (3.6, -2.2), (-3, -2.6)], 2.0, M("Steel"), (0, 1, 0), bevel=0.7)
    p.cord([(0, 0, 4), (0, 0, -14), (0.8, 0, -36), (-0.6, 0, -60)], 1.35, M("Oak"), 14, 5)
    p.done()
    stage("FellTree", (30, -88, 14), (4, 0, 0), [
        piece("Trunk"), piece("Notch", (0, 0, -16), (0, 0, 16), move("Target", "Z", 0, 32), grow("Round", "Z", 0.5, 1.4)),
        piece("Axe", (36, -15, -16), (0, 0, 180), move("Swing", "Z", 0, 32), move("Act", "X", 0, -17), turn("Act", "Y", -24, 0))], fov=44)

    p = Prop("FloorBoards")
    for i in range(9):
        p.block(0, 7.2 + 9.2 * i, 0, 180, 9.0, 2, M("Oak" if i % 3 else "Pine"), 0.2)
    p.block(0, -30, -1.4, 180, 66, 0.8, M("Card"), 0)
    p.done()
    p = Prop("LooseBoard")
    p.block(0, 0, 0, 110, 9.0, 2, M("Pine"), 0.2)
    p.done()
    p = Prop("Nail")
    p.lathe([(0.22, -3), (0.22, 2.4), (0.75, 2.4), (0.75, 2.8), (0, 2.85)], M("Steel"), sides=18)
    p.done()
    p = Prop("Hammer")
    p.lathe([(1.7, 0), (2.0, 0.3), (2.0, 1.4), (1.35, 2.4), (1.35, 5.4), (1.7, 6.6), (0, 6.9)], M("Steel"), sides=32)
    p.block(0, 2.6, 7.2, 2.6, 3.4, 2.6, M("Steel"), 0.6)
    for x in (-0.9, 0.9):
        p.cord([(x * 0.5, 3.6, 7.6), (x, 7, 7.6), (x * 1.3, 10, 5.6)], 0.62, M("Steel"), 10, 5, 0.25)
    p.cord([(0, 0, 6), (14, 0, 6.4), (34, 0, 6)], 1.35, M("RedPlastic"), 14, 5)
    p.done()
    strike = (turn("Act", "Y", -38, 0), move("Act", "Z", 9, 0))
    stage("LayFloor", (-22, -62, 46), (2, -1, 1), [
        piece("FloorBoards"), piece("LooseBoard", (0, -8.5, 0), (0, 0, 0), turn("Off", "Z", -7, 7)), piece("Nail", (0, -3.4, 2)),
        piece("Hammer", (0, -3.4, 4.6), (0, 0, 0), *strike)], fov=40)

    p = Prop("FrameSite")
    p.block(0, 0, -2, 420, 300, 4, M("Pine"), 0)
    p.done()
    p = Prop("WallFrame")
    for z in (2, 122):
        p.block(0, 0, z, 160, 9, 4, M("Pine"), 0.3)
    for x in range(-78, 79, 26):
        p.block(x, 0, 62, 4, 9, 116, M("Pine"), 0.3)
    p.done()
    p = Prop("PlumbLine")
    p.cord([(0, 0, 0), (0, 0, 74)], 0.25, M("Orange"), 6, 2)
    p.lathe([(0, -11), (2.2, -3), (2.2, 0), (0, 0.6)], M("Brass"), sides=24)
    p.done()
    stage("RaiseFrame", (-60, -260, 105), (0, 0, 62), [
        piece("FrameSite"), piece("WallFrame", (0, 0, 0), (0, 0, 0), turn("Off", "Y", -22, 22)), piece("PlumbLine", (0, -22, 50), (0, 0, 0))], fov=42)

    skin("SkinCut", 9)
    p = Prop("CutLine")
    p.lump((0, 0, 0), 5.0, M("Blood"), (1, 0.09, 0.05), 0.15, 3, 4)
    p.done()
    p = Prop("Stitch")
    p.cord([(0, -1.3, -0.1), (0, -0.8, 0.3), (0, 0, 0.36), (0, 0.8, 0.3), (0, 1.3, -0.1)], 0.1, M("Ink"), 8, 5)
    p.lump((0, 1.0, 0.3), 0.2, M("Ink"), detail=1)
    p.done()
    p = Prop("SuturePoint")
    p.cord([(math.cos(a) * 2.4, 0, math.sin(a) * 2.4) for a in (math.radians(200 + 20 * k) for k in range(9))], 0.13, M("Chrome"), 8, 4, 0.05)
    for side in (-1, 1):
        p.cord([(2.3, 0.18 * side, -0.4), (4, 0.4 * side, 2), (8, 1.4 * side, 10), (9, 2.2 * side, 15)], 0.3, M("Chrome"), 10, 6)
    p.done()
    breath = move("Swing", "Z", 0, 1.6)
    stage("StitchUp", (-4, -26, 27), (0.6, 0, 2.6), [
        piece("SkinCut", (0, 0, 0), (0, 0, 0), breath), piece("CutLine", (0, 0, 1.6), on=0),
        *[piece("Stitch", (-4 + 2 * k, 0, 1.62), (0, 0, 0), show("Round", (k + 0.5) / 5, 2), on=0) for k in range(5)],
        piece("SuturePoint", (-4, 0, 6.4), (0, 0, 60), move("Round", "X", 0, 8), move("Act", "Z", 0, -2.2), turn("Act", "Y", 0, 45)),
        piece("Tray", (15, 8, -0.4), (0, 0, -18))], fov=40)

    p = Prop("Furrow")
    p.hill(150, 90, lambda x, y: 4.5 * math.cos(y * math.tau / 30) * -1 + 0.6 * math.sin(x * 0.8 + y) * math.cos(y * 0.9 - x * 0.3), M("Dirt"), steps=(110, 80))
    p.done()
    p = Prop("RowMark")
    p.cord([(0, 0, -5), (0, 0, 17)], 0.7, M("Oak"), 10, 2)
    p.block(3.4, 0, 14, 7, 0.4, 5, M("Orange"), 0)
    p.done()
    p = Prop("Planter")
    p.lathe([(2.4, 0), (2.6, 0.4), (2.6, 30), (6, 38), (6.3, 38), (2.2, 29), (2.1, 0)], M("Steel"), sides=36)
    p.block(0, 0, 14, 7, 7, 2, M("Red"), 0.4)
    p.done()
    p = Prop("SeedPotato")
    p.lump((0, 0, 0), 1.7, M("Potato"), (1.25, 1, 0.9), 0.3, 3, 1)
    p.done()
    stage("PlantRows", (-18, -66, 48), (0, 0, 3), [
        piece("Furrow"), piece("RowMark", (-24, 13, 0), (0, 0, 0), move("Target", "X", 0, 48)),
        piece("Planter", (-24, 0, 3), (0, 0, 0), move("Swing", "X", 0, 48), move("Act", "Z", 0, -3)),
        *[piece("SeedPotato", (-24 + 11 * k, -29, -2), (0, 0, 40 * k), show("Round", (k + 0.5) / 5, 2)) for k in range(5)]], fov=42)

    p = Prop("GymMat")
    p.block(0, 0, -2, 420, 300, 4, M("Rubber"), 0)
    p.block(0, 90, 60, 420, 3, 180, M("Plaster"), 0)
    p.done()
    p = Prop("Barbell")
    p.cord([(-88, 0, 0), (88, 0, 0)], 1.4, M("Chrome"), 20, 2)
    for side in (-1, 1):
        for k, (r, mat) in enumerate(((21, "Black"), (21, "Red"), (15, "Black"))):
            p.lathe([(2, -1.8), (r - 1, -1.8), (r, -1), (r, 1), (r - 1, 1.8), (r * 0.8, 1.3), (r * 0.4, 1.3), (r * 0.35, 1.9), (2, 1.9)], M(mat), (side * (58 + 4.6 * k), 0, 0), (0, 90 * side, 0), 64)
        p.disc(3.2, 3, M("Steel"), (side * 73, 0, 0), (0, 90 * side, 0))
    p.done()
    stage("Exercise", (-50, -190, 62), (0, 0, 40), [piece("GymMat"), piece("Barbell", (0, 0, 24), (0, 0, 0), move("Swing", "Z", 0, 40), turn("Wave", "Y", -1.5, 1.5))], fov=44)

    p = Prop("Chest")
    p.hill(90, 60, lambda x, y: 11 * math.sqrt(max(0, 1 - (y / 31) ** 2)) - 0.0016 * x * x + 0.25 * math.sin(x * 0.5 + y * 0.35), M("Shirt"), steps=(80, 60))
    p.done()
    p = Prop("PressPad")
    p.block(0, 0, 0, 12, 15, 1.6, M("White"), 0.7)
    p.block(0, 0, 0.9, 7, 9, 0.6, M("Orange"), 0.3)
    p.cord([(6, 0, 0), (16, 6, 1), (30, 14, 0)], 0.35, M("Black"), 8, 6)
    p.done()
    p = Prop("Defib")
    p.block(0, 0, 5, 24, 20, 10, M("Orange"), 1.6)
    p.block(0, -1, 10.2, 18, 9, 0.6, M("Black"), 0.3)
    p.disc(2.4, 0.8, M("GlowGreen"), (0, 6.5, 10), (0, 0, 0))
    p.done()
    stage("ChestCompressions", (-22, -62, 60), (4, 2, 8), [
        piece("Chest", (0, 0, 0), (0, 0, 0), grow("Swing", "Z", 0.82, 1)), piece("PressPad", (0, 0, 8.4), (0, 0, 0), move("Swing", "Z", 0, 2.6)), piece("Defib", (36, 16, 0), (0, 0, -16))], fov=42)

    p = Prop("FireRoom")
    p.block(0, 40, 30, 260, 4, 170, M("Safe"), 0)
    p.block(0, 0, -42, 260, 120, 4, M("Dark"), 0)
    p.done()
    p = Prop("Fire")
    for k in range(9):
        x, h = rnd.uniform(-13, 13), rnd.uniform(16, 38)
        y = rnd.uniform(-3, 3)
        p.flame((x, y, 0), 5.2, h, M("Flame"), k)
        p.flame((x, y - 3.4, 0), 3.0, h * 0.58, M("FlameHot"), k)
    p.done()
    p = Prop("Nozzle")
    p.lathe([(5, 0), (5.4, 1), (5.4, 6), (3.6, 9), (3.4, 20), (4.6, 24), (4.8, 30), (4.0, 30.4), (3.0, 26)], M("Brass"), (0, 0, 0), (-90, 0, 0), 40)
    p.cord([(0, 0, 0), (0, -20, -3), (4, -50, -14)], 4.2, M("Yellow"), 20, 6)
    p.cord([(0, 12, 3), (0, 11, 9), (0, 5, 12), (0, 0, 9)], 0.9, M("Red"), 12, 5)
    p.done()
    p = Prop("Spray")
    p.lathe([(1.6, 0), (4, 45), (9, 84)], M("Water"), (0, 30, 0), (-90, 0, 0), 28)
    p.done()
    aim = turn("Swing", "Z", 26, -26)
    stage("HoldHose", (40, -128, 52), (4, 0, -14), [
        piece("FireRoom"), piece("Fire", (-38, 22, -40), (0, 0, 0), move("Target", "X", 0, 76), grow("Wave", "Z", 0.9, 1.12), grow("Round", "All", 1, 0.55)),
        piece("Nozzle", (0, -62, -8), (0, 0, 0), aim), piece("Spray", (0, 0, 0), (0, 0, 0), show("Act", 0.05, 2), on=2)], fov=44, light=(1.0, 0.66, 0.4))


# ---------- squares to work through ----------
def floors():
    """Six by four tiles of 12 cm, 72 by 48 in all. The game lays Tile and Dirt in the grid and stands the Tool on it."""
    rnd = random.Random(31)
    size = 12.0

    def tile(name, mat, z=0.0, extra=None):
        p = Prop("Tile" + name)
        p.block(0, 0, z - 0.5, size - 0.12, size - 0.12, 1, M(mat), 0.12)
        if extra:
            extra(p)
        p.done()

    def mess(name, mats, r, count, flat, spread=4.0, lumps=0.6):
        p = Prop("Dirt" + name)
        for i in range(count):
            p.lump((rnd.uniform(-spread, spread), rnd.uniform(-spread, spread), 0.05), rnd.uniform(0.5, 1) * r, M(mats[i % len(mats)]), (1.2, 1, flat), lumps, 3, i)
        p.done()

    tile("Mop", "Lino")
    mess("Mop", ("Mud",), 3.6, 5, 0.05)
    tile("Grind", "Steel")
    mess("Grind", ("Rust", "Dark"), 1.5, 14, 0.35)

    def room(p):
        for x in (-5.7, 5.7):
            p.block(x, 0, 1.6, 0.6, size, 3.2, M("Plaster"), 0.1)
        for x in (-4.2, 4.2):
            p.block(x, 5.7, 1.6, 3.0, 0.6, 3.2, M("Plaster"), 0.1)
        p.block(-2.6, 2.4, 0.6, 4, 3, 1.2, M("Blue"), 0.3)
    tile("Search", "Oak", 0, room)
    p = Prop("DirtSearch")
    for i in range(12):
        p.lump((rnd.uniform(-3.4, 3.4), rnd.uniform(-3.4, 3.4), 2.0), rnd.uniform(1.0, 2.2), M("Rubber"), (1, 1, 0.8), 0.5, 3, i)
    for i in range(3):
        x = 2.6 * (i - 1) + rnd.uniform(-0.6, 0.6)
        p.flame((x, -1.6, 1.6), 1.25, rnd.uniform(4.0, 6.5), M("Flame"), i, 14, 16)
        p.flame((x, -2.4, 1.6), 0.7, rnd.uniform(2.2, 3.2), M("FlameHot"), i, 12, 14)
    p.done()
    tile("Muck", "Concrete", 0, lambda p: [p.block(rnd.uniform(-5, 5), rnd.uniform(-5, 5), 0.1, 5, 0.18, 0.12, M("Straw"), 0, spin=rnd.uniform(0, 180)) for _ in range(16)])
    mess("Muck", ("Dung", "Mud"), 2.6, 7, 0.4)
    tile("Paint", "Paint")
    p = Prop("DirtPaint")
    p.lump((0, 0, 0.02), 5.6, M("Card"), (1, 0.95, 0.018), 0.35, 4, 2)
    p.done()
    tile("Dig", "Dirt", -3)
    p = Prop("DirtDig")
    p.block(0, 0, -1.2, 11.6, 11.6, 3.4, M("Dirt"), 0.5)
    p.block(0, 0, 0.8, 11.6, 11.6, 0.9, M("Turf"), 0.4)
    p.done()
    tile("Roof", "Shingle")
    p = Prop("DirtRoof")
    p.block(0, 0, 0.12, 11.7, 11.7, 0.3, M("Pine"), 0)
    for x, y in ((-4, -4), (4, -4), (-4, 4), (4, 4)):
        p.disc(0.4, 0.2, M("Steel"), (x, y, 0.2), (0, 0, 0), sides=14)
    p.done()

    p = Prop("Under")
    p.block(0, 0, -5, 400, 300, 2, M("Rubber"), 0)
    p.done()
    p = Prop("ToolMop")
    for i in range(46):
        a = rnd.uniform(0, math.tau)
        p.cord([(0, 0, 4.4), (2.4 * math.cos(a), 1.8 * math.sin(a), 2.2), (5.2 * math.cos(a), 4 * math.sin(a), 0.4)], 0.42, M("Gauze"), 6, 4)
    p.block(0, 0, 4.8, 7, 2, 1.4, M("Blue"), 0.4)
    p.cord([(0, 0, 5), (3, -4, 30), (7, -9, 62)], 1.0, M("Oak"), 14, 3)
    p.done()
    p = Prop("ToolGrind")
    p.lathe([(0, 0.2), (4.4, 0.2), (4.6, 0.8), (1.4, 1.4), (1.4, 3)], M("Dark"), sides=48)
    p.block(0, 0, 4.6, 5, 5, 4, M("Yellow"), 1)
    p.cord([(1, -1, 5), (6, -7, 8), (13, -15, 12)], 2.3, M("Yellow"), 18, 5)
    p.done()
    p = Prop("ToolSearch")
    p.lathe([(7.4, 2.6), (7.2, 3.1), (4.8, 3.4), (4.7, 5.4), (3.6, 7.6), (1.8, 8.8), (0, 9.1)], M("Yellow"), sides=48)
    p.block(0, 0, 8.4, 1.0, 8, 1.8, M("Yellow"), 0.4)
    p.block(0, -5, 5.6, 3.4, 0.6, 3.6, M("Red"), 0.3)
    p.done()
    for name, mat in (("Muck", "Steel"), ("Dig", "Mid")):
        p = Prop("Tool" + name)
        p.sheet([(-3.6, 0), (3.6, 0), (3.8, -6), (2.2, -9.4), (0, -10.6), (-2.2, -9.4), (-3.8, -6)], 0.35, M(mat), (0, 0, 10), (-14, 0, 0), 0.1)
        p.cord([(0, 0, 8), (1.5, -4, 32), (4, -9, 64)], 1.0, M("Oak"), 14, 3)
        p.done()
    p = Prop("ToolPaint")
    p.lathe([(2.2, -5.4), (2.4, -5.2), (2.4, 5.2), (2.2, 5.4), (0, 5.4)], M("Gauze"), (0, 0, 2.5), (0, 90, 0), 32)
    p.cord([(5.6, 0, 2.5), (7, 0, 2.6), (7, -5, 5), (0, -7, 6), (0, -12, 9)], 0.35, M("Steel"), 10, 5)
    p.cord([(0, -11, 8.4), (0, -22, 16)], 1.3, M("RedPlastic"), 14, 3)
    p.done()
    p = Prop("ToolRoof")
    p.lathe([(1.5, 0), (1.7, 0.3), (1.7, 1.2), (1.1, 2), (1.1, 5), (0, 5.6)], M("Steel"), sides=28)
    p.cord([(0, 0, 4.6), (7, -8, 8), (17, -19, 13)], 1.1, M("RedPlastic"), 14, 4)
    p.done()
    for name, task in (("Mop", "MopHall"), ("Grind", "GrindEdges"), ("Search", "SearchRooms"), ("Muck", "MuckOut"), ("Paint", "PaintWalls"), ("Dig", "DigFooting"), ("Roof", "ShingleRoof")):
        stage(task, (0, -56, 92), (0, -3, 0), [piece("Under"), piece("Tile" + name), piece("Dirt" + name), piece("Tool" + name)], fov=42, area=((-36, 24, 0), (36, -24, 0)), step_back=0)


# ---------- paper on a desk ----------
def papers():
    """Seen straight from above, so the writing the game lays on the paper lines up with it."""
    p = Prop("Desk")
    p.block(0, 0, -2, 190, 120, 4, M("Table"), 0.2)
    p.done()
    p = Prop("Clipboard")
    p.block(0, 0, 0.3, 37, 27, 0.6, M("Walnut"), 0.25)
    p.block(0, -0.6, 0.68, 35, 24.4, 0.1, M("Paper"), 0)
    p.block(0, 12.2, 1.1, 11, 2.4, 0.9, M("Chrome"), 0.3)
    p.done()
    p = Prop("Notebook")
    p.block(0.2, -0.2, 0.4, 37, 26.4, 0.8, M("Blue"), 0.2)
    p.block(0, -0.4, 0.9, 35.6, 25.2, 0.3, M("Paper"), 0.05)
    for i in range(17):
        p.cord([(-16.8 + 2.1 * i, 12.6, 0.7), (-16.8 + 2.1 * i, 13.2, 1.7), (-16.8 + 2.1 * i, 14, 0.7)], 0.13, M("Chrome"), 8, 4)
    p.done()
    p = Prop("Folder")
    p.block(0, 0, 0.2, 40, 28, 0.4, M("Card"), 0.1)
    p.block(12, 14.2, 0.2, 10, 1.6, 0.4, M("Card"), 0.1)
    p.block(0.4, -0.4, 0.45, 35.6, 25.0, 0.1, M("Ivory"), 0, spin=1.6)
    p.block(0, -0.6, 0.6, 35, 24.4, 0.1, M("Paper"), 0)
    p.done()
    p = Prop("Pen")
    p.lathe([(0, 0), (0.32, 1.4), (0.42, 1.8), (0.42, 12.6), (0.3, 13), (0, 13)], M("Black"), (0, 0, 0.45), (0, 90, 0), 24)
    p.done()
    p = Prop("Pencil")
    p.lathe([(0, 0), (0.1, 0.5), (0.36, 1.8)], M("Pine"), (0, 0, 0.4), (0, 90, 0), 6)
    p.lathe([(0.36, 1.8), (0.36, 15)], M("Yellow"), (0, 0, 0.4), (0, 90, 0), 6)
    p.lathe([(0.38, 15), (0.38, 16.4), (0, 16.4)], M("RedPlastic"), (0, 0, 0.4), (0, 90, 0), 16)
    p.done()
    p = Prop("Mug")
    p.lathe([(0, 0), (3.6, 0), (4, 0.5), (4.1, 9.4), (3.9, 9.6), (3.7, 9.4), (3.6, 1)], M("Ivory"), sides=56)
    p.lathe([(0, 7.8), (3.7, 7.8)], M("Mud"), sides=40)
    p.cord([(3.9, 0, 7.6), (6.6, 0, 7), (6.8, 0, 3.6), (3.9, 0, 2.4)], 0.6, M("Ivory"), 12, 6)
    p.done()
    p = Prop("Coins")
    for i in range(13):
        p.disc(rnd_coin(i), 0.18, M("Brass" if i % 3 == 0 else "Steel"), (4.4 * math.sin(i * 2.4), 3.6 * math.cos(i * 1.7), 0.19 * (i % 3)), (0, 0, 0), 0.04, 28)
    p.done()
    p = Prop("Stamp")
    p.block(0, 0, 1, 6, 3.4, 2, M("Black"), 0.3)
    p.lathe([(0.9, 2), (0.8, 5), (1.8, 7), (1.6, 8.6), (0, 9.2)], M("Oak"), sides=32)
    p.done()
    sheet = ((-16.8, 11.0, 0.75), (16.8, -12.2, 0.75))
    for paper, tasks, things in (
            ("Clipboard", "CheckDelivery StockShelves EmptyBins LockUp ReadCharts DeliverTrays SizeUpScene HandOver GearUp MixFeed CountHerd GradePotatoes ScaleLogs GradeBoards PickTree FirstAid WriteReport TakeStatement",
             [piece("Pen", (21, -9, 0), (0, 0, 74)), piece("Mug", (-27, -7, 0), (0, 0, 130))]),
            ("Notebook", "Lesson Exam ShelveBooks SortReturns HelpReader", [piece("Pencil", (21, -9, 0), (0, 0, 78)), piece("Mug", (-27, -7, 0), (0, 0, 130))]),
            ("Notebook", "RingUp HandShoes WorkCounter AnswerCalls", [piece("Coins", (27, 3, 0)), piece("Pen", (-22, -8, 0), (0, 0, 100))]),
            ("Folder", "FindLaw DigRecords CheckPapers", [piece("Stamp", (28, 6, 0), (0, 0, 20)), piece("Pen", (-24, -8, 0), (0, 0, 100))])):
        stage(tasks, (-5.5, -0.5, 76), (-5.5, -0.4, 0), [piece("Desk"), piece(paper), *things], fov=42, area=sheet, step_back=0)


def rnd_coin(i):
    return (1.05, 1.2, 0.9, 1.2)[i % 4]
