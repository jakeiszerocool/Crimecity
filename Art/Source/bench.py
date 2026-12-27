"""Models the close-up scenes that the mini-games are played in, and exports them. Lengths here are centimeters.

  python bench.py                  build Art/Export/CityKitBench.glb and Source/CrimeTown/World/BenchStages.inl
  python bench.py PickLock Cook    also render those two to Art/Previews/bench/

A stage is a small set in front of the camera: a lock on a door, a scale on a table. x is right, y is away from you, z is up.
Pieces move by themselves: turn("Dial", "Y", -70, 70) turns a piece as the dial goes from one end to the other. ATownBench does
the same sums in the game, so what this renders is what the game shows. bench_sets.py lists the stages.

What a piece can follow, all from 0 to 1:
  Dial    where the pick or the knob stands          Give   how far the last try got, springing back
  Click   how close a safe or a wound feels          Level  how full it is
  Swing   where the moving mark stands               Target the middle of the good part
  Off     Swing against Target: 0.5 is dead on       Act    kicks to 1 at every try and falls back
  Good    the same, for a try that worked            Round  how much of the job is done
  Wave    slowly back and forth, all the time        Pour   1 while something runs
"""
import math
import os
import random
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Euler, Matrix, Vector

import build_kit
from build_kit import ART, HERE, KIT, MATS, ROOT, Part, plain, textured

STAGES = {}
SAMPLE = {"Dial": 0.62, "Give": 0.45, "Click": 0.7, "Level": 0.55, "Swing": 0.5, "Target": 0.5, "Off": 0.5, "Act": 0.0, "Good": 0.0, "Round": 0.4, "Wave": 0.5, "Pour": 1.0}


# ---------- textures ----------
def make_textures():
    """Brushed metal, skin, rough cloth, wood without seams and bare dirt, 1024 dots wide and repeating."""
    from PIL import Image
    n, rng = 1024, np.random.default_rng(3)

    def soft(shape, across, down):
        """Noise that repeats, blurred by this many dots each way."""
        spectrum = np.fft.fft2(rng.standard_normal(shape))
        fy, fx = np.fft.fftfreq(shape[0])[:, None], np.fft.fftfreq(shape[1])[None, :]
        out = np.real(np.fft.ifft2(spectrum * np.exp(-2 * (math.pi ** 2) * ((fx * across) ** 2 + (fy * down) ** 2))))
        return (out - out.mean()) / out.std()

    def save(name, color, height, rough, metal):
        dx, dy = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2, (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / 2
        normal = np.dstack((-dx, dy, np.ones_like(dx)))
        normal /= np.linalg.norm(normal, axis=2, keepdims=True)
        orm = np.dstack((np.ones_like(rough), np.clip(rough, 0.05, 1), np.full_like(rough, metal)))
        for kind, data in (("BC", color), ("N", normal * 0.5 + 0.5), ("ORM", orm)):
            Image.fromarray((np.clip(data, 0, 1) * 255).astype("uint8")).save(os.path.join(HERE, "textures", f"T_{name}_{kind}.jpg"), quality=88)

    streaks, blot, fine = soft((n, n), 60, 0.6), soft((n, n), 50, 50), soft((n, n), 1.2, 1.2)
    scratches = np.zeros((n, n))
    for _ in range(260):
        x, y, a, long = rng.integers(n), rng.integers(n), rng.normal(0, 0.5), rng.integers(20, 160)
        for t in range(long):
            scratches[int(y + t * math.sin(a)) % n, int(x + t * math.cos(a)) % n] = rng.uniform(0.4, 1)
    gray = 0.72 + 0.02 * streaks + 0.03 * blot - 0.10 * scratches
    save("Brushed", np.dstack((gray, gray, gray)), 0.05 * streaks - 0.5 * scratches, 0.34 + 0.04 * streaks + 0.07 * blot + 0.2 * scratches, 1.0)
    pores = np.clip(soft((n, n), 2.2, 2.2), -1, 3)
    skin = 1 + 0.035 * soft((n, n), 40, 40) + 0.02 * soft((n, n), 9, 9) - 0.02 * pores
    save("Skin", np.dstack((0.80 * skin + 0.012 * soft((n, n), 25, 25), 0.585 * skin, 0.47 * skin)), -0.35 * pores + 0.3 * fine * 0.3, 0.46 + 0.05 * pores, 0.0)
    u, v = np.meshgrid(np.arange(n), np.arange(n))
    weave = np.sin(u * math.tau * 64 / n) * np.sin(v * math.tau * 64 / n)
    thread = 0.86 + 0.08 * weave + 0.05 * soft((n, n), 12, 1.5) + 0.05 * soft((n, n), 1.5, 12)
    save("Weave", np.dstack((thread, thread, thread)), 1.6 * weave + 0.3 * fine, np.full((n, n), 0.92), 0.0)
    bend = soft((n, n), 160, 14)
    rings = 0.5 + 0.5 * np.sin(5.5 * bend + 0.35 * soft((n, n), 200, 2.5))
    pore = np.clip(soft((n, n), 26, 0.8) - 1.1, 0, 2)
    grain = 0.80 + 0.16 * rings + 0.035 * soft((n, n), 70, 1.5) - 0.12 * pore
    save("Grain", np.dstack((0.93 * grain, 0.80 * grain ** 1.25, 0.62 * grain ** 1.6)), -0.5 * pore + 0.1 * rings, 0.55 + 0.08 * rings, 0.0)
    clods = soft((n, n), 9, 9) + 0.8 * soft((n, n), 3.5, 3.5) + 0.4 * fine
    earth = 1 + 0.13 * clods + 0.05 * soft((n, n), 50, 50)
    save("Dirt", np.dstack((0.36 * earth, 0.262 * earth, 0.185 * earth)), 2.2 * clods, 0.93 - 0.02 * clods, 0.0)


# ---------- shapes ----------
class Prop(Part):
    """A Part in centimeters, with the round and bent shapes tools are made of."""

    def __init__(self, name):
        super().__init__("Bench" + name)

    def block(self, x, y, z, wide, deep, tall, mat, bevel=0.15, spin=0.0, turn=None, segments=3):
        """A box around its middle. turn is an Euler in degrees."""
        t = bmesh.new()
        bmesh.ops.create_cube(t, size=1)
        for v in t.verts:
            v.co = Vector((v.co.x * wide, v.co.y * deep, v.co.z * tall))
        if bevel:
            bmesh.ops.bevel(t, geom=t.edges[:], offset=min(bevel, min(wide, deep, tall) * 0.45), segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True)
        self.place(t, (x, y, z), turn or (0, 0, spin), mat)

    def place(self, t, where, turn, mat):
        spin = Euler([math.radians(a) for a in turn]).to_matrix()
        for v in t.verts:
            v.co = (spin @ v.co + Vector(where)) / 100
        self._take(t, mat)

    def lathe(self, rings, mat, where=(0, 0, 0), turn=(0, 0, 0), sides=64, part=360.0):
        """Spins an outline of (radius, height) around the up axis. turn=(90, 0, 0) makes up point at you."""
        t = bmesh.new()
        full = part >= 360
        count = sides if full else sides + 1
        loops = []
        for r, h in rings:
            if r < 1e-4:
                loops.append([t.verts.new((0, 0, h))] * count)
            else:
                loops.append([t.verts.new((r * math.cos(math.radians(part) * i / sides), r * math.sin(math.radians(part) * i / sides), h)) for i in range(count)])
        for low, high in zip(loops, loops[1:]):
            for i in range(sides):
                j = (i + 1) % count
                quad = []
                for v in (low[i], low[j], high[j], high[i]):
                    if v not in quad:
                        quad.append(v)
                if len(quad) > 2:
                    t.faces.new(quad)
        self.place(t, where, turn, mat)

    def flame(self, where, r, tall, mat, seed=0, sides=20, steps=26):
        """One tongue of fire: fat near the bottom, pinched and bent more and more toward the tip."""
        dice = random.Random(seed)
        lean, curl, turn, twist = dice.uniform(-0.9, 0.9), dice.uniform(0.5, 1.0) * r, dice.uniform(0, 6.28), dice.uniform(1.5, 3.0)
        t = bmesh.new()
        loops = []
        for k in range(steps + 1):
            up = k / steps
            wide = r * (math.sin(math.pi * min(1.0, up * 0.86 + 0.14) ** 0.62)) ** 1.15 * (1 + 0.10 * math.sin(up * 11 + turn))
            x = lean * r * up * up + curl * up * math.sin(up * 5.0 + turn)
            y = 0.35 * curl * up * math.cos(up * 4.0 + turn)
            if k == steps:
                loops.append([t.verts.new((x, y, tall))] * sides)
                continue
            ring = []
            for i in range(sides):
                a = 2 * math.pi * i / sides
                fold = wide * (1 + 0.20 * up * math.cos(3 * a + twist * up * 3))
                ring.append(t.verts.new((x + fold * math.cos(a), y + 0.7 * fold * math.sin(a), tall * up)))
            loops.append(ring)
        for low, high in zip(loops, loops[1:]):
            for i in range(sides):
                quad = []
                for v in (low[i], low[(i + 1) % sides], high[(i + 1) % sides], high[i]):
                    if v not in quad:
                        quad.append(v)
                t.faces.new(quad)
        self.place(t, where, (0, 0, 0), mat)

    def disc(self, r, thick, mat, where=(0, 0, 0), turn=(90, 0, 0), bevel=0.1, sides=64, hole=0.0):
        """A coin facing you: its back is at `where` and it sticks out toward you."""
        b = min(bevel, thick * 0.45)
        rings = [(hole, 0), (r, 0), (r, thick - b), (r - b * 0.3, thick - b * 0.3), (r - b, thick), (hole, thick)]
        self.lathe(rings + ([(hole, 0)] if hole else []), mat, where, turn, sides)

    def cord(self, points, r, mat, sides=12, smooth=6, ends=None):
        """A round bar or wire through these points, bent smoothly. ends is a smaller radius at the last point."""
        points = [Vector(p) for p in points]
        path = []
        for i in range(len(points) - 1):
            a, b, c, d = points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, len(points) - 1)]
            for s in range(smooth):
                u = s / smooth
                path.append(0.5 * ((2 * b) + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - a - 3 * c + d) * u ** 3))
        path.append(points[-1])
        t = bmesh.new()
        loops, side = [], None
        for i, p in enumerate(path):
            ahead = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
            side = (ahead.orthogonal() if side is None else side - ahead * side.dot(ahead)).normalized()
            other = ahead.cross(side)
            size = r if ends is None else r + (ends - r) * i / (len(path) - 1)
            loops.append([t.verts.new(p + (side * math.cos(math.tau * k / sides) + other * math.sin(math.tau * k / sides)) * size) for k in range(sides)])
        for low, high in zip(loops, loops[1:]):
            for k in range(sides):
                t.faces.new((low[k], low[(k + 1) % sides], high[(k + 1) % sides], high[k]))
        t.faces.new(loops[0][::-1])
        t.faces.new(loops[-1])
        self.place(t, (0, 0, 0), (0, 0, 0), mat)

    def sheet(self, outline, thick, mat, where=(0, 0, 0), turn=(0, 0, 0), bevel=0.05):
        """A flat shape cut from a plate: outline is (x, z) as you see it, and it goes `thick` toward you from `where`."""
        t = bmesh.new()
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1]))
        outline = outline if area > 0 else outline[::-1]
        front = t.faces.new([t.verts.new((x, -thick, z)) for x, z in outline])
        made = bmesh.ops.extrude_face_region(t, geom=[front])
        for v in [g for g in made["geom"] if isinstance(g, bmesh.types.BMVert)]:
            v.co.y += thick
        bmesh.ops.recalc_face_normals(t, faces=t.faces[:])
        if bevel:
            edges = [e for e in t.edges if abs(e.verts[0].co.y - e.verts[1].co.y) < 1e-6 and e.verts[0].co.y < -thick * 0.5]
            bmesh.ops.bevel(t, geom=edges, offset=min(bevel, thick * 0.4), segments=2, profile=0.5, affect="EDGES", clamp_overlap=True)
        self.place(t, where, turn, mat)

    def hill(self, wide, deep, height, mat, where=(0, 0, 0), steps=(48, 36), skirt=0.0):
        """Ground: height(x, y) over a rectangle around `where`."""
        t = bmesh.new()
        xs, ys = np.linspace(-wide / 2, wide / 2, steps[0]), np.linspace(-deep / 2, deep / 2, steps[1])
        rows = [[t.verts.new((x, y, height(x, y))) for x in xs] for y in ys]
        for a, b in zip(rows, rows[1:]):
            for i in range(len(xs) - 1):
                t.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        if skirt:
            rim = rows[0] + [r[-1] for r in rows[1:]] + rows[-1][-2::-1] + [r[0] for r in rows[-2:0:-1]]
            low = [t.verts.new((v.co.x, v.co.y, -skirt)) for v in rim]
            for i in range(len(rim)):
                j = (i + 1) % len(rim)
                t.faces.new((low[i], low[j], rim[j], rim[i]))
        self.place(t, where, (0, 0, 0), mat)

    def lump(self, where, r, mat, stretch=(1, 1, 1), lumps=0.0, detail=3, seed=0, turn=(0, 0, 0)):
        from mathutils import noise
        t = bmesh.new()
        bmesh.ops.create_icosphere(t, subdivisions=detail, radius=1)
        for v in t.verts:
            v.co *= r * (1 + lumps * noise.noise(v.co * 1.7 + Vector((seed * 7.1, seed * 3.3, 0))))
            v.co = Vector((v.co.x * stretch[0], v.co.y * stretch[1], v.co.z * stretch[2]))
        self.place(t, where, turn, mat)

    def words(self, text, where, size, mat, turn=(90, 0, 0), deep=0.02, align="CENTER"):
        """Raised letters facing you. Only for numbers and markings on tools, never for names."""
        curve = bpy.data.curves.new("t", "FONT")
        curve.body, curve.size, curve.extrude, curve.resolution_u = text, size, deep, 3
        curve.align_x, curve.align_y = align, "CENTER"
        curve.font = bpy.data.fonts.load(os.path.join(ROOT, "Content", "UI", "Fonts", "LibreFranklin-Bold.ttf"), check_existing=True)
        o = bpy.data.objects.new("t", curve)
        bpy.context.collection.objects.link(o)
        mesh = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        t = bmesh.new()
        t.from_mesh(mesh)
        bpy.data.objects.remove(o)
        self.place(t, where, turn, mat)


# ---------- stages ----------
def turn(drive, axis, a, b):
    return drive, "Turn" + axis, a, b


def move(drive, axis, a, b):
    return drive, "Move" + axis, a, b


def grow(drive, axis, a, b):
    """axis is X, Y, Z or All."""
    return drive, "Grow" + axis, a, b


def show(drive, a, b):
    return drive, "Show", a, b


def piece(mesh, at=(0, 0, 0), spin=(0, 0, 0), *motions, size=1.0, on=None):
    """on is the number of an earlier piece in the stage to ride on."""
    return {"mesh": mesh, "at": at, "spin": spin, "motions": motions, "size": size, "on": on}


def stage(tasks, eye, look, pieces, fov=38.0, area=None, screen=None, focus=None, light=(1.0, 0.94, 0.86), step_back=1.3):
    """tasks: the mini-games played here. eye and look: where the camera is and what it looks at.
    area: opposite corners of the part the game draws in: the paper, the grid, the wires, or the height a level rises through.
    screen: opposite corners of a display with a number on it."""
    names = tasks.split()
    if step_back:
        eye = tuple(b + (a - b) * step_back for a, b in zip(eye, look))
    STAGES[names[0]] = {"tasks": names, "eye": eye, "look": look, "fov": fov, "pieces": pieces, "area": area, "screen": screen,
                        "focus": focus or math.dist(eye, look), "light": light}


# ---------- output ----------
def number(v):
    text = f"{v:.4g}"
    return (text if "." in text or "e" in text else text + ".0") + "f"


def write_stages():
    """The same stages for the game. Unreal is left-handed, so y flips."""
    drives, moves = list(SAMPLE), ["TurnX", "TurnY", "TurnZ", "MoveX", "MoveY", "MoveZ", "GrowX", "GrowY", "GrowZ", "GrowAll", "Show"]
    spot = lambda p: f"FVector({p[0]:.2f}, {-p[1] + 0.0:.2f}, {p[2]:.2f})"
    motions, pieces, stages, cases = [], [], [], []
    for index, (name, s) in enumerate(STAGES.items()):
        first = len(pieces)
        for p in s["pieces"]:
            q = Euler([math.radians(a) for a in p["spin"]]).to_quaternion()
            pieces.append(f'{{TEXT("SM_Bench{p["mesh"]}"), {spot(p["at"])}, FQuat({-q.x + 0.0:.5f}, {q.y + 0.0:.5f}, {-q.z + 0.0:.5f}, {q.w:.5f}), {number(p["size"])}, {-1 if p["on"] is None else p["on"]}, {len(motions)}, {len(p["motions"])}}}, // {name}')
            for drive, how, a, b in p["motions"]:
                flip = -1 if how in ("TurnX", "TurnZ", "MoveY") else 1
                motions.append(f"{{EBenchDrive::{drive}, EBenchMove::{how}, {number(a * flip + 0.0)}, {number(b * flip + 0.0)}}},")
        corners = [spot(p) for pair in (s["area"], s["screen"]) for p in (pair or ((0, 0, 0), (0, 0, 0)))]
        stages.append(f'{{{spot(s["eye"])}, {spot(s["look"])}, {number(s["fov"])}, {number(s["focus"])}, {", ".join(corners)}, {first}, {len(s["pieces"])}}}, // {name}')
        cases.append(" ".join(f"case Town::Task::{t}:" for t in s["tasks"]) + f" return {index};")
    lines = ["// Made by Art/Source/bench.py. Do not edit by hand.",
             "#if defined(BENCH_KINDS)", f"enum class EBenchDrive : uint8 {{ {', '.join(drives)}, Count }};", f"enum class EBenchMove : uint8 {{ {', '.join(moves)} }};",
             "#elif defined(BENCH_MOTIONS)", *motions, "#elif defined(BENCH_PIECES)", *pieces, "#elif defined(BENCH_STAGES)", *stages, "#elif defined(BENCH_TASKS)", *cases, "#endif", ""]
    with open(os.path.join(ROOT, "Source", "CrimeTown", "World", "BenchStages.inl"), "w") as f:
        f.write("\n".join(lines))
    print(f"{len(STAGES)} stages, {len(pieces)} pieces, {len(motions)} motions")


def export():
    bpy.ops.object.select_all(action="DESELECT")
    made = []
    for name, mesh in KIT.items():
        o = bpy.data.objects.new(mesh.name, mesh)
        bpy.context.collection.objects.link(o)
        o.select_set(True)
        made.append(o)
    path = os.path.join(ART, "Export", "CityKitBench.glb")
    bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_format="GLB", export_apply=False, export_tangents=False, export_yup=True, export_animations=False)
    for o in made:
        bpy.data.objects.remove(o)
    faces = sum(len(p.vertices) - 2 for m in KIT.values() for p in m.polygons)
    print(f"CityKitBench.glb: {len(KIT)} meshes, {faces} triangles, {os.path.getsize(path) / 1e6:.1f} MB")


def pose(p, drives):
    """Where a piece stands, given what it follows. ATownBench::Pose does the same."""
    at, turned, size = Vector(p["at"]), Matrix.Identity(3), [p["size"]] * 3
    shown = True
    for drive, how, a, b in p["motions"]:
        v = min(max(drives[drive], 0), 1)
        if how == "Show":
            shown = shown and a <= v <= b
            continue
        value = a + (b - a) * v
        if how.startswith("Turn"):
            turned = turned @ Matrix.Rotation(math.radians(value), 3, how[4])
        elif how.startswith("Move"):
            at["XYZ".index(how[4])] += value
        else:
            for i in range(3) if how == "GrowAll" else ["XYZ".index(how[4])]:
                size[i] *= value
    spin = Euler([math.radians(a) for a in p["spin"]]).to_matrix()
    return Matrix.Translation(at / 100) @ (spin @ turned).to_4x4() @ Matrix.Diagonal((*[max(s, 1e-4) for s in size], 1)), shown


def render(name, folder, drives=None, width=int(os.environ.get("WIDE", 1280)), samples=int(os.environ.get("SAMPLES", 40)), backdrop=None, extra=None):
    scene, s, drives = bpy.context.scene, STAGES[name], {**SAMPLE, **(drives or {})}
    for o in list(scene.objects):
        bpy.data.objects.remove(o)
    places = []
    for p in s["pieces"]:
        matrix, shown = pose(p, drives)
        if p["on"] is not None:
            matrix, shown = places[p["on"]][0] @ matrix, shown and places[p["on"]][1]
        places.append((matrix, shown))
        if shown and "Bench" + p["mesh"] in KIT:
            o = bpy.data.objects.new(p["mesh"], KIT["Bench" + p["mesh"]])
            scene.collection.objects.link(o)
            o.matrix_world = matrix
    if extra:
        extra(scene, s, drives)
    eye, look = Vector(s["eye"]) / 100, Vector(s["look"]) / 100
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    cam.location, cam.rotation_euler = eye, (look - eye).to_track_quat("-Z", "Y").to_euler()
    cam.data.angle, cam.data.clip_start = math.radians(s["fov"]), 0.01
    cam.data.dof.use_dof, cam.data.dof.focus_distance, cam.data.dof.aperture_fstop = True, s["focus"] / 100, 5.6
    scene.camera = cam
    away = (look - eye).normalized()
    right = away.cross(Vector((0, 0, 1))).normalized()
    up = right.cross(away)

    def lamp(where, size, watts, color):
        a = bpy.data.objects.new("Lamp", bpy.data.lights.new("Lamp", "AREA"))
        a.data.size, a.data.energy, a.data.color = size, watts, color
        a.location = where
        a.rotation_euler = (look - where).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(a)

    lamp(look - away * 0.35 - right * 0.45 + up * 0.45, 0.25, 5.5, s["light"])
    lamp(look - away * 0.1 + right * 0.6 + up * 0.15, 0.3, 1.6, (0.62, 0.78, 1.0))
    world = bpy.data.worlds.new("Sky")
    world.use_nodes = True
    nt = world.node_tree
    if backdrop:
        path, coord, mix = nt.nodes.new("ShaderNodeLightPath"), nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeMixShader")
        seen, image = nt.nodes.new("ShaderNodeBackground"), nt.nodes.new("ShaderNodeTexImage")
        image.image = bpy.data.images.load(backdrop, check_existing=True)
        nt.links.new(coord.outputs["Window"], image.inputs[0])
        nt.links.new(image.outputs[0], seen.inputs[0])
        nt.links.new(path.outputs["Is Camera Ray"], mix.inputs[0])
        nt.links.new(nt.nodes["Background"].outputs[0], mix.inputs[1])
        nt.links.new(seen.outputs[0], mix.inputs[2])
        nt.links.new(mix.outputs[0], nt.nodes["World Output"].inputs[0])
    sky = nt.nodes.new("ShaderNodeTexEnvironment")
    sky.image = bpy.data.images.load(os.path.join(HERE, "textures", "T_Sky_BC.jpg"), check_existing=True)
    nt.links.new(sky.outputs[0], nt.nodes["Background"].inputs[0])
    nt.nodes["Background"].inputs[1].default_value = 0.55
    scene.world = world
    scene.render.engine = "CYCLES"
    c = scene.cycles
    c.samples, c.use_adaptive_sampling, c.adaptive_threshold, c.use_denoising, c.max_bounces = samples, True, 0.05, True, 6
    scene.view_settings.view_transform, scene.view_settings.look = "AgX", "AgX - Medium High Contrast"
    scene.render.resolution_x, scene.render.resolution_y = width, width * 9 // 16
    os.makedirs(folder, exist_ok=True)
    scene.render.filepath = os.path.join(folder, name + ".jpg")
    scene.render.image_settings.file_format, scene.render.image_settings.quality = "JPEG", 90
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    import bench_sets
    if not os.path.exists(os.path.join(HERE, "textures", "T_Brushed_BC.jpg")):
        make_textures()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bench_sets.materials()
    bench_sets.build(sys.modules["__main__"])
    missing = {p["mesh"] for s in STAGES.values() for p in s["pieces"] if "Bench" + p["mesh"] not in KIT}
    if missing:
        raise SystemExit(f"no such mesh: {', '.join(sorted(missing))}")
    if os.environ.get("ONLY_RENDER") != "1":
        write_stages()
        export()
    for view in sys.argv[1:]:
        for name in list(STAGES) if view == "all" else [view]:
            render(name, os.environ.get("RENDER_TO", os.path.join(ART, "Previews", "bench")), backdrop=os.environ.get("BACKDROP"))
