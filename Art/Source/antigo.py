"""5th Avenue in Antigo, Wisconsin, from Edison Street to Superior Street.

Lot positions and street layout are measured from OpenStreetMap (c) OpenStreetMap contributors, ODbL.
Building heights, colors and window patterns are by eye. Business names, signs and artwork are invented.

X runs east, Y runs north, in meters. X = 0 is the middle of the Sundial Market lot (735 5th Ave).
Every facade is written the way you'd read it from the street: left to right, u = 0..1.
"""
import math

import bmesh
import bpy
from mathutils import Matrix, Vector

SOUTH, NORTH = -8.0, 17.6          # building fronts
CURB_S, CURB_N = -3.9, 13.7        # curbs
CURB = 0.12
WEST, EAST = -205.0, 172.0
EDISON, CLERMONT = (-181.5, -171.5), (-27.0, -18.0)
SUPERIOR = ((124.5, 134.5), (137.5, 146.5))
SOLID = []                         # collision boxes, exported to C++
GLASS = []                         # the same for shop windows: solid, but people see through them
OPEN = {}                          # shops you can walk into, from antigo_shops.py: name -> (which door, how deep, share of the width)
INSIDE = {}                        # where those rooms are: name -> (x0, x1, ground floor height, x of the door, (X, Y, yaw))
WAY_IN = 1.0                       # how wide an open door is

S = lambda *a: a  # storefront pieces: ("w", width) window, ("d", width) door, ("p", width) pier


def materials(textured, plain):
    brick = {"Red": (0.95, 0.88, 0.85), "Orange": (1.0, 1.0, 0.85), "Brown": (0.62, 0.55, 0.55)}
    for n, t in brick.items():
        textured("Brick" + n, "Brick", 1.1, t)
    pale = {"White": (0.93, 0.93, 0.92), "Cream": (0.86, 0.78, 0.62), "Tan": (0.62, 0.45, 0.28), "Gold": (0.72, 0.40, 0.20), "Taupe": (0.50, 0.42, 0.37), "Grey": (0.55, 0.55, 0.55)}
    for n, t in pale.items():
        textured("Pale" + n, "BrickPale", 1.1, t)
    for n, t in {"Tan": (0.55, 0.44, 0.33), "Grey": (0.45, 0.43, 0.41), "White": (0.8, 0.78, 0.74), "Pink": (0.75, 0.30, 0.33), "Teal": (0.35, 0.66, 0.66)}.items():
        textured("Stone" + n, "Block", 2.6, t)
    for n, t in {"Cream": (0.85, 0.74, 0.55), "Rust": (0.55, 0.28, 0.12), "Grey": (0.42, 0.41, 0.39), "White": (0.9, 0.9, 0.88), "Lime": (0.72, 0.66, 0.54), "Pebble": (0.52, 0.42, 0.30), "Sky": (0.36, 0.55, 0.74), "Gold": (0.62, 0.45, 0.24)}.items():
        textured("Stucco" + n, "Stucco", 3.0, t)
    for n, t in {"Navy": (0.045, 0.075, 0.18), "Blue": (0.05, 0.09, 0.32), "Red": (0.38, 0.045, 0.045), "White": (0.88, 0.88, 0.86), "Tan": (0.55, 0.38, 0.22), "Yellow": (0.80, 0.55, 0.16), "Cream": (0.85, 0.76, 0.58), "Grey": (0.45, 0.46, 0.46), "Log": (0.52, 0.26, 0.08), "Charcoal": (0.05, 0.055, 0.06)}.items():
        textured("Siding" + n, "Siding", 1.0, t)
    for n, t in {"Brown": (0.38, 0.22, 0.14), "Red": (0.52, 0.20, 0.14), "Grey": (0.40, 0.34, 0.28)}.items():
        textured("Shingle" + n, "Shingle", 2.0, t)
    textured("Grass", "Grass", 5.0, (0.72, 0.90, 1.0))
    textured("Pavers", "Brick", 1.1, (0.85, 0.75, 0.75))
    textured("Mulch", "Gravel", 1.5, (0.62, 0.16, 0.10))
    for n, c in {"Navy": (0.012, 0.022, 0.075), "Black": (0.012, 0.012, 0.014), "Green": (0.02, 0.09, 0.05), "Maroon": (0.17, 0.012, 0.02), "Blue": (0.02, 0.16, 0.62), "White": (0.75, 0.74, 0.70), "Gold": (0.62, 0.42, 0.10), "Red": (0.45, 0.03, 0.025), "Olive": (0.20, 0.20, 0.09), "Brown": (0.10, 0.045, 0.025), "Cream": (0.72, 0.60, 0.40), "Teal": (0.12, 0.32, 0.33)}.items():
        plain("Paint" + n, c, 0.62)
    plain("Interior", (0.10, 0.085, 0.07), 0.9)
    plain("Shade", (0.50, 0.47, 0.42), 0.9)
    plain("PaneDark", (0.02, 0.028, 0.035), 0.06)
    plain("Bulb", (1.0, 0.78, 0.5), glow=4)


def quad(p, pts, mat, thick=0.03):
    """A thin panel through four corners."""
    t = bmesh.new()
    a = [t.verts.new(q) for q in pts]
    n = (Vector(pts[1]) - Vector(pts[0])).cross(Vector(pts[3]) - Vector(pts[0])).normalized() * thick
    b = [t.verts.new(Vector(q) - n) for q in pts]
    t.faces.new(a)
    t.faces.new(b[::-1])
    for i in range(4):
        t.faces.new((a[i], b[i], b[(i + 1) % 4], a[(i + 1) % 4]))
    bmesh.ops.recalc_face_normals(t, faces=t.faces[:])
    p._take(t, mat)


def profile(p, pts, y0, y1, mat):
    """Extrudes an outline drawn on the facade (x, z) from y0 to y1."""
    t = bmesh.new()
    a, b = [t.verts.new((x, y1, z)) for x, z in pts], [t.verts.new((x, y0, z)) for x, z in pts]
    t.faces.new(a)
    t.faces.new(b[::-1])
    for i in range(len(pts)):
        t.faces.new((a[i], b[i], b[(i + 1) % len(pts)], a[(i + 1) % len(pts)]))
    bmesh.ops.recalc_face_normals(t, faces=t.faces[:])
    p._take(t, mat)


def slope(p, x0, x1, top, low, out, mat, second=None, drop=0.0, y=0.0):
    """Awning or little roof. A second color makes stripes; drop adds a hanging edge."""
    n = max(1, round((x1 - x0) / 0.36)) if second else 1
    for i in range(n):
        a, b, m = x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n, second if i % 2 else mat
        quad(p, [(a, y, top), (b, y, top), (b, y + out, low), (a, y + out, low)][::-1], m, 0.02)
        if drop:
            p.box(a, b, y + out - 0.015, y + out, low - drop, low, m)
    for x in (x0, x1):
        profile(p, [(0, 0)] * 0 or [(x - 0.01, top), (x + 0.01, top), (x + 0.01, top - 0.02), (x - 0.01, top - 0.02)], y, y + 0.02, mat)
        t = bmesh.new()
        t.faces.new([t.verts.new(q) for q in ((x, y, top), (x, y + out, low), (x, y, low))])
        p._take(t, mat)
        t = bmesh.new()
        t.faces.new([t.verts.new(q) for q in ((x, y, top), (x, y, low), (x, y + out, low))])
        p._take(t, mat)


def window(p, x, z, w, h, frame="PaintWhite", trim=None, style="hung", y=0.0):
    x0, x1 = x - w / 2, x + w / 2
    f = 0.07
    for a, b, c, d in ((x0, x0 + f, z, z + h), (x1 - f, x1, z, z + h), (x0, x1, z, z + f), (x0, x1, z + h - f, z + h)):
        p.box(a, b, y - 0.2, y - 0.1, c, d, frame)
    if style == "boarded":
        p.box(x0, x1, y - 0.16, y - 0.13, z, z + h, frame)
    else:
        p.box(x0, x1, y - 0.18, y - 0.17, z, z + h, "PaneDark")
        if style == "hung":
            p.box(x0, x1, y - 0.17, y - 0.12, z + h * 0.48, z + h * 0.48 + 0.06, frame)
            if int(abs(x * 7) + w * 10) % 3:
                p.box(x0 + f, x1 - f, y - 0.169, y - 0.165, z + h * 0.54, z + h - f, "Shade")
        elif style == "pair":
            p.box(x - 0.04, x + 0.04, y - 0.18, y - 0.1, z, z + h, frame)
            p.box(x0, x1, y - 0.17, y - 0.12, z + h * 0.48, z + h * 0.48 + 0.06, frame)
        elif style == "triple":
            for q in (x0 + w * 0.27, x1 - w * 0.27):
                p.box(q - 0.04, q + 0.04, y - 0.18, y - 0.1, z, z + h, frame)
    if trim:
        p.box(x0 - 0.12, x1 + 0.12, y - 0.05, y + 0.06, z + h, z + h + 0.24, trim)
        p.box(x0 - 0.1, x1 + 0.1, y - 0.08, y + 0.1, z - 0.13, z, trim)


def arch(p, x, z, w, h, fill, ring, y=0.0):
    """A rounded panel or window, with a ring of brick around the top."""
    r, n = w / 2, 14
    top = [(x + r * math.cos(math.pi * i / n), z + h - r * 0.55 + r * 0.55 * math.sin(math.pi * i / n)) for i in range(n + 1)]
    profile(p, [(x - r, z), (x + r, z)] + top, y, y + 0.02, fill)
    for (a, b), (c, d) in zip(top, top[1:]):
        m = Vector((x, z + h - r * 0.55))
        o = [(q[0] + (q[0] - m.x) * 0.13, q[1] + (q[1] - m.y) * 0.2 + 0.03) for q in ((a, b), (c, d))]
        profile(p, [(a, b), o[0], o[1], (c, d)], y, y + 0.07, ring)


def cornice(p, w, h, kind, mat, wall):
    a, b = -w / 2, w / 2
    if kind == "cap":
        p.box(a - 0.04, b + 0.04, -0.34, 0.08, h, h + 0.14, mat)
    elif kind == "ledge":
        p.box(a - 0.04, b + 0.04, -0.34, 0.08, h, h + 0.12, mat)
        p.box(a, b, 0, 0.2, h - 0.62, h - 0.46, mat)
        p.box(a, b, 0, 0.1, h - 0.76, h - 0.62, mat)
    elif kind == "bracket":
        p.box(a - 0.06, b + 0.06, -0.3, 0.55, h - 0.05, h + 0.12, mat)
        p.box(a, b, 0, 0.16, h - 0.85, h - 0.05, mat)
        p.box(a, b, 0, 0.24, h - 0.95, h - 0.85, mat)
        n = max(4, int(w / 0.9))
        for i in range(n + 1):
            x = a + 0.12 + (w - 0.24) * i / n
            profile(p, [(x - 0.07, h - 0.05), (x + 0.07, h - 0.05), (x + 0.07, h - 0.6), (x - 0.07, h - 0.6)], 0.1, 0.42, mat)
    elif kind == "dentil":
        p.box(a - 0.05, b + 0.05, -0.3, 0.4, h - 0.02, h + 0.14, mat)
        p.box(a, b, 0, 0.2, h - 0.3, h - 0.02, mat)
        for i in range(int(w / 0.3)):
            p.box(a + 0.05 + i * 0.3, a + 0.2 + i * 0.3, 0.2, 0.32, h - 0.2, h - 0.02, mat)
    elif kind == "corbel":  # stepped brick with end posts
        for i in range(5):
            p.box(a, b, 0, 0.05 + i * 0.045, h - 1.1 + i * 0.2, h - 0.9 + i * 0.2, mat)
        for i in range(int(w / 0.42)):
            p.box(a + 0.1 + i * 0.42, a + 0.3 + i * 0.42, 0, 0.2, h - 1.4, h - 1.1, mat)
        p.box(a - 0.05, b + 0.05, -0.3, 0.3, h - 0.1, h + 0.08, mat)
        for x in (a + 0.18, b - 0.18):
            p.box(x - 0.2, x + 0.2, -0.3, 0.34, h - 1.5, h + 0.45, mat)
            p.ball((x, 0.02, h + 0.55), 0.2, mat)
    elif kind in ("curve", "gable"):  # raised middle
        rise, half = (0.75, w * 0.26) if kind == "curve" else (1.0, w * 0.22)
        n = 12
        hump = [(half * math.cos(math.pi * i / n), h + rise * math.sin(math.pi * i / n)) for i in range(n + 1)] if kind == "curve" else [(half, h), (half, h + rise * 0.5), (0, h + rise), (-half, h + rise * 0.5), (-half, h)]
        profile(p, hump, -0.3, 0, wall)
        for (c, d), (e, f) in zip(hump, hump[1:]):
            quad(p, [(c, 0.08, d + 0.1), (e, 0.08, f + 0.1), (e, -0.34, f + 0.1), (c, -0.34, d + 0.1)], mat, 0.1)
        for c, d in ((a - 0.04, -half), (half, b + 0.04)):
            p.box(c, d, -0.34, 0.08, h, h + 0.12, mat)
        p.box(a, b, 0, 0.16, h - 0.75, h - 0.58, mat)
    elif kind == "temple":  # classical pediment
        p.box(a - 0.3, b + 0.3, -0.3, 0.5, h - 1.0, h - 0.75, mat)
        p.box(a, b, 0, 0.2, h - 1.7, h - 1.0, "StuccoWhite")
        half = w * 0.36
        profile(p, [(-half, h - 0.75), (half, h - 0.75), (0, h + 1.1)], -0.2, 0.2, wall)
        for s in (-1, 1):
            quad(p, [(s * half * 1.08, 0.55, h - 0.72), (0, 0.55, h + 1.28), (0, -0.25, h + 1.28), (s * half * 1.08, -0.25, h - 0.72)], mat, 0.2)


def storefront(p, w, top, pieces, frame, bulk, wall, lit=False, open_door=None, room=None):
    """Shop windows and doors between y = 0 and a dark room behind, or a real room if one is given as (x0, x1). Returns where the open door is and what is solid."""
    a = -w / 2
    total = sum(q[1] for q in pieces)
    left = 1.0
    sill = 0.55
    way, solid, clear = None, [], []
    for number, (kind, size, *extra) in enumerate(pieces):
        x1 = a + w * left
        left -= size / total
        x0 = a + w * left
        if kind == "p":
            p.box(x0, x1, -0.35, 0, 0, top, extra[0] if extra else wall)
            solid.append((x0, x1, -0.35, 0, 0, top))
            continue
        head = top - 0.45 if kind != "d" else 2.35
        p.box(x0, x1, -0.3, -0.02, head, top, wall)
        if kind == "w":
            p.box(x0, x1, -0.32, 0.02, 0, sill, bulk)
            n = max(1, round((x1 - x0) / 1.25))
            for i in range(n + 1):
                x = x0 + (x1 - x0) * i / n
                p.box(max(x0, x - 0.035), min(x1, x + 0.035), -0.16, -0.06, sill, head, frame)
            for z in (sill, head - 0.07):
                p.box(x0, x1, -0.16, -0.06, z, z + 0.07, frame)
            p.box(x0, x1, -0.115, -0.105, sill, head, "Glass")
            solid += [(x0, x1, -0.32, 0.02, 0, sill), (x0, x1, -0.3, -0.02, head, top)]
            clear.append((x0, x1, -0.2, -0.05, sill, head))
            if room and x0 < room[1] and x1 > room[0]:
                p.box(max(x0, room[0]), min(x1, room[1]), -0.62, -0.32, sill - 0.05, sill, "Boards")
                continue
            p.box(x0, x1, -1.1, -1.05, 0.0, head, "Interior" if not lit else "Shade")
            for i in range(n):  # things in the window
                c = x0 + (x1 - x0) * (i + 0.5) / n
                k = int(abs(c) * 13) % 4
                p.box(c - 0.28, c + 0.28, -0.75, -0.4, sill, sill + (0.35, 0.8, 0.5, 1.15)[k], ("Wood", "PaintCream", "Cardboard", "PaintTeal")[k])
        else:
            deep = extra[1] if len(extra) > 1 else 0.6
            solid += [(x0, x0 + 0.05, -deep, 0, 0, top), (x1 - 0.05, x1, -deep, 0, 0, top), (x0, x1, -deep, 0, head, top)]
            p.box(x0, x0 + 0.05, -deep, -0.02, 0, head, wall)
            p.box(x1 - 0.05, x1, -deep, -0.02, 0, head, wall)
            c, d = (x0 + x1) / 2, min(0.95, x1 - x0 - 0.1)
            leaf = extra[0] if extra else frame
            if number == open_door:
                way, d = c, min(WAY_IN, x1 - x0 - 0.1)
                sides = [(x0, c - d / 2, -deep - 0.08, -deep, 0, top - 0.3), (c + d / 2, x1, -deep - 0.08, -deep, 0, top - 0.3), (c - d / 2, c + d / 2, -deep - 0.08, -deep, 2.22, top - 0.3)]
                for box in sides:
                    p.box(*box, wall)
                solid += sides
                for e, f in ((c - d / 2, c - d / 2 + 0.05), (c + d / 2 - 0.05, c + d / 2)):
                    p.box(e, f, -deep - 0.1, -deep + 0.03, 0, 2.22, leaf)
                p.box(c - d / 2, c + d / 2, -deep - 0.1, -deep + 0.03, 2.17, 2.22, leaf)
                hinge, back = c + d / 2 - 0.05, -deep - 0.1  # propped open, into the shop
                for e, f, g, h in ((0, 0.12, 0.02, 2.15), (d - 0.22, d - 0.1, 0.02, 2.15), (0.12, d - 0.22, 0.02, 0.35), (0.12, d - 0.22, 2.02, 2.15)):
                    p.box(hinge - 0.045, hinge, back - f, back - e, g, h, leaf)
                p.box(hinge - 0.027, hinge - 0.018, back - d + 0.22, back - 0.12, 0.35, 2.02, "Glass")
                p.tube((hinge - 0.08, back - d + 0.17, 0.9), (hinge - 0.08, back - d + 0.17, 1.25), 0.012, "Chrome", sides=8)
                p.box(x0, x1, -deep, 0, 0, 0.012, "Concrete")
                continue
            solid.append((x0, x1, -deep - 0.06, -deep, 0, top))
            p.box(x0, x1, -deep - 0.06, -deep - 0.01, 0, head, wall)
            for e, f, g, h in ((c - d / 2, c - d / 2 + 0.13, 0.02, 2.2), (c + d / 2 - 0.13, c + d / 2, 0.02, 2.2), (c - d / 2, c + d / 2, 0.02, 0.55), (c - d / 2, c + d / 2, 2.05, 2.2)):
                p.box(e, f, -deep - 0.01, -deep + 0.04, g, h, leaf)
            p.box(c - d / 2, c + d / 2, -deep - 0.01, -deep + 0.005, 0.5, 2.1, "PaneDark")
            p.tube((c - d / 2 + 0.07, -deep + 0.07, 0.95), (c - d / 2 + 0.07, -deep + 0.07, 1.25), 0.012, "Chrome", sides=8)
    return way, solid, clear


def sign(p, words, z, size, board=None, ink="PaintWhite", u=0.5, w=0.0, y=0.1):
    x = w / 2 - u * w if w else 0
    half = len(words) * size * 0.27 + 0.25
    if board:
        p.box(x - half, x + half, 0, y, z - size * 0.72, z + size * 0.72, board)
    p.text(words, x, y + 0.01, z, size, ink, 0.012)


def building(Part, name, w, h, depth, wall, side=None, ground=3.4, rows=(), top="cap", trim="Concrete", front=None, frame="PaintBlack", bulk=None, base=None, extra=None):
    """One lot. rows: (u, width, height, sill height above the ground floor, frame, trim, style)."""
    p = Part(name)
    a, b = -w / 2, w / 2
    side = side or wall
    holes = [(b - u * w - ww / 2, b - u * w + ww / 2, ground + z, ground + z + hh) for u, ww, hh, z, *_ in rows]
    p.wall(a, b, ground, h, -0.3, 0, holes, wall)
    for u, ww, hh, z, fr, tr, st in rows:
        window(p, b - u * w, ground + z, ww, hh, fr, tr, st)
    p.box(a, a + 0.25, -depth, -0.3, 0, h, side)
    p.box(b - 0.25, b, -depth, -0.3, 0, h, side)
    p.box(a, b, -depth, -depth + 0.25, 0, h, side)
    p.box(a + 0.25, b - 0.25, -depth + 0.25, -0.3, h - 0.6, h - 0.5, "Asphalt")
    if front:
        opens, deep, share = OPEN.get(name, (None, 0, (0, 1)))
        room = (max(a + 0.28, b - share[1] * w), min(b - 0.28, b - share[0] * w)) if deep else None
        way, solid, clear = storefront(p, w, ground, front, frame, bulk or wall, base or wall, open_door=opens, room=room)
        if deep:
            solid += [(a, a + 0.25, -depth, 0, 0, h), (b - 0.25, b, -depth, 0, 0, h), (a, b, -depth, -deep - 0.03, 0, h), (a, b, -deep, 0, ground - 0.25, h)]
            INSIDE[name] = [*room, ground, way, solid, clear]
    cornice(p, w, h, top, trim, wall)
    if extra:
        extra(p, a, b)
    p.done()


def even(n, w, h, z, frame="PaintWhite", trim=None, style="hung", lo=0.0, hi=1.0):
    return [(lo + (hi - lo) * (i + 0.5) / n, w, h, z, frame, trim, style) for i in range(n)]


def buildings(Part, put):
    lots = []

    def lot(name, x0, x1, north, h, wall, depth=24.0, **kw):
        building(Part, name, x1 - x0, h, depth, wall, **kw)
        lots.append((name, x0, x1, north, h, depth))

    N, _ = True, False
    # ---------- 800 block, north side, west to east ----------
    def e(p, a, b):
        quad(p, [(a, 0.9, 3.0), (b, 0.9, 3.0), (b, 0, 3.1), (a, 0, 3.1)], "PaintMaroon", 0.06)
        for i in range(int((b - a) / 0.2)):
            p.box(a + i * 0.2, a + i * 0.2 + 0.1, 0, 0.03, 3.15, 4.7, "MetalWhite")
        p.box(a, b, 0.0, 0.05, 4.75, 4.9, "PaintCream")
        p.text("HILL", 0, 0.03, 9.1, 0.5, "StuccoRust", 0.02)
    lot("N836", -164.5, -145, N, 8.9, "PaleWhite", rows=[(u, 1.25, 1.7, 2.0, "PaintBlack", None, "hung") for u in (0.1, 0.25, 0.42, 0.57, 0.75, 0.9)], top="curve", trim="StuccoRust",
        front=S(("p", 0.4), ("w", 4), ("d", 1.6, "PaintBlack", 1.0), ("w", 4), ("p", 0.3), ("d", 1.2, "PaintWhite", 0.3), ("p", 0.3), ("w", 4), ("p", 0.3)), extra=e)

    def e(p, a, b):
        slope(p, a + 0.1, b - 0.1, 3.5, 2.9, 0.9, "ShingleGrey")
        sign(p, "NORTHWOODS GYM", 4.15, 0.42, "PaintWhite", "PaintNavy")
    lot("N832", -145, -134.5, N, 5.2, "PaleTan", front=S(("p", 0.5), ("w", 3), ("d", 1.4), ("w", 3), ("p", 0.5)), extra=e)

    def panels(p, a, b):
        for i in range(3):
            c = a + (b - a) * (i + 0.5) / 3
            for x0, x1, z0, z1 in ((c - 1.15, c + 1.15, 5.7, 5.76), (c - 1.15, c + 1.15, 4.9, 4.96), (c - 1.15, c - 1.09, 4.9, 5.76), (c + 1.09, c + 1.15, 4.9, 5.76)):
                p.box(x0, x1, 0, 0.06, z0, z1, "BrickBrown")
        p.box(a, b, 0, 0.08, 3.5, 4.4, "MetalDark")
        slope(p, a, b, 3.45, 2.75, 1.4, "PaintBlack", "PaintOlive", 0.2)
    lot("N828", -134.5, -125.5, N, 6.2, "BrickOrange", front=S(("p", 0.3), ("w", 3.4), ("d", 1.3), ("w", 3), ("p", 0.3)), extra=panels)

    def e(p, a, b):
        p.box(a, b, 0, 0.08, 3.5, 4.4, "MetalDark")
        slope(p, a, b, 3.45, 2.75, 1.4, "PaintBlack", "PaintOlive", 0.2)
        sign(p, "FIFTH AVE MERCANTILE", 3.95, 0.5, "PaintBlack", "PaintCream", 0.35, b - a, 0.14)
        p.text("HANSON", 0, 0.03, 8.75, 0.42, "PaintCream", 0.03)
        for u in (0.05, 0.35, 0.65, 0.95):
            x = b - u * (b - a)
            profile(p, [(x - 0.15, 7.5), (x + 0.15, 7.5), (x, 7.15)], 0, 0.05, "PaintCream")
    lot("N824", -125.5, -113, N, 8.5, "BrickOrange", rows=even(3, 2.2, 1.8, 1.4, "PaintBlack", None, "pair"), top="curve", trim="Concrete",
        front=S(("w", 2), ("d", 1.4), ("w", 3), ("d", 1.4), ("w", 2), ("p", 1.2, "BrickBrown")), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.06, 7.0, 8.3, "MetalWhite")
        for i in range(int((b - a) / 0.25)):
            p.box(a + i * 0.25, a + i * 0.25 + 0.05, 0.06, 0.09, 7.0, 8.3, "MetalWhite")
        p.box(a, b, 0, 0.2, 3.45, 4.3, "PaintWhite")
        sign(p, "SECOND LOOK THRIFT", 3.88, 0.4, None, "PaintMaroon", y=0.2)
    lot("N818", -113, -99, N, 8.3, "PaleGrey", rows=even(7, 0.85, 1.75, 1.4, "PaintWhite", "Concrete"), trim="MetalSteel", base="SidingRed",
        front=S(("p", 0.6, "SidingRed"), ("w", 5), ("d", 1.3, "PaintRed"), ("w", 5), ("p", 0.6, "SidingRed")), extra=e)

    def e(p, a, b):
        slope(p, a + 0.1, 0.4, 3.2, 2.7, 0.9, "PaintNavy", "PaintWhite", 0.15)
        sign(p, "THE BRASS CUE", 3.2, 0.34, "PaintMaroon", "PaintWhite", 0.42, b - a)
        for x in [b - u * (b - a) for u in (0.12, 0.25, 0.38, 0.58, 0.7, 0.82, 0.94)]:
            p.box(x - 0.45, x + 0.45, 0, 0.05, 7.35, 7.6, "PaleWhite")
    lot("N814", -99, -85, N, 8.8, "PaleWhite", rows=[(u, 0.85, 1.7, 1.3, "PaintWhite", "MetalSteel", "hung") for u in (0.12, 0.25, 0.38, 0.58, 0.7, 0.82, 0.94)], top="dentil", trim="MetalSteel", base="SidingGrey",
        front=S(("p", 0.4), ("d", 1.1, "PaintWhite", 0.3), ("p", 5.2, "SidingGrey"), ("d", 1.8, "PaintBlack", 1.2), ("w", 4.2), ("p", 0.4)), extra=e)

    def e(p, a, b):
        p.box(a + 0.5, b - 0.5, 0, 0.1, 3.4, 4.2, "MetalWhite")
        quad(p, [(a + 0.4, 0.7, 3.25), (b - 0.4, 0.7, 3.25), (b - 0.4, 0, 3.4), (a + 0.4, 0, 3.4)], "MetalSteel", 0.05)
        for i in range(5):
            x = a + 0.2 + (b - a - 0.4) * i / 4
            p.box(x - 0.2, x + 0.2, -0.3, 0.1, 9.6, 9.95, "Concrete")
        p.box(a, b, 0, 0.1, 8.5, 8.65, "Concrete")
    lot("N810", -85, -73, N, 9.6, "PaleGold", rows=even(3, 1.6, 1.75, 1.7, "PaintWhite", "Concrete", "pair"), frame="Chrome",
        front=S(("p", 0.7, "BrickRed"), ("w", 4), ("d", 1.4, "Chrome", 1.0), ("w", 4), ("p", 0.7, "BrickRed")), extra=e)

    def e(p, a, b):
        slope(p, a, b, 4.6, 3.6, 0.8, "ShingleBrown")
        sign(p, "CLEAR SIGHT OPTICAL", 3.3, 0.36, "PaintWhite", "PaintRed", y=0.5)
    lot("N808", -73, -66, N, 9.1, "BrickBrown", rows=[(0.17, 0.95, 1.6, 1.4, "PaintWhite", None, "hung"), (0.5, 1.0, 1.6, 1.4, "PaintWhite", None, "hung"), (0.83, 0.95, 1.6, 1.4, "PaintWhite", None, "hung")],
        top="bracket", trim="MetalSteel", base="StoneTan", front=S(("w", 0.8), ("p", 0.5), ("w", 0.8), ("p", 0.5), ("w", 1.2), ("p", 0.5), ("d", 1.1, "PaintWhite", 0.3)), extra=e)

    def e(p, a, b):
        arch(p, 0, 4.75, b - a - 0.9, 3.5, "PaleCream", "PaleTan")
        p.box(b - 3.4, b - 1.2, 0.02, 0.04, 4.9, 6.5, "PaintCream")
        p.box(a + 1.1, a + 2.1, 0.02, 0.04, 4.9, 7.0, "PaintCream")
        p.box(a, b, 0, 0.06, 3.45, 4.5, "PaintBrown")
        slope(p, a + 0.1, b - 0.1, 3.45, 3.05, 0.8, "PaintBrown")
    lot("N806", -66, -58, N, 9.2, "BrickOrange", top="bracket", trim="PaintBrown", front=S(("p", 0.3), ("w", 2.6), ("d", 1.3), ("w", 3), ("p", 0.3)), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.14, 3.4, 4.6, "PaintWhite")
        p.text("VELDA'S", 0, 0.15, 4.0, 0.8, "PaintCream", 0.01)
        p.text("L. KROM", 0, 0.03, 8.85, 0.38, "MetalSteel", 0.02)
        for u in (0.06, 0.37, 0.63, 0.94):
            x = b - u * (b - a)
            profile(p, [(x - 0.13, 9.0), (x + 0.13, 9.0), (x, 8.6)], 0, 0.05, "MetalSteel")
    lot("N802", -58, -44.5, N, 9.4, "StuccoWhite", rows=[(0.07, 0.95, 2.2, 1.7, "PaintWhite", None, "dark"), (0.24, 2.2, 2.2, 1.7, "PaintWhite", None, "pair"), (0.4, 0.95, 2.2, 1.7, "PaintWhite", None, "dark"),
        (0.6, 0.95, 2.2, 1.7, "PaintWhite", None, "dark"), (0.77, 2.2, 2.2, 1.7, "PaintWhite", None, "pair"), (0.94, 0.95, 2.2, 1.7, "PaintWhite", None, "dark")], top="ledge", trim="StuccoWhite", frame="PaintWhite",
        front=S(("w", 3), ("d", 1.3, "PaintWhite", 1.6), ("w", 2.6), ("p", 0.5), ("d", 1.3, "PaintWhite", 1.6), ("w", 4)), extra=e)

    def e(p, a, b):
        slope(p, a - 0.8, b, 4.3, 3.4, 1.5, "PaintRed")
        for i in range(6):
            arch_x = b - (b - a) * (i + 0.5) / 6
            p.box(arch_x - 0.85, arch_x + 0.85, 0, 0.1, 8.0, 8.75, "PaleTan")
        arch(p, 0, 4.9, 4.2, 3.1, "SidingWhite", "PaleTan")
        window(p, 0, 5.6, 0.8, 1.0, "PaintWhite", None, "hung", 0.18)
        for x in (a + 0.2, b - 0.2):
            p.box(x - 0.3, x + 0.3, -0.3, 0.12, 3.4, 9.6, "PaleTan")
            p.ball((x, -0.05, 9.75), 0.28, "PaleTan")
        sign(p, "ICE CREAM", 3.05, 0.4, None, "PaintMaroon", 0.35, b - a, 0.2)
    lot("N800", -44.5, -31, N, 9.0, "SidingWhite", side="PaleCream", rows=[(0.15, 0.9, 1.0, 2.2, "PaintWhite", None, "hung"), (0.85, 0.9, 1.0, 2.2, "PaintWhite", None, "hung")], top="corbel", trim="PaleTan", base="StoneTan", frame="PaintWhite",
        front=S(("p", 1.4, "SidingGrey"), ("w", 5), ("d", 1.4, "PaintWhite", 0.9), ("w", 2.4), ("p", 0.8)), extra=e)

    # ---------- 700 block, north side ----------
    def e(p, a, b):
        quad(p, [(a, 1.6, 3.55), (b, 1.6, 3.55), (b, -0.2, 3.55), (a, -0.2, 3.55)], "MetalDark", 0.3)
        p.box(a, b, 1.5, 1.62, 3.2, 3.95, "MetalDark")
        sign(p, "LANGLADE SAVINGS", 2.6, 0.42, "PaintNavy", "PaintWhite", 0.66, b - a)
    lot("N730", -11.2, 13.5, N, 4.2, "StuccoCream", front=S(("w", 9), ("d", 2, "Chrome"), ("w", 2.2), ("p", 4, "StuccoCream"), ("w", 6), ("p", 0.8, "BrickBrown")), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.12, 3.2, 4.4, "PaintCream")
        sign(p, "PINE STATE ADVISORS", 3.8, 0.34, "PaintNavy", "PaintWhite", y=0.18)
    lot("N726", 13.5, 20.9, N, 8.4, "BrickBrown", side="SidingCream", rows=even(3, 1.0, 1.7, 1.6, "PaintBlack", "StuccoCream", "hung"), base="SidingCream", front=S(("p", 0.4), ("w", 2), ("d", 1.4), ("w", 2), ("p", 0.4)), extra=e)

    def e(p, a, b):
        for i in range(7):
            x = a + 0.3 + (b - a - 0.6) * i / 6
            p.box(x - 0.16, x + 0.16, 0, 0.35, 4.6, 9.3, "StuccoGold")
            quad(p, [(x - 0.16, 1.7, 3.35), (x + 0.16, 1.7, 3.35), (x + 0.16, 0.35, 4.7), (x - 0.16, 0.35, 4.7)], "StuccoGold", 0.2)
        slope(p, a, b, 4.7, 3.3, 1.5, "StuccoPebble")
        sign(p, "FIRST NORTHERN BANK", 5.9, 0.5, None, "PaintWhite", 0.55, b - a, 0.4)
    lot("N722", 28.6, 46, N, 9.5, "StuccoPebble", trim="PaintTeal", base="BrickBrown", frame="Chrome", front=S(("p", 0.8), ("d", 1.4, "Chrome", 1.0), ("w", 4), ("p", 0.8), ("w", 4), ("p", 0.8), ("w", 3), ("p", 0.8)), extra=e)

    def e(p, a, b):
        slope(p, a, b, 3.2, 2.65, 0.8, "PaintBlue", None, 0.2)
        sign(p, "NORTHERN INSURANCE", 4.1, 0.42, "PaintWhite", "PaintNavy")
    lot("N718", 46, 56.5, N, 5.2, "StoneTan", base="StoneTan", front=S(("p", 0.4), ("w", 2), ("p", 0.4), ("w", 2), ("p", 0.4), ("w", 2), ("d", 1.3)), extra=e)

    def e(p, a, b):
        slope(p, a, b, 5.1, 3.2, 0.6, "ShingleRed")
        sign(p, "DOT'S LUNCH", 4.15, 0.6, None, "PaintGold", 0.3, b - a, 0.55)
        sign(p, "RESTAURANT", 4.0, 0.34, "PaintWhite", "PaintRed", 0.7, b - a, 0.62)
    lot("N714", 56.5, 68.5, N, 4.9, "StoneTan", base="StoneTan", bulk="StoneTan", front=S(("p", 0.6), ("w", 4.6), ("p", 0.8), ("w", 1.2), ("d", 1.3, "PaintBrown"), ("w", 2), ("p", 0.4)), extra=e)

    def e(p, a, b):
        for i in range(6):
            x = a + 0.3 + (b - a - 0.6) * i / 5
            p.box(x - 0.28, x + 0.28, 0, 0.25, 4.3, 9.6, "StuccoLime")
        slope(p, a - 0.3, b + 0.3, 4.4, 3.1, 1.9, "PaintBlack", "PaintCream", 0.2)
        profile(p, [(-3.2, 3.1), (3.2, 3.1), (0, 4.6)], 1.6, 2.0, "PaintWhite")
        for s in (-1, 1):
            quad(p, [(s * 3.5, 2.05, 3.05), (0, 2.05, 4.75), (0, 1.55, 4.75), (s * 3.5, 1.55, 3.05)], "PaintRed", 0.14)
        p.text("LODGE FURNITURE", 0, 2.02, 3.45, 0.36, "PaintBlack", 0.01)
    lot("N710", 68.5, 81, N, 11.0, "StuccoCream", side="PaleCream", depth=34, top="temple", trim="PaintBrown", base="BrickBrown", front=S(("p", 0.6), ("w", 2), ("p", 0.6), ("d", 1.6, "PaintBrown", 1.0), ("w", 2), ("p", 0.6), ("w", 3.2), ("p", 0.6)), extra=e)

    bank(Part)
    lots.append(("N700", 98, 120, True, 11.5, 30))

    # ---------- 800 block, south side, west to east ----------
    def e(p, a, b):
        sign(p, "SHEAR LUCK", 3.35, 0.42, "PaintGold", "PaintBlack", 0.45, b - a, 0.14)
    lot("S839", -167, -160.5, _, 6.9, "BrickRed", depth=17, ground=3.0, rows=[(0.42, 1.0, 1.7, 1.2, "PaintBrown", None, "boarded"), (0.75, 1.0, 1.7, 1.2, "PaintBrown", None, "boarded")], base="SidingYellow", bulk="SidingYellow",
        front=S(("p", 0.5, "BrickRed"), ("d", 1.1, "PaintBrown", 0.9), ("w", 1.2), ("w", 1.6), ("p", 0.7, "SidingYellow")), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.04, 2.9, 3.1, "PaintBlack")
    lot("S837", -160.5, -155.5, _, 7.7, "SidingBlue", depth=17, ground=3.1, rows=[(0.3, 0.95, 1.6, 0.9, "PaintBlack", None, "hung"), (0.7, 0.95, 1.6, 0.9, "PaintBlack", None, "hung")], base="SidingCharcoal", bulk="StoneGrey",
        front=S(("p", 0.2), ("w", 3), ("p", 0.3), ("d", 1.2, "PaintRed", 0.2), ("p", 0.2)), extra=e)
    lot("S835", -155.5, -150.7, _, 5.0, "StoneTan", depth=15, ground=3.0, base="SidingTan", bulk="SidingRed", frame="PaintWhite", front=S(("p", 0.2), ("w", 3.4), ("d", 1.1, "Chrome", 0.2)))

    def e(p, a, b):
        slope(p, a + 0.2, b - 0.2, 3.4, 2.75, 1.0, "PaintBlack")
        p.box(b - 0.35, b, -0.3, 0.08, 0, 5.9, "StoneWhite")
    lot("S833", -150.7, -139.9, _, 5.4, "StoneWhite", depth=26, ground=3.1, base="StoneWhite", bulk="SidingCream", frame="PaintCream", front=S(("p", 0.6), ("d", 1.4, "PaintWhite", 1.2), ("p", 0.5), ("w", 1.6), ("w", 1.6), ("w", 1.8), ("p", 0.6)), extra=e)

    def e(p, a, b):
        sign(p, "BUN & DONE", 3.9, 0.55, "PaintWhite", "PaintRed", 0.76, b - a, 0.2)
        for x in (a + 0.2, 0, b - 0.2):
            p.box(x - 0.2, x + 0.2, 0, 0.05, 0, 2.6, "PaintGold")
    lot("S831", -139.9, -126.7, _, 5.3, "StoneTan", depth=26, ground=3.6, base="SidingRed", bulk="SidingRed", frame="PaintNavy",
        front=S(("p", 0.8), ("w", 1.2), ("p", 0.5), ("d", 1.4, "PaintBlack", 1.0), ("p", 0.4), ("w", 1.2), ("p", 0.9), ("w", 1.2), ("d", 1.1, "PaintBlack", 0.4), ("w", 2.6), ("p", 0.5)), extra=e)

    def e(p, a, b):
        slope(p, a, b, 4.0, 3.1, 0.7, "PaintBlack")
        sign(p, "THE RUSTY ANCHOR", 3.0, 0.27, "PaintBlack", "PaintCream", 0.5, b - a, 0.3)
        p.box(a, b, 0, 0.03, 0, 1.1, "PaintNavy")
    lot("S825", -126.7, -121.2, _, 9.3, "PaleTaupe", depth=20, rows=[(0.2, 0.85, 1.6, 1.6, "PaintWhite", None, "hung"), (0.5, 1.3, 1.6, 1.6, "PaintWhite", None, "dark"), (0.8, 0.85, 1.6, 1.6, "PaintWhite", None, "hung")], top="dentil", trim="PaintCream", base="SidingLog", bulk="SidingLog",
        front=S(("p", 0.5), ("d", 1.1, "PaintRed", 0.2), ("d", 1.1, "PaintWhite", 0.8), ("w", 1.6), ("p", 0.5)), extra=e)

    def e(p, a, b):  # the movie house
        quad(p, [(a, 2.2, 3.0), (b, 2.2, 3.0), (b, 0, 3.0), (a, 0, 3.0)][::-1], "PaintWhite", 0.35)
        p.box(a, b, 2.18, 2.24, 2.98, 3.4, "Chrome")
        for i in range(24):
            p.ball((a + 0.3 + i * (b - a - 0.6) / 23, 2.27, 3.19), 0.05, "Bulb", detail=1)
        p.box(0.2, 5.0, 0.6, 2.0, 3.4, 5.1, "PaintBlack")
        p.box(0.35, 4.85, 2.0, 2.05, 3.5, 5.0, "Shade")
        for z, t in ((4.65, "FRI  THE LONG WINTER"), (4.25, "SAT  MIDNIGHT HAUL"), (3.85, "530   815")):
            p.text(t, 2.6, 2.06, z, 0.3, "PaintBlack", 0.005)
        p.text("MAJESTIC", 0, 0.05, 9.0, 0.5, "PaintCream", 0.03)
    lot("S823", -121.2, -107.8, _, 8.9, "BrickBrown", depth=42, ground=3.6, rows=[(0.3, 1.1, 1.8, 1.4, "PaintWhite", None, "hung"), (0.5, 1.1, 1.8, 1.4, "PaintWhite", None, "hung"), (0.7, 1.1, 1.8, 1.4, "PaintWhite", None, "hung")], top="curve", trim="PaintCream", base="StoneTan", bulk="StoneTan",
        front=S(("p", 0.8), ("w", 2.2), ("p", 0.8), ("d", 1.5, "PaintWhite", 1.6), ("d", 1.5, "PaintWhite", 1.6), ("d", 1.5, "PaintWhite", 1.6), ("p", 0.8), ("w", 2.2), ("p", 0.8)), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.12, 3.3, 5.0, "StoneWhite")
        p.text("LUND", -0.3, 0.16, 4.45, 0.75, "NeonRed", 0.02)
        p.text("JEWELRY & GIFTS", 0, 0.16, 3.75, 0.4, "NeonRed", 0.02)
    lot("S821", -107.8, -100, _, 9.2, "StuccoGrey", rows=[(0.27, 1.6, 1.4, 1.9, "PaintWhite", None, "pair"), (0.75, 1.6, 1.4, 1.9, "PaintWhite", None, "pair")], base="StoneWhite", bulk="StoneWhite", front=S(("p", 0.7), ("w", 1.4), ("d", 1.2, "Chrome", 1.4), ("w", 3), ("p", 0.7)), extra=e)

    def e(p, a, b):
        slope(p, 0.2, b, 4.6, 3.2, 1.3, "PaintNavy")
        slope(p, a, -0.4, 4.4, 3.2, 1.3, "PaintBlack", "PaintCream", 0.15)
        sign(p, "LEDGER & CO.", 2.98, 0.26, "PaintBlack", "PaintWhite", 0.27, b - a, 0.2)
        sign(p, "WILD ROSE FLOWERS", 4.7, 0.36, "PaintWhite", "PaintMaroon", 0.76, b - a, 0.16)
        p.box(a, b, 0, 0.12, 7.95, 8.05, "PaintCream")
    lot("S817", -100, -87, _, 9.0, "PaleGold", rows=[(0.17, 2.0, 1.9, 1.5, "PaintCream", "Concrete", "pair"), (0.4, 0.95, 1.9, 1.5, "PaintCream", "Concrete", "hung"), (0.62, 0.95, 1.9, 1.5, "PaintCream", "Concrete", "hung"), (0.84, 2.0, 1.9, 1.5, "PaintCream", "Concrete", "pair")],
        top="dentil", trim="StuccoRust", base="SidingGrey", bulk="SidingNavy", frame="PaintMaroon", front=S(("p", 0.4), ("w", 1.7), ("d", 1.3, "PaintBlack", 0.8), ("w", 1.7), ("p", 0.8), ("w", 0.8), ("d", 1.2, "PaintBlack", 0.9), ("w", 3.4), ("p", 0.4)), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.05, 3.3, 4.6, "PaintWhite")
        sign(p, "UPSTAIRS RECORDS", 3.9, 0.38, "PaintBlack", "PaintGold", 0.68, b - a, 0.15)
    lot("S813", -87, -74.4, _, 9.6, "StuccoRust", trim="PaintWhite", base="SidingWhite", bulk="SidingWhite", front=S(("p", 0.4), ("w", 3.4), ("d", 1.2, "PaintBlack", 1.4), ("w", 4.4), ("p", 1.6), ("p", 0.3)), extra=e)

    def e(p, a, b):
        for u in (0.0, 0.33, 0.67, 1.0):
            x = b - u * (b - a)
            p.box(max(a, x - 0.12), min(b, x + 0.12), 0, 0.07, 4.3, 7.4, "PaintBrown")
        p.box(a, b, 0, 0.07, 7.2, 7.4, "PaintBrown")
        slope(p, a - 0.1, b + 0.1, 4.5, 3.1, 1.6, "MetalDark")
        sign(p, "TOWN PROPANE CO.", 5.2, 0.45, "PaintCream", "PaintNavy")
    lot("S809", -74.4, -63, _, 7.4, "StuccoGold", trim="PaintBrown", base="SidingTan", bulk="SidingTan", front=S(("p", 0.4), ("w", 2.8), ("d", 1.2, "PaintBlack", 1.2), ("w", 0.8), ("w", 4.4), ("p", 0.4)), extra=e)

    def e(p, a, b):
        w = b - a
        for i in range(5):
            x = a + w * i / 4
            p.box(max(a, x - 0.1), min(b, x + 0.1), 0, 0.07, 4.2, 7.4, "PaintWhite")
        p.box(a, b, 0, 0.07, 7.2, 7.4, "PaintWhite")
        for i in range(4):
            x0, x1 = a + w * i / 4, a + w * (i + 1) / 4
            z0, z1 = (4.4, 7.2) if i >= 2 else (7.2, 4.4)
            if i >= 2:
                z0, z1 = z1, z0
            quad(p, [(x0, 0.06, z0 - 0.1), (x1, 0.06, z1 - 0.1), (x1, 0.06, z1 + 0.1), (x0, 0.06, z0 + 0.1)], "PaintWhite", 0.05)
        slope(p, a - 0.1, b + 0.1, 4.4, 3.1, 1.6, "PaintBrown")
        sign(p, "HARVEST INSURANCE", 5.0, 0.42, "PaintWhite", "PaintNavy", 0.3, w)
    lot("S805", -63, -46.5, _, 7.4, "StuccoSky", trim="PaintWhite", base="SidingNavy", bulk="SidingNavy", frame="PaintWhite", front=S(("p", 0.5), ("w", 2), ("p", 0.4), ("d", 1.2, "PaintWhite", 1.2), ("p", 0.4), ("w", 2), ("p", 0.8), ("w", 2), ("p", 0.4), ("d", 1.3, "PaintWhite", 0.9), ("p", 0.3), ("w", 2), ("p", 0.4)), extra=e)

    # ---------- 700 block, south side ----------
    odd_fellows(Part)
    lots.append(("S737", -14.2, -5, False, 9.6, 30))
    upper(Part)  # sits on top of the Sundial Market shell
    lots.append(("MarketUpper", -5, 5, False, 8.9, 0))

    def bays(p, a, b):
        for x in (a + 0.25, b - 0.25):
            p.box(x - 0.25, x + 0.25, -0.3, 0.1, 0, 8.4, "BrickBrown")
        p.box(a, b, 0, 0.1, 7.0, 7.2, "Concrete")
        p.box(a + 0.5, b - 0.5, 0, 0.03, 3.5, 4.2, "MetalSteel")
    for name, x0, x1, text, color, h in (("S733", 5, 13, "HOPE CHEST BRIDAL", "PaintBlack", 8.3), ("S731", 13, 20.4, "SALON 731", "PaintGreen", 8.2)):
        def e(p, a, b, text=text, color=color):
            bays(p, a, b)
            slope(p, a + 0.3, b - 0.3, 3.4, 2.8, 1.0, color)
            sign(p, text, 4.0, 0.4, "PaintWhite", "PaintBlack")
        lot(name, x0, x1, _, h, "BrickBrown", rows=[(u, 0.95, 1.9, 1.35, "PaintBrown", "Concrete", "hung") for u in (0.17, 0.37, 0.63, 0.83)], front=S(("p", 0.6), ("w", 2.6), ("d", 1.4, "PaintBlack", 1.2), ("w", 2.6), ("p", 0.6)), extra=e)
    lot("S727", 20.4, 27.4, _, 6.8, "BrickRed", rows=[(0.55, 0.9, 1.5, 1.2, "PaintWhite", None, "hung")], base="SidingGrey", front=S(("p", 0.6), ("w", 2.4), ("p", 0.8), ("d", 1.2, "PaintWhite", 0.2), ("p", 0.6)))

    def e(p, a, b):
        p.box(a, b, 0, 0.05, 3.0, 4.3, "PaintWhite")
        p.box(0, b, 0, 0.1, 0, 2.4, "StoneTeal") if False else None
        sign(p, "FOXGLOVE FUDGE", 3.7, 0.4, "PaintMaroon", "PaintCream")
    lot("S725", 27.4, 34.2, _, 5.8, "BrickBrown", ground=3.0, base="StoneTeal", bulk="StonePink", front=S(("p", 0.8, "StoneTeal"), ("w", 1.2), ("p", 0.7, "StoneTeal"), ("d", 1.1, "PaintBlack", 0.7), ("w", 2), ("p", 0.7, "StonePink")), extra=e)

    def e(p, a, b):
        slope(p, a, b, 4.8, 3.3, 1.8, "PaintGreen", "PaintGold", 0.25)
    lot("S723", 34.2, 43.5, _, 8.1, "StuccoCream", rows=[(0.28, 0.9, 1.7, 1.9, "PaintBrown", None, "hung"), (0.72, 0.9, 1.7, 1.9, "PaintBrown", None, "hung")], top="bracket", trim="PaintGreen", base="BrickRed", front=S(("p", 0.3), ("d", 1.2, "PaintRed", 0.2), ("p", 0.5), ("w", 3.8), ("d", 2.4, "PaintBrown", 2.2), ("p", 0.6)), extra=e)

    def e(p, a, b):
        slope(p, a + 0.1, b - 0.1, 3.5, 2.8, 0.8, "PaintMaroon", None, 0.15)
        p.text("LAKES REALTY", 0, 0.03, 4.3, 0.42, "PaintMaroon", 0.04)
    lot("S721", 43.5, 47.8, _, 7.8, "StuccoGrey", rows=[(0.3, 0.8, 1.9, 1.4, "PaintWhite", None, "hung"), (0.72, 0.8, 1.9, 1.4, "PaintWhite", None, "hung")], base="StuccoGrey", bulk="StoneGrey", frame="PaintWhite", front=S(("p", 0.2), ("w", 1), ("w", 1), ("p", 0.2), ("d", 1.1, "PaintBlack", 0.2), ("p", 0.2)), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.1, 3.3, 4.7, "StuccoGold")
        slope(p, a + 0.1, b - 0.1, 3.5, 2.75, 1.1, "PaintBlack")
        sign(p, "KETTLE INSURANCE", 4.15, 0.4, "PaintBrown", "PaintCream", y=0.16)
        p.box(-0.75, 0.75, 0, 0.08, 9.0, 9.75, "PaintNavy")
        p.text("1888", 0, 0.09, 9.37, 0.55, "PaintCream", 0.02)
        for u in (0.3, 0.7):
            x = b - u * (b - a)
            p.box(x - 0.25, x + 0.25, 0, 0.12, 4.9, 8.4, "BrickOrange")
        p.box(a, b, 0, 0.18, 4.7, 4.9, "PaintNavy")
    lot("S719", 47.8, 56, _, 11.4, "BrickOrange", side="PaleCream", rows=[(0.15, 1.2, 3.2, 1.6, "PaintNavy", None, "hung"), (0.41, 1.15, 3.2, 1.6, "PaintNavy", None, "hung"), (0.59, 1.15, 3.2, 1.6, "PaintNavy", None, "hung"), (0.85, 1.2, 3.2, 1.6, "PaintNavy", None, "hung")],
        top="bracket", trim="PaintNavy", base="StuccoGold", bulk="StoneTan", front=S(("p", 0.4), ("w", 1.2), ("p", 0.8), ("d", 1.3, "PaintBlack", 0.8), ("w", 1.2), ("p", 0.3), ("d", 1.1, "PaintBrown", 0.1), ("p", 0.3)), extra=e)

    def e(p, a, b):
        for u, w in ((0.2, 3.2), (0.5, 1.4), (0.8, 3.2)):
            arch(p, b - u * (b - a), 5.2, w, 2.7, "PaintTeal", "PaleCream")
        p.box(a, b, 0, 0.15, 4.75, 4.95, "Concrete")
        for u in (0.05, 0.38, 0.62, 0.95):
            x = b - u * (b - a)
            p.box(x - 0.25, x + 0.25, 0, 0.05, 7.8, 8.3, "PaleWhite")
        p.box(a + 0.4, b - 0.4, 0, 0.1, 3.3, 4.3, "PaintTeal")
    lot("S715", 56, 68.5, _, 9.2, "PaleCream", ground=4.6, top="gable", trim="Concrete", base="BrickRed", bulk="BrickRed", frame="PaintWhite", front=S(("p", 0.5), ("w", 4.4), ("d", 1.5, "PaintWhite", 1.6), ("w", 4.4), ("p", 0.5)), extra=e)

    def e(p, a, b):
        p.box(a - 0.1, b + 0.1, 0, 0.45, 4.45, 4.7, "PaintMaroon")
        p.box(a, b, 0, 0.25, 4.25, 4.45, "PaintCream")
        p.box(a, b, 0, 0.12, 3.0, 4.2, "SidingRed")
        p.box(a, b, 0, 0.25, 7.55, 7.95, "PaintCream")
        p.box(a - 0.1, b + 0.1, 0, 0.55, 7.95, 8.2, "PaintMaroon")
        sign(p, "GOOD LEAF JUICE", 3.6, 0.4, "PaintWhite", "PaintGreen", 0.2, b - a, 0.18)
        sign(p, "CRITICAL HIT GAMES", 3.6, 0.42, "PaintNavy", "PaintWhite", 0.75, b - a, 0.18)
    lot("S709", 68.5, 82, _, 8.9, "PaleTaupe", ground=3.2, rows=[(u, 3.1, 2.2, 1.75, "PaintCream", None, "triple") for u in (0.18, 0.5, 0.82)], base="BrickBrown", bulk="BrickBrown", trim="PaleTaupe",
        front=S(("p", 0.3), ("w", 2.2), ("d", 1.2, "PaintBlack", 1.4), ("w", 2.4), ("d", 1.3, "PaintMaroon", 1.0), ("w", 2.4), ("d", 1.2, "PaintBlack", 1.4), ("w", 2.2), ("p", 0.3)), extra=e)

    def e(p, a, b):
        p.box(a, b, 0, 0.1, 3.0, 4.2, "SidingCharcoal")
        sign(p, "TALLGRASS", 3.6, 0.5, "PaintWhite", "PaintBlack", y=0.18)
        p.box(a, b, 0, 0.12, 4.2, 5.2, "StoneTan")
        arch(p, 0, 5.4, 2.3, 2.5, "PaneDark", "BrickRed")
        p.box(a + 0.6, b - 0.6, 0, 0.08, 8.3, 8.6, "Concrete")
        for y0, c in ((9.6, "PaintGreen"), (8.7, "PaintTeal"), (7.8, "PaintGold")):  # our own mural: pines at dusk
            pass
        x = b + 0.03
        p.box(b, x, -14, -2, 3.2, 7.4, "StuccoSky")
        p.box(b, x + 0.01, -14, -2, 3.2, 4.3, "PaintGold")
        for i in range(12):
            y = -13.5 + i * 0.98
            t = bmesh.new()
            hgt = 5.2 + (i * 37 % 11) * 0.17
            t.faces.new([t.verts.new(q) for q in ((x + 0.02, y - 0.55, 3.2), (x + 0.02, y + 0.55, 3.2), (x + 0.02, y, hgt))])
            p._take(t, "PaintGreen")
    lot("S707", 82, 90.4, _, 9.9, "BrickRed", rows=[(0.16, 1.1, 2.6, 2.1, "PaintNavy", None, "hung"), (0.84, 1.1, 2.6, 2.1, "PaintNavy", None, "hung")], top="bracket", trim="MetalSteel", base="SidingCharcoal", bulk="StoneTan", front=S(("p", 0.4), ("d", 1.0, "PaintWhite", 0.2), ("w", 1.6), ("d", 1.4, "PaintBlack", 1.6), ("w", 1.8), ("p", 0.3)), extra=e)

    def e(p, a, b):
        for z0, z1 in ((3.0, 3.2), (4.0, 4.3), (5.9, 6.4)):
            p.box(a, b, 0, 0.1, z0, z1, "StuccoWhite")
        for u in (0.02, 0.14, 0.72, 0.9):
            x = b - u * (b - a)
            p.box(x - 0.18, x + 0.18, 0, 0.1, 3.0, 6.4, "StuccoWhite")
        p.box(b - 0.6, b + 0.1, -0.6, 0.1, 0, 6.9, "BrickBrown")
        sign(p, "MOLAR EXPRESS", 3.62, 0.36, None, "PaintNavy", 0.43, b - a, 0.1)
    lot("S701", 104, 114, _, 6.4, "SidingTan", side="StuccoWhite", depth=20, ground=3.0, base="SidingTan", bulk="BrickBrown", front=S(("p", 0.7), ("w", 1.8), ("d", 2.4, "PaintMaroon", 1.0), ("w", 1.8), ("p", 0.7)), extra=e)

    for name, x0, x1, north, h, depth in lots:
        put(name, (x0 + x1) / 2, NORTH if north else SOUTH, CURB, 180 if north else 0)
        if depth:
            if name in INSIDE:
                X, Y, s = (x0 + x1) / 2, NORTH if north else SOUTH, -1 if north else 1
                a, b, ground, way, solid, clear = INSIDE[name]
                for boxes, out in ((solid, SOLID), (clear, GLASS)):
                    out += [(*sorted((X + s * c, X + s * d)), *sorted((Y + s * e, Y + s * f)), g + CURB, q + CURB) for c, d, e, f, g, q in boxes]
                INSIDE[name] = (a, b, ground, way, (X, Y, 180 if north else 0))
                continue
            y = (NORTH, NORTH + depth) if north else (SOUTH - depth, SOUTH)
            SOLID.append((x0, x1, *y, 0, h + CURB))


def bank(Part):
    """Limestone bank at 5th and Superior: four big columns under a pediment."""
    p = Part("N700")
    w, h, st = 22.0, 11.0, "StuccoLime"
    a, b = -w / 2, w / 2
    X = lambda u: b - u * w
    rows = [(X(u), z, ww, hh) for u in (0.16, 0.3, 0.9) for z, ww, hh in ((1.7, 1.2, 1.6), (4.4, 1.2, 1.5), (7.0, 1.2, 2.2))] + [(X(0.6), 7.0, 1.5, 2.2), (X(0.51), 7.0, 0.7, 2.2), (X(0.69), 7.0, 0.7, 2.2)]
    holes = [(x - ww / 2, x + ww / 2, z, z + hh) for x, z, ww, hh in rows]
    p.wall(a, b, 0, h, -0.4, 0, holes + [(X(0.6) - 0.7, X(0.6) + 0.7, 0, 2.7), (X(0.16) - 0.0, X(0.16) + 0.0001, 0, 0.0001)], st)
    for x, z, ww, hh in rows:
        window(p, x, z, ww, hh, "PaintBrown", None, "dark", -0.05)
        p.box(x - ww / 2 - 0.1, x + ww / 2 + 0.1, 0, 0.12, z - 0.18, z, st)
    c = X(0.6)
    p.box(c - 0.7, c + 0.7, -0.35, -0.3, 0, 2.7, "PaneDark")
    p.box(c - 0.04, c + 0.04, -0.3, -0.25, 0, 2.6, "PaintGold")
    for s in (-1, 1):
        p.box(c + s * 0.95 - 0.25, c + s * 0.95 + 0.25, 0, 0.35, 0, 3.0, st)
    p.box(c - 1.4, c + 1.4, 0, 0.5, 3.0, 3.35, st)
    profile(p, [(c - 1.4, 3.35), (c + 1.4, 3.35), (c, 4.0)], 0, 0.4, st)
    arch(p, c, 4.2, 2.6, 2.5, "PaneDark", st)
    for u in (0.42, 0.5, 0.7, 0.78):  # columns
        x = X(u)
        p.box(x - 0.55, x + 0.55, 0.05, 1.15, 0, 1.5, st)
        p.tube((x, 0.6, 1.5), (x, 0.6, 9.1), 0.46, st, 0.39, 28)
        p.box(x - 0.55, x + 0.55, 0.05, 1.15, 1.5, 1.65, st)
        p.box(x - 0.55, x + 0.55, 0.1, 1.1, 9.1, 9.3, st)
        for s in (-1, 1):
            p.tube((x + s * 0.45, 0.12, 9.0), (x + s * 0.45, 1.1, 9.0), 0.17, st, sides=14)
    x0, x1 = X(0.82), X(0.38)
    p.box(x0, x1, 0, 1.2, 9.3, 10.4, st)
    p.box(x0 - 0.15, x1 + 0.15, 0, 1.45, 10.4, 10.65, st)
    profile(p, [(x0 - 0.1, 10.65), (x1 + 0.1, 10.65), ((x0 + x1) / 2, 12.5)], -0.2, 1.15, st)
    for s, x in ((-1, x0 - 0.2), (1, x1 + 0.2)):
        quad(p, [(x, 1.5, 10.65), ((x0 + x1) / 2, 1.5, 12.7), ((x0 + x1) / 2, -0.2, 12.7), (x, -0.2, 10.65)], st, 0.2)
    p.text("LUMBERMEN'S TRUST", (x0 + x1) / 2, 1.21, 9.85, 0.62, "PaintBrown", 0.02)
    p.box(a - 0.15, b + 0.15, -0.45, 0.35, 10.0, 10.25, st)
    p.box(a - 0.05, b + 0.05, -0.45, 0.1, h, h + 0.5, st)
    p.box(a - 0.05, b + 0.05, -0.1, 0.18, 0, 1.0, st)
    side = [(-4 - i * 4.0, z, hh) for i in range(6) for z, hh in ((1.7, 1.6), (4.4, 1.5), (7.0, 2.2))]
    for x0, x1, out in ((a, a + 0.4, a), (b - 0.4, b, b)):
        p.box(x0, x1, -30, -0.4, 0, h, st)
        for y, z, hh in side:
            q = 0.02 if out > 0 else -0.02
            p.box(min(out, out + q), max(out, out + q), y - 0.6, y + 0.6, z, z + hh, "PaneDark")
        for y in range(0, 7):
            q = 0.16 if out > 0 else -0.16
            p.box(min(out, out + q), max(out, out + q), -2.2 - y * 4.0 - 0.3, -2.2 - y * 4.0 + 0.3, 1.0, 10.0, st)
    p.box(a, b, -30, -29.6, 0, h, st)
    p.box(a + 0.4, b - 0.4, -29.6, -0.4, h - 0.6, h - 0.5, "Asphalt")
    p.done()


def odd_fellows(Part):
    """The white 1888 lodge with the corner turret at 5th and Clermont."""
    p = Part("S737")
    w, h, g = 9.2, 9.6, 3.6
    a, b = -w / 2, w / 2
    X = lambda u: b - u * w
    p.wall(a, b, g, h, -0.3, 0, [(X(u) - 0.55, X(u) + 0.55, 4.9, 7.1) for u in (0.2, 0.72)], "PaleWhite")
    for u in (0.2, 0.72):
        window(p, X(u), 4.9, 1.1, 2.2, "PaintWhite", None, "hung")
        profile(p, [(X(u) - 0.75, 7.1), (X(u) + 0.75, 7.1), (X(u), 8.0)], 0, 0.12, "MetalSteel")
        p.box(X(u) - 0.7, X(u) + 0.7, 0, 0.14, 4.75, 4.9, "MetalSteel")
    c = X(0.46)
    arch(p, c, 5.0, 1.7, 2.9, "PaleGrey", "PaleWhite")
    for z in range(9):
        for i in range(4):
            if (z + i) % 2:
                p.box(c - 0.7 + i * 0.35, c - 0.35 + i * 0.35, 0.02, 0.05, 5.1 + z * 0.2, 5.3 + z * 0.2, "PaleWhite")
    storefront(p, w, g, S(("p", 0.3, "MetalSteel"), ("w", 3), ("p", 0.3, "MetalSteel"), ("w", 3), ("p", 0.3, "MetalSteel"), ("d", 2.2, "PaintBlue", 1.0), ("p", 0.4, "MetalSteel")), "PaintBlue", "PaintNavy", "PaintNavy")
    p.box(a, b, 0, 0.3, g - 0.1, g + 0.25, "ShingleGrey")
    trim = "StuccoRust"
    p.box(a, b, 0, 0.5, h - 0.35, h, trim)
    p.box(a, b, 0, 0.25, h - 1.0, h - 0.35, trim)
    for i in range(6):
        x = a + 0.2 + (w - 0.4) * i / 5
        p.box(x - 0.1, x + 0.1, 0.1, 0.5, h - 1.25, h - 0.35, trim)
    p.box(c - 0.95, c + 0.95, -0.2, 0.35, h, h + 1.0, trim)
    profile(p, [(c - 1.15, h + 1.0), (c + 1.15, h + 1.0), (c, h + 2.1)], -0.2, 0.45, trim)
    p.text("1888", c, 0.36, h + 0.5, 0.55, "PaintCream", 0.02)
    # Turret on the Clermont Street corner
    x, y = a + 0.1, -0.1
    p.tube((x, y, 4.3), (x, y, h + 0.6), 1.25, "PaleWhite", sides=8)
    p.tube((x, y, 3.7), (x, y, 4.3), 0.5, "MetalSteel", 1.3, 8)
    p.tube((x, y, h + 0.6), (x, y, h + 0.95), 1.5, trim, 1.6, 8)
    p.tube((x, y, h + 0.95), (x, y, h + 3.6), 1.5, "ShingleRed", 0.05, 8)
    for k in range(8):
        t = math.tau * (k + 0.5) / 8
        q = Vector((x + math.cos(t) * 1.17, y + math.sin(t) * 1.17, 0))
        p.box(q.x - 0.27, q.x + 0.27, q.y - 0.02, q.y + 0.02, 5.2, 7.3, "PaneDark", spin=math.degrees(t) + 90)
    p.box(a, a + 0.25, -30, -0.3, 0, h, "PaleWhite")
    for i in range(7):  # Clermont Street side
        yy = -3.5 - i * 3.8
        p.box(a - 0.03, a, yy - 0.5, yy + 0.5, 4.9, 7.0, "PaneDark")
        p.box(a - 0.1, a, yy - 0.65, yy + 0.65, 7.0, 7.25, "MetalSteel")
    p.box(a - 0.25, a, -30, 0, h - 0.4, h, trim)
    p.box(b - 0.25, b, -30, -0.3, 0, h, "PaleWhite")
    p.box(a, b, -30, -29.75, 0, h, "PaleWhite")
    p.box(a + 0.25, b - 0.25, -29.75, -0.3, h - 0.6, h - 0.5, "Asphalt")
    p.done()


def upper(Part):
    """Second floor over the Sundial Market: tan stucco, brown stepped cornice, shingle canopy."""
    p = Part("MarketUpper")
    w, h, z = 10.0, 8.9, 3.9
    rows = [(X, 2.3, 1.45, 5.6) for X in (2.6, -2.6)]
    p.wall(-5, 5, z, h, -0.3, 0, [(x - ww / 2, x + ww / 2, zz, zz + hh) for x, ww, hh, zz in rows], "StuccoCream")
    for x, ww, hh, zz in rows:
        window(p, x, zz, ww, hh, "PaintMaroon", None, "triple")
        p.box(x - ww / 2 - 0.15, x + ww / 2 + 0.15, 0, 0.12, zz - 0.15, zz, "PaintMaroon")
    for x in (-4.8, 4.8):
        p.box(x - 0.2, x + 0.2, -0.3, 0.12, z, h, "StuccoCream")
    for y0, y1, x0, x1 in ((-6, -0.3, -5, -4.75), (-6, -0.3, 4.75, 5), (-6, -5.75, -5, 5)):
        p.box(x0, x1, y0, y1, z, h, "PaleTan")
    p.box(-4.75, 4.75, -5.75, -0.3, h - 0.6, h - 0.5, "Asphalt")
    cornice(p, w, h, "corbel", "PaintBrown", "StuccoCream")
    slope(p, -5, 5, 5.0, 3.95, 0.8, "ShingleBrown")
    p.done()


def street(Part):
    """Roads, sidewalks, parking lines and lots."""
    p = Part("Street")
    p.box(WEST, EAST, CURB_S, CURB_N, -0.12, 0, "Road")
    cross = [EDISON, CLERMONT, *SUPERIOR]
    for x0, x1 in cross:
        p.box(x0, x1, -48, CURB_S, -0.12, 0, "Road")
        p.box(x0, x1, CURB_N, 58, -0.12, 0, "Road")
    blocks = [(WEST, EDISON[0]), (EDISON[1], CLERMONT[0]), (CLERMONT[1], SUPERIOR[0][0]), (SUPERIOR[0][1], SUPERIOR[1][0]), (SUPERIOR[1][1], EAST)]
    for i, (x0, x1) in enumerate(blocks):
        median = i == 3
        for front, back, s in ((CURB_S, -48, -1), (CURB_N, 58, 1)):
            walk = front + s * 4.6
            p.box(x0, x1, *sorted((front + s * 0.15, front + s * 0.75)), -0.02, CURB, "Concrete")
            p.box(x0, x1, *sorted((front + s * 0.75, front + s * 1.45)), -0.02, CURB, "Concrete" if median else "Pavers")
            p.box(x0, x1, *sorted((front + s * 1.45, walk)), -0.02, CURB, "Concrete")
            p.box(x0, x1, *sorted((walk, back)), -0.02, CURB - 0.005, "Grass" if median or i in (0, 4) else "Lot")
            for k in range(int((x1 - x0) / 3) or 1):  # curb stones
                n = int((x1 - x0) / 3) or 1
                p.box(x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n - 0.01, *sorted((front, front + s * 0.15)), -0.05, CURB, "Concrete", 0.015)
            for x, q in ((x0, 0.15), (x1, -0.15)):
                p.box(min(x, x + q), max(x, x + q), *sorted((front, back)), -0.05, CURB + 0.001, "Concrete")
            SOLID.append((x0, x1, *sorted((front, back)), -0.1, CURB))
        if i in (1, 2):  # sidewalks along the cross streets
            for x, q in ((x0, 3.0), (x1, -3.0)):
                for front, back in ((-8.5, -48), (18.1, 58)):
                    p.box(min(x, x + q), max(x, x + q), back if back < front else front, front if back < front else back, -0.02, CURB + 0.002, "Concrete")
    SOLID.append((WEST, EAST, -48, 58, -1.0, 0))
    # Grass: Kingsbury Park and the corner lot, plus the red mulch sign park
    for x0, x1, y0, y1, m in ((90.6, 103.8, -30, -8.6, "Grass"), (114.2, 121.3, -30, -8.6, "Grass"), (-46.2, -31.4, -20, -8.4, "Mulch")):
        p.box(x0, x1, y0, y1, 0, CURB + 0.015, m)
    p.box(93, 94.6, -30, -8.4, 0, CURB + 0.02, "Concrete")
    # Paint
    y = (CURB_S + CURB_N) / 2
    for x0, x1 in ((WEST, EDISON[0] - 3), (EDISON[1] + 3, CLERMONT[0] - 3), (CLERMONT[1] + 3, SUPERIOR[0][0] - 3)):
        for d in (-0.16, 0.06):
            p.box(x0, x1, y + d, y + d + 0.1, 0, 0.004, "RoadYellow")
    for start, end in ((-166, -32), (-12, 118)):  # slanted stalls, south; parallel stalls, north
        for i in range(int((end - start) / 3.4)):
            x = start + i * 3.4
            quad(p, [(x, CURB_S + 0.1, 0.004), (x + 0.11, CURB_S + 0.1, 0.004), (x - 1.89, CURB_S + 4.4, 0.004), (x - 2.0, CURB_S + 4.4, 0.004)], "RoadPaint", 0.003)
        for i in range(int((end - start) / 6.5)):
            x = start + i * 6.5
            p.box(x, x + 0.1, CURB_N - 2.4, CURB_N - 0.5, 0, 0.004, "RoadPaint")
            p.box(x - 0.6, x + 0.7, CURB_N - 2.4, CURB_N - 2.3, 0, 0.004, "RoadPaint")
    for x0, x1 in cross:  # crosswalks
        for x in (x0 - 2.6, x1 + 0.8):
            for d in (0, 1.7):
                p.box(x + d, x + d + 0.15, CURB_S, CURB_N, 0, 0.004, "RoadPaint")
        for yy in (CURB_S - 2.6, CURB_N + 0.8):
            for d in (0, 1.7):
                p.box(x0, x1, yy + d, yy + d + 0.15, 0, 0.004, "RoadPaint")
    for x, yy in ((-60, 2), (30, 7), (84, 3.5), (-120, 6)):
        p.tube((x, yy, 0), (x, yy, 0.006), 0.34, "MetalDark", sides=28)
    p.done()


def furniture(Part, put):
    p = Part("BellLamp")  # tall lamp over the road (+Y), small lamp over the sidewalk
    m = "PaintBlack"
    p.tube((0, 0, 0), (0, 0, 0.25), 0.32, m, 0.28, 8)
    p.tube((0, 0, 0.25), (0, 0, 1.0), 0.2, m, 0.13, 12)
    p.tube((0, 0, 1.0), (0, 0, 1.08), 0.18, m, 0.18, 12)
    p.tube((0, 0, 1.0), (0, 0, 6.6), 0.09, m, 0.06, 12)
    def bell(y, z, r):
        p.tube((0, y, z), (0, y, z + r * 0.35), r, m, r * 0.62, 20)
        p.tube((0, y, z + r * 0.35), (0, y, z + r * 1.2), r * 0.62, m, r * 0.2, 16)
        p.tube((0, y, z + r * 1.2), (0, y, z + r * 1.9), r * 0.2, m, r * 0.08, 10)
        p.ball((0, y, z + 0.02), r * 0.55, "LampGlow", 0.4)
    arm = [(0, 6.4), (0.25, 6.95), (0.75, 7.3), (1.35, 7.25)]
    for (a, b), (c, d) in zip(arm, arm[1:]):
        p.tube((0, a, b), (0, c, d), 0.04, m, sides=8)
    bell(1.4, 6.5, 0.45)
    p.tube((0, 0, 4.1), (0, -0.7, 4.3), 0.03, m, sides=8)
    bell(-0.72, 3.85, 0.24)
    p.tube((0, 0, 4.7), (1.15, 0, 5.75), 0.018, "PaintWhite", sides=6)  # flag pole
    # A small flag, hanging a little loose
    for i in range(7):
        z0 = 5.05 + i * 0.09
        quad(p, [(0.42, 0.012 * (i % 2), z0), (1.5, 0.06, z0 - 0.28), (1.5, 0.06, z0 - 0.19), (0.42, 0.012 * (i % 2), z0 + 0.09)], "PaintRed" if i % 2 == 0 else "PaintWhite", 0.006)
    quad(p, [(0.42, 0.04, 5.33), (0.88, 0.055, 5.21), (0.88, 0.055, 5.54), (0.42, 0.04, 5.68)], "PaintNavy", 0.07)
    p.done()

    p = Part("Bench")
    for x in (-0.8, 0.8):
        p.box(x - 0.03, x + 0.03, -0.25, 0.25, 0, 0.44, m)
    for i in range(8):
        p.box(-0.95, 0.95, -0.26 + i * 0.066, -0.22 + i * 0.066, 0.44, 0.465, m)
    p.done()

    p = Part("Bins")
    for x, c in ((-0.33, "PaintBlack"), (0.33, "PaintBlack")):
        p.tube((x, 0, 0.05), (x, 0, 0.9), 0.24, "Rubber", 0.24, 16)
        for k in range(16):
            t = math.tau * k / 16
            p.tube((x + 0.26 * math.cos(t), 0.26 * math.sin(t), 0.05), (x + 0.28 * math.cos(t), 0.28 * math.sin(t), 0.95), 0.012, c, sides=5)
        p.tube((x, 0, 0.9), (x, 0, 0.98), 0.3, c, 0.3, 18)
    p.done()

    p = Part("OldSigns")  # the retro sign park
    boards = (("COLD ROOT BEER", "PaintRed", "PaintWhite"), ("MOTEL", "PaintTeal", "PaintCream"), ("TIRES", "PaintGold", "PaintBlack"), ("EAT", "PaintBlue", "PaintWhite"))
    for i, (t, c, ink) in enumerate(boards):
        x, z = -5 + i * 3.3, 3.4 + (i % 2) * 0.7
        for d in (-1.15, 1.15):
            p.tube((x + d, 0, 0), (x + d, 0, z + 0.7), 0.05, "MetalDark", sides=8)
        p.box(x - 1.2, x + 1.2, -0.1, 0.1, z - 0.55, z + 0.55, c, 0.03)
        p.text(t, x, 0.11, z, min(0.62, 3.6 / len(t)), ink, 0.02)
    p.done()

    p = Part("TrafficLight")  # arm reaches along +X
    p.tube((0, 0, 0), (0, 0, 6.2), 0.12, "PaintBlack", 0.09, 14)
    p.tube((0, 0, 5.7), (6.5, 0, 6.3), 0.07, "PaintBlack", 0.05, 10)
    for x in (3.4, 6.2):
        z = 5.7 + x * 0.09
        p.box(x - 0.17, x + 0.17, -0.15, 0.15, z - 1.05, z, "PaintBlack", 0.02)
        for k, c in enumerate(("NeonRed", "PaintGold", "PaintGreen")):
            for s in (-1, 1):
                p.tube((x, 0.15 * s, z - 0.18 - k * 0.33), (x, 0.165 * s, z - 0.18 - k * 0.33), 0.11, c, sides=14)
    p.done()

    for x in (-160, -128, -90, -50):
        put("BellLamp", x, CURB_S - 0.7, CURB, 0)
        put("BellLamp", x + 14, CURB_N + 0.7, CURB, 180)
    for x in (-10, 24, 60, 95):
        put("BellLamp", x, CURB_S - 0.7, CURB, 0)
        put("BellLamp", x + 14, CURB_N + 0.7, CURB, 180)
    for x, y, a in ((72, CURB_S - 1.5, 0), (-108, CURB_N + 1.5, 180), (-36, CURB_N + 1.5, 180), (62, CURB_N + 1.5, 180), (106, CURB_N + 1.5, 180), (-38, -13, 0)):
        put("Bench", x, y, CURB, a)
    for x, y in ((-162, CURB_S - 1.4), (-160, CURB_N + 1.4), (-28.6, CURB_S - 1.6), (91.5, -9.5)):
        put("Bins", x, y, CURB)
    put("OldSigns", -38.8, -15, CURB)
    for x, y in ((97.5, -14), (100.5, -21), (118, -16), (-196, -14), (-190, 26), (160, -16), (166, 27), (154, 29)):
        put("Tree", x, y, CURB, (x * 37) % 360, 0.8)
    for x, y, a in ((-28, CURB_S - 0.8, 0), (-17, CURB_N + 0.8, 180), (123.6, CURB_N + 0.9, 0), (147.4, CURB_S - 0.9, 180)):
        put("TrafficLight", x, y, CURB, a)
    for x, y in ((-33, CURB_N + 1.0), (118, CURB_N + 1.0), (-170, CURB_N + 1.0), (40, CURB_S - 1.0)):
        put("Hydrant", x, y, CURB)
    put("NewsBox", 6.2, -7.5, CURB)
    put("Dumpster", 24.6, 30, CURB, 90)
    put("TrashBags", 23, 27.6, CURB)
    put("Boxes", 27.6, 25, CURB, 12)
    for x in (-150, -105, -60, 30, 75):
        put("UtilityPole", x, -44, CURB, 90)
