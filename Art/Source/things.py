"""Makes the picture of everything you can carry: Content/UI/Things/<number>.png, numbered like Things() in TownLoot.cpp.

  python things.py          all of them
  python things.py 5 14     only those two
"""
import math
import os
import random
import sys

import bpy
from mathutils import Vector

import bench
import bench_sets
from bench import KIT, ROOT, Prop

M = bench_sets.M
OUT = os.path.join(ROOT, "Content", "UI", "Things")
MADE = []


def thing(make):
    MADE.append(make)
    return make


@thing
def television(p):
    p.block(0, 0, 32, 94, 4, 54, M("Black"), 1)
    p.block(0, -2.1, 32.6, 91, 0.3, 51, M("Screen"), 0.1)
    for x in (-28, 28):
        p.cord([(x, -10, 0.6), (x, 0, 5), (x, 10, 0.6)], 0.9, M("Black"), 10, 4)


@thing
def console(p):
    p.block(0, 6, 4, 34, 24, 7, M("Black"), 1)
    p.block(-6, -6.1, 4, 14, 0.3, 0.5, M("Dark"), 0)
    p.disc(0.5, 0.3, M("GlowGreen"), (13, -6, 4))
    for s in (-1, 1):
        p.lump((6 + s * 5.4, -18, 2.4), 4, M("Ivory"), (0.8, 1.35, 0.6), detail=4, turn=(0, 0, -s * 22))
        p.lathe([(1.4, 0), (1.2, 1.6), (1.7, 2.2), (0, 2.5)], M("Black"), (6 + s * 3, -17.4, 3.8), sides=24)
    p.block(6, -18.6, 2.8, 10, 6, 3.4, M("Ivory"), 1.4)
    for i, c in enumerate(("GlowGreen", "RedPlastic", "Blue", "Yellow")):
        a = i * math.pi / 2
        p.disc(0.55, 0.5, M(c), (12.2 + 1.2 * math.cos(a), -19 + 1.2 * math.sin(a), 4.4), (0, 0, 0))


@thing
def silverware(p):
    p.block(0, 0, 2, 34, 26, 4, M("Walnut"), 0.6)
    p.block(0, 0, 4.1, 31, 23, 0.4, M("Velvet"), 0.1)
    for i in range(3):
        y = 0
        x = -11.5 + 4 * i
        p.cord([(x, -9, 4.9), (x, 0, 5.1), (x, 4, 4.9)], 0.42, M("Chrome"), 10, 4)
        p.block(x, 5.4, 5, 1.9, 3, 0.3, M("Chrome"), 0.12)
        for k in (-0.7, 0, 0.7):
            p.cord([(x + k, 6.6, 5), (x + k, 9.8, 5.2)], 0.17, M("Chrome"), 8, 2)
        x += 12
        p.cord([(x, -9, 4.9), (x, 0, 5.1), (x, 5, 4.9)], 0.42, M("Chrome"), 10, 4)
        p.lump((x, 7.2, 5.1), 1.3, M("Chrome"), (0.95, 1.8, 0.3), detail=4)


@thing
def laptop(p):
    p.block(0, 0, 1, 34, 23, 1.6, M("Mid"), 0.6)
    p.block(0, 11.8, 12, 34, 1, 22, M("Mid"), 0.4, turn=(-14, 0, 0))
    p.block(0, 11.1, 12, 32, 0.3, 20, M("Screen"), 0, turn=(-14, 0, 0))
    for r in range(5):
        for c in range(13):
            p.block(-14.4 + 2.4 * c, 7.4 - 2.2 * r, 1.9, 2.0, 1.8, 0.35, M("Black"), 0.12)
    p.block(0, -7.6, 1.85, 10, 5.6, 0.1, M("Gray"), 0)


@thing
def jewelry(p):
    p.block(0, 0, 4, 22, 15, 8, M("Walnut"), 0.6)
    p.block(0, 0, 8, 19.6, 12.6, 0.4, M("Velvet"), 0)
    p.block(0, 9.6, 14, 22, 3.4, 14, M("Walnut"), 0.6, turn=(-14, 0, 0))
    p.block(0, 7.7, 14, 18.6, 0.4, 10.6, M("Velvet"), 0, turn=(-14, 0, 0))
    pts = [(8 * math.cos(a), -1 + 4.4 * math.sin(a), 8.8) for a in (math.tau * k / 26 for k in range(26))]
    for q in pts:
        p.lump(q, 0.85, M("Pearl"), detail=3)
    p.lathe([(1.3, 0), (1.3, 0.5), (0.9, 0.5), (0.9, 0), (1.3, 0)], M("Gold"), (-2.4, -1.4, 8.4), (30, 0, 20), 32)
    p.lump((2.4, -1.4, 9.2), 1.5, M("Ruby"), (1, 1, 0.8), detail=1)
    p.cord([(-7, -7.8, 6), (0, -9, 1.5), (5, -10, 0.3), (10, -9, 0.3)], 0.28, M("Gold"), 8, 6)
    p.lathe([(1.6, 0), (1.6, 0.5), (0, 0.5)], M("Gold"), (0, -7.4, 4.4), (90, 0, 0), 24)


def watch_face(p, face, case):
    p.lathe([(2.2, -0.6), (2.5, 0), (2.4, 0.6), (2.0, 0.8), (1.95, 0.5), (0, 0.5)], M(case), (0, 0, 4.6), (90, 0, 0), 64)
    p.disc(1.95, 0.55, M(face), (0, 0, 4.6))
    for i in range(12):
        a = math.tau * i / 12
        p.block(math.sin(a) * 1.55, -0.6, 4.6 + math.cos(a) * 1.55, 0.12, 0.08, 0.42, M(case), 0, turn=(0, math.degrees(a), 0))
    for a, long in ((-60, 1.0), (60, 1.45)):
        r = math.radians(a)
        p.block(math.sin(r) * long / 2, -0.68, 4.6 + math.cos(r) * long / 2, 0.13, 0.06, long, M("Ink" if face != "Ink" else case), 0, turn=(0, a, 0))
    p.lathe([(0.35, 0), (0.35, 0.5), (0, 0.5)], M(case), (2.4, 0, 4.6), (0, 90, 0), 16)


@thing
def gold_watch(p):
    watch_face(p, "Ivory", "Gold")
    for i in range(3, 23):  # links around a wrist
        a = math.tau * i / 25
        y, z = 3.3 * (1 - math.cos(a)), 4.6 - 0.0 + 3.1 * math.sin(a)
        for x in (-0.95, 0, 0.95):
            p.block(x, y, z, 0.86, 0.45, 0.8, M("Gold" if x else "Brass"), 0.14, turn=(math.degrees(-a), 0, 0))


@thing
def painting(p):
    from mathutils import noise
    p.block(0, 0, 30, 66, 1, 50, M("Paper"), 0)
    for x, z, w, t in ((0, 57, 78, 7), (0, 3, 78, 7), (-35.5, 30, 7, 60), (35.5, 30, 7, 60)):
        p.block(x, -0.8, z, w, 4.5, t, M("Gold"), 2)
    p.block(0, -0.7, 42, 64, 0.5, 24, M("Sky"), 0)
    p.block(0, -0.9, 18, 64, 0.5, 26, M("Turf"), 0)
    p.block(0, -1.2, 26, 64, 0.4, 5, M("Water2"), 0)
    p.lump((14, -1, 44), 4.5, M("Sun"), (1, 0.15, 1), detail=4)
    for i in range(16):
        x = -30 + 4 * i
        p.lathe([(2.6, 0), (1.7, 4), (2, 4), (1, 8), (1.2, 8), (0, 13 + 3 * math.sin(i * 2.1))], M("Pinetree"), (x, -1.6, 27 - abs(math.sin(i)) * 2), sides=9)


@thing
def phone(p):
    p.block(0, 0, 8, 7.4, 0.9, 15.4, M("Black"), 0.42)
    p.block(0, -0.42, 8, 6.8, 0.1, 14.6, M("Screen"), 0)
    for r in range(4):
        for c in range(4):
            p.block(-2.4 + 1.6 * c, -0.5, 12.4 - 1.9 * r, 1.15, 0.06, 1.15, M(("Blue", "GlowGreen", "Orange", "Ivory", "RedPlastic", "Yellow")[(r * 5 + c * 2) % 6]), 0)
    p.disc(0.18, 0.1, M("Dark"), (0, -0.46, 14.7), sides=16)


@thing
def car_stereo(p):
    p.block(0, 8, 3, 18, 16, 5.4, M("Mid"), 0.2)
    p.block(0, -0.8, 3, 19.4, 1.8, 6.2, M("Black"), 0.5)
    p.block(1.2, -1.8, 4, 9, 0.2, 2, M("GlowAmber"), 0)
    p.block(0.4, -1.8, 1.9, 12, 0.3, 0.45, M("Ink"), 0.1)
    for x in (-7, 7.8):
        p.lathe([(1.5, 0), (1.4, 1.6), (1.1, 1.8), (0, 1.8)], M("Chrome"), (x, -1.6, 3), (90, 0, 0), 28)
    for i in range(6):
        p.block(-3 + 1.5 * i, -1.8, 0.9, 1.1, 0.4, 0.6, M("Gray"), 0.1)
    for i, c in enumerate(("Red", "Yellow", "Blue")):
        p.cord([(-4 + 3 * i, 16, 3), (-4 + 4 * i, 20, 2), (-6 + 5 * i, 24, 0.5)], 0.25, M(c), 8, 5)


@thing
def drill(p):
    p.lathe([(2.6, 0), (3.2, 0.6), (3.2, 11), (2.6, 13), (1.7, 13.4), (1.7, 14), (1.5, 17), (0.8, 18)], M("Tool"), (6, 0, 17), (0, -90, 0), 40)
    p.lathe([(1.9, 0), (1.9, 2), (1.2, 4.6), (0, 4.6)], M("Black"), (-7.4, 0, 17), (0, -90, 0), 32)
    p.cord([(-11.6, 0, 17), (-20, 0, 17)], 0.32, M("Steel"), 10, 2)
    p.block(2.6, 0, 9.4, 4, 3.6, 13, M("Tool"), 1.1, turn=(0, -10, 0))
    p.block(2.8, 0, 9.4, 4.3, 2.6, 10, M("Rubber"), 0.9, turn=(0, -10, 0))
    p.block(0, 0, 13, 1.4, 1.8, 3, M("RedPlastic"), 0.4)
    p.block(2, 0, 2.2, 10, 6.4, 4.4, M("Black"), 0.8)


@thing
def copper_wire(p):
    for k in range(9):
        r = 8 + 0.5 * math.sin(k * 2.2)
        p.cord([(r * math.cos(a), r * math.sin(a), 1 + 0.55 * k + 0.4 * math.sin(3 * a + k)) for a in (math.tau * i / 20 for i in range(21))], 0.5, M("Shinycopper"), 10, 3)
    p.cord([(8, 0, 5), (11, -4, 4), (14, -9, 0.6)], 0.5, M("Shinycopper"), 10, 6)
    for a in (40, 200):
        p.block(8 * math.cos(math.radians(a)), 8 * math.sin(math.radians(a)), 3.4, 3.4, 1.2, 7, M("Black"), 0.4, spin=a)


@thing
def jacket(p):
    body = [(-22, 0), (22, 0), (23, 30), (21, 48), (10, 55), (-10, 55), (-21, 48), (-23, 30)]
    p.sheet(body, 8, M("Leather"), (0, 4, 4), bevel=3)
    for s in (-1, 1):
        p.cord([(s * 18, 0, 53), (s * 27, -1, 40), (s * 31, -2, 24), (s * 30, -3, 8)], 6, M("Leather"), 20, 6, 4.4)
        p.sheet([(s * 1, 38), (s * 3, 58), (s * 11, 57), (s * 13, 45), (s * 7, 44)], 1.4, M("Leather"), (0, -4, 4), bevel=0.5)
        p.cord([(s * 8, -4.6, 14), (s * 16, -4.6, 18)], 0.35, M("Chrome"), 8, 2)
    p.cord([(0, -4.4, 5), (0, -4.6, 42)], 0.5, M("Chrome"), 8, 2)
    p.block(0, 0, 5.4, 45, 9, 4, M("Leather"), 1)


@thing
def shades(p):
    for s in (-1, 1):
        p.lump((s * 3.6, 0, 3), 2.9, M("Lens"), (1.1, 0.14, 0.85), detail=4)
        p.cord([(s * 3.6 + 3.3 * math.cos(a), 0, 3 + 2.55 * math.sin(a)) for a in (math.tau * i / 16 for i in range(17))], 0.24, M("Gold"), 10, 4)
        p.cord([(s * 6.8, 0, 4.2), (s * 7.4, 1, 4.2), (s * 7.2, 9, 3.6), (s * 6.8, 13, 1.6)], 0.24, M("Black"), 10, 5)
    p.cord([(-0.9, 0, 4), (0, -0.2, 4.5), (0.9, 0, 4)], 0.24, M("Gold"), 10, 4)


@thing
def rod(p):
    a, b = Vector((-22, 0, 4)), Vector((34, 0, 60))
    at = lambda t: tuple(a + (b - a) * t)
    p.cord([a, at(0.32)], 1.5, M("Cork"), 16, 2)
    p.cord([at(0.32), b], 0.75, M("Red"), 12, 4, 0.25)
    p.lathe([(2.4, -2), (2.4, 2), (3.2, 2.4), (3.2, 3), (0, 3)], M("Dark"), at(0.38)[:1] + (-4.6, at(0.38)[2] - 4), (90, 0, 0), 36)
    p.lathe([(2.1, -2.6), (2.1, 2)], M("Ivory"), at(0.38)[:1] + (-4.4, at(0.38)[2] - 4), (90, 0, 0), 30)
    p.cord([(at(0.38)[0], -8, at(0.38)[2] - 4), (at(0.38)[0] + 5, -9, at(0.38)[2] - 6)], 0.5, M("Chrome"), 8, 2)
    for t in (0.55, 0.7, 0.84, 0.97):
        x, _, z = at(t)
        p.cord([(x + 1.1 * math.cos(k), 0, z - 1.8 + 1.1 * math.sin(k)) for k in (math.tau * i / 12 for i in range(13))], 0.16, M("Chrome"), 6, 3)
    p.lump((at(0.97)[0], 0, 34), 1.8, M("RedPlastic"), detail=4)
    p.cord([(at(0.97)[0], 0, 34), (at(0.97)[0], 0, at(0.97)[2] - 2)], 0.08, M("Ivory"), 6, 2)


@thing
def baseball_card(p):
    p.block(0, 0, 6, 8.4, 0.9, 11.6, M("Glass"), 0.3)
    p.block(0, 0, 6, 6.6, 0.1, 9.2, M("Paper"), 0)
    p.block(0, -0.1, 6.5, 5.8, 0.06, 7.2, M("Turf"), 0)
    p.block(0, -0.13, 8.4, 5.8, 0.06, 3.4, M("Sky"), 0)
    p.lump((0, -0.2, 8.3), 0.8, M("Skin"), (0.85, 0.15, 1), detail=4)  # nobody in particular
    p.lump((0, -0.24, 8.8), 0.86, M("Blue"), (0.95, 0.15, 0.5), detail=4)
    p.block(0, -0.2, 5.6, 2.2, 0.14, 3.6, M("Ivory"), 0.05)
    p.cord([(0.9, -0.3, 6.8), (1.9, -0.3, 6.6), (2, -0.3, 7.6)], 0.32, M("Ivory"), 8, 3)
    p.cord([(1.9, -0.36, 7.4), (0.8, -0.36, 10)], 0.17, M("Oak"), 8, 2, 0.28)
    p.block(0, -0.15, 2.2, 5.8, 0.08, 0.9, M("Gold"), 0)


@thing
def ring(p):
    p.lathe([(1.0, -0.22), (1.12, -0.2), (1.16, 0), (1.12, 0.2), (1.0, 0.22), (0.96, 0), (1.0, -0.22)], M("Gold"), (0, 0, 1.15), (90, 0, 20), 96)
    p.lathe([(0, -0.55), (0.5, 0), (0.5, 0.07), (0.3, 0.24), (0, 0.24)], M("Diamond"), (0, 0, 2.8), sides=8)
    for k in range(4):
        a = math.tau * k / 4 + 0.4
        p.cord([(0.12 * math.cos(a), 0.12 * math.sin(a), 2.2), (0.45 * math.cos(a), 0.45 * math.sin(a), 2.65), (0.44 * math.cos(a), 0.44 * math.sin(a), 2.92)], 0.05, M("Gold"), 8, 4)


@thing
def sandwich(p):
    tri = [(-7, 0), (7, 0), (0, 7)]
    y = 0
    for mat, thick, big in (("Bread", 1.6, 1), ("Lettuce", 0.6, 1.06), ("Meat", 0.8, 1.02), ("Cheese", 0.5, 1.05), ("Bread", 1.6, 1)):  # lying down, cut side toward you
        p.sheet([(x * big, z * big) for x, z in tri], thick, M(mat), (0, 0, y + thick), (90, 0, 0), bevel=0.3)
        y += thick
    p.sheet([(-7.6, -0.4), (7.6, -0.4), (0, 7.8)], y + 0.5, M("Bag"), (0, 0, y + 0.25), (90, 0, 0), bevel=0.2)


@thing
def energy_drink(p):
    p.lathe([(0, 0.4), (2, 0.4), (2.3, 0), (2.65, 1), (2.65, 14.4), (2.3, 15.6), (2.35, 16), (2.1, 16), (2.0, 15.6), (0, 15.6)], M("Chrome"), sides=64)
    p.lathe([(2.67, 1.2), (2.67, 14.2)], M("Black"), sides=64)
    p.sheet([(0.7, 13), (-1.4, 7.4), (-0.1, 7.6), (-0.9, 2.6), (1.5, 8.6), (0.2, 8.4)], 0.35, M("GlowGreen"), (0, -2.45, 0), bevel=0)
    p.block(0.3, -0.5, 15.9, 1.0, 1.7, 0.12, M("Steel"), 0.05)


@thing
def lockpicks(p):
    p.block(0, 0, 0.4, 20, 13, 0.8, M("Leather"), 0.3)
    p.block(0, -3.6, 1, 20, 5.6, 0.7, M("Leather"), 0.3)
    for i, bend in enumerate((0.9, -0.6, 0.4, 0, 1.3, -1.0)):
        x = -7.6 + 3 * i
        p.cord([(x, -3, 1.8), (x, 7, 1.6), (x, 11, 1.6), (x + bend, 12.4, 1.6)], 0.24, M("Steel"), 8, 5)
        p.block(x, 1.4, 1.7, 1.1, 5, 0.7, M("Black"), 0.25)


@thing
def axe(p):
    p.cord([(-24, 0, 4), (-8, 0, 13), (12, 0, 33), (24, 0, 46)], 1.5, M("Oak"), 16, 6)
    head = [(-4, 3), (4, 3), (12, 7), (13, 0), (12, -7), (4, -3), (-4, -3)]
    p.sheet(head, 3, M("Steel"), (20, 1.5, 42), (0, 45, 0), bevel=0.9)
    p.sheet([(-4, 3), (3, 3), (3, -3), (-4, -3)], 3.3, M("Red"), (20, 1.65, 42), (0, 45, 0), bevel=0.6)


@thing
def chainsaw(p):
    p.block(8, 0, 10, 22, 14, 14, M("Orange"), 2.4)
    p.block(8, -7, 9, 13, 1.4, 8, M("Black"), 0.6)
    p.lathe([(3.4, 0), (3.2, 1.2), (0, 1.3)], M("Dark"), (8, -7.4, 9), (90, 0, 0), 32)
    p.sheet([(-3, -3.4), (-36, -2.8), (-39, 0), (-36, 2.8), (-3, 3.4)], 0.6, M("Steel"), (0, 0, 9), bevel=0)
    for i in range(15):
        for z in (3.5 - 0.04 * i, -3.5 + 0.04 * i):
            p.block(-4 - 2.2 * i, -0.3, 9 + z, 1.5, 0.9, 0.9, M("Dark"), 0.15)
    p.cord([(0, 6, 15), (0, 5, 22), (0, -5, 22), (0, -7, 13)], 1.1, M("Black"), 14, 6)
    p.cord([(16, 0, 16), (28, 0, 17), (31, 0, 10), (18, 0, 5)], 1.6, M("Black"), 14, 6)


@thing
def shovel(p):
    p.sheet([(-9, 0), (9, 0), (9.4, -14), (6, -23), (0, -27), (-6, -23), (-9.4, -14)], 0.7, M("Steel"), (0, 0, 28), (-8, 0, 0), bevel=0.2)
    p.cord([(0, -0.5, 18), (0, -1, 32), (0, 2, 60), (0, 3, 92)], 1.6, M("Oak"), 16, 4)
    p.cord([(-5.5, 3, 98), (0, 3, 98.4), (5.5, 3, 98)], 1.4, M("Black"), 12, 4)
    for s in (-1, 1):
        p.cord([(0, 3, 90), (s * 5.4, 3, 98)], 0.9, M("Black"), 12, 2)


@thing
def sapling(p):
    p.lathe([(5, 0), (6.6, 9.6), (7.2, 9.8), (7.2, 11), (6.4, 11), (6, 9.4), (0, 9.4)], M("Clay"), sides=48)
    p.lump((0, 0, 9.4), 6, M("Dirt"), (1, 1, 0.16), 0.3)
    p.cord([(0, 0, 9), (0.6, 0, 18), (-0.4, 0, 28), (0, 0, 36)], 0.6, M("Bark"), 10, 5, 0.2)
    rnd = random.Random(3)
    for i in range(46):
        a, z = i * 2.4, 15 + 21 * i / 46
        r = (37 - z) * 0.34 + 1
        p.cord([(0, 0, z), (r * 0.6 * math.cos(a), r * 0.6 * math.sin(a), z + 1), (r * math.cos(a), r * math.sin(a), z + 0.2)], 0.1, M("Bark"), 6, 2)
        for t in (0.6, 1):
            p.lump((r * t * math.cos(a), r * t * math.sin(a), z + 0.8), 1.5, M("Leaf"), (1.3, 0.8, 0.22), 0.2, 2, i, (rnd.uniform(-40, 40), rnd.uniform(-40, 40), math.degrees(a)))


@thing
def radio(p):
    p.block(0, 0, 11, 30, 11, 20, M("Oak"), 2.6)
    p.block(-5, -5.4, 11, 16, 0.6, 15, M("Burlap"), 0.2)
    for i in range(6):
        p.block(-5, -6, 5 + 2.4 * i, 16, 0.7, 0.5, M("Walnut"), 0.2)
    p.disc(4, 0.6, M("Ivory"), (9, -5.4, 14))
    p.disc(3.4, 0.7, M("GlowAmber"), (9, -5.4, 14))
    p.block(9.9, -6.4, 15, 0.25, 0.2, 3, M("Red"), 0, turn=(0, 40, 0))
    for x in (6.6, 11.4):
        p.lathe([(1.5, 0), (1.4, 1.5), (0, 1.7)], M("Brass"), (x, -5.4, 6), (90, 0, 0), 28)


@thing
def coin(p):
    p.lathe([(0, 0), (1.85, 0), (1.95, 0.1), (1.95, 0.32), (1.8, 0.4), (1.7, 0.32), (0, 0.32)], M("Silver"), (0, 0, 2), (90, 0, 14), 96)
    for i in range(60):
        a = math.tau * i / 60
        q = 1.6
        x, z = q * math.sin(a), q * math.cos(a)
        t = math.radians(14)
        p.lump((x * math.cos(t) + 0.34 * math.sin(t), x * math.sin(t) - 0.34 * math.cos(t), 2 + z), 0.05, M("Silver"), detail=1)
    p.words("1921", (0.09, -0.33, 1.1), 0.55, M("Silver"), (90, 0, 14), 0.05)
    p.sheet([(0.85 * (1 if k % 2 == 0 else 0.42) * math.sin(math.pi * k / 5), 0.85 * (1 if k % 2 == 0 else 0.42) * math.cos(math.pi * k / 5)) for k in range(10)], 0.09, M("Silver"), (0.07, -0.3, 2.35), (0, 0, 14), 0.02)


@thing
def bandage(p):
    p.lathe([(0.8, 0), (3, 0), (3.1, 0.3), (3.1, 6.7), (3, 7), (0.8, 7)], M("Gauze"), sides=48)
    for r in (1.4, 1.9, 2.4):
        p.lathe([(r, 7), (r + 0.1, 7.12), (r + 0.2, 7)], M("Gauze"), sides=48)
    p.sheet([(0, 0), (9, 0), (9, 7), (0, 7)], 0.14, M("Gauze"), (0, -3, 0), (0, 0, 10), 0)
    p.block(6.4, -2.1, 3.5, 2.4, 0.2, 0.9, M("Steel"), 0.1, spin=10)


@thing
def disinfectant(p):
    p.lathe([(0, 0), (3.4, 0), (3.7, 0.5), (3.7, 11), (3, 13), (1.6, 14), (1.6, 15)], M("Amberglass"), sides=56)
    p.lathe([(1.9, 14.4), (1.9, 17), (1.7, 17.3), (0, 17.3)], M("Ivory"), sides=36)
    p.lathe([(3.74, 2.4), (3.74, 9.6)], M("Paper"), sides=56)
    p.block(0, -3.7, 6.4, 0.9, 0.2, 3, M("RedPlastic"), 0)
    p.block(0, -3.7, 6.4, 3, 0.2, 0.9, M("RedPlastic"), 0)


@thing
def suture_kit(p):
    p.block(0, 0, 0.6, 22, 15, 1.2, M("Steel"), 0.5)
    p.block(0, 0, 1.3, 20, 13, 0.3, M("Blue"), 0.1)
    for s in (-1, 1):
        p.cord([(-7, 0.3 * s, 2), (0, 0.5 * s, 2), (4, 1.6 * s, 2)], 0.3, M("Chrome"), 10, 4)
        p.cord([(5.6 + 1.6 * math.cos(a), 2.4 * s + 1.4 * math.sin(a), 2) for a in (math.tau * i / 12 for i in range(13))], 0.28, M("Chrome"), 8, 3)
    p.cord([(-4 + 2 * math.cos(a), 4 + 1.6 * math.sin(a), 2) for a in (0.2 + 0.3 * k for k in range(11))], 0.13, M("Chrome"), 8, 3)
    p.block(5.4, -4.6, 2.2, 6, 2.6, 1.4, M("Ivory"), 0.3)
    p.cord([(-7, -4, 1.7), (-3, -5, 1.8), (0, -3.6, 1.8), (2.4, -4.6, 1.9)], 0.1, M("Ink"), 6, 6)


@thing
def splint(p):
    for x in (-3.6, 3.6):
        p.block(x, 0, 14, 4, 1, 28, M("Pine"), 0.4)
    for z in (5, 14, 23):
        p.block(0, 0, z, 13, 2.4, 3, M("Gauze"), 0.8)
        p.block(3, -1.3, z, 3, 0.5, 2.2, M("Blue"), 0.15)


@thing
def painkiller(p):
    p.lathe([(0, 0), (2.4, 0), (2.6, 0.4), (2.6, 7), (2, 7.8)], M("Amberclear"), sides=48)
    p.lathe([(2.6, 7.6), (2.8, 7.8), (2.8, 9.8), (2.6, 10), (0, 10)], M("Ivory"), sides=36)
    p.lathe([(2.64, 1.6), (2.64, 6)], M("Paper"), sides=48)
    for x, y, a in ((4.6, -2.4, 20), (6.2, -0.4, 80), (3.4, -4.2, -30)):
        for s, mat in ((-1, "RedPlastic"), (1, "Ivory")):
            r = math.radians(a)
            p.lump((x + s * 0.4 * math.cos(r), y + s * 0.4 * math.sin(r), 0.5), 0.5, M(mat), (1.4, 1, 1), detail=3, turn=(0, 0, a))


def materials():
    from build_kit import plain, textured
    for name, tint in (("Silver", (1.05, 1.03, 0.98)), ("Shinycopper", (1.2, 0.56, 0.34))):
        textured("Bench" + name, "Brushed", 0.3, tint)
    plain("BenchGold", (0.85, 0.52, 0.16), 0.2, 1)
    textured("BenchLeather", "Skin", 0.10, (0.20, 0.14, 0.11))
    for name, color, rough, metal, glow, alpha in (
            ("Tool", (0.85, 0.42, 0.02), 0.4, 0, 0, 1), ("Screen", (0.02, 0.05, 0.09), 0.08, 0, 0, 1), ("Velvet", (0.16, 0.012, 0.03), 0.95, 0, 0, 1), ("Pearl", (0.92, 0.88, 0.82), 0.18, 0, 0, 1), ("Ruby", (0.6, 0.0, 0.04), 0.05, 0.2, 0, 1),
            ("Sky", (0.30, 0.50, 0.68), 0.7, 0, 0, 1), ("Water2", (0.10, 0.28, 0.42), 0.4, 0, 0, 1), ("Sun", (1.0, 0.62, 0.2), 0.7, 0, 0, 1), ("Pinetree", (0.03, 0.10, 0.05), 0.8, 0, 0, 1),
            ("Lens", (0.015, 0.012, 0.01), 0.04, 0.2, 0, 1), ("Cork", (0.62, 0.42, 0.24), 0.9, 0, 0, 1), ("Diamond", (0.90, 0.96, 1.0), 0.02, 0.75, 0, 1), ("Bread", (0.72, 0.48, 0.24), 0.9, 0, 0, 1),
            ("Lettuce", (0.20, 0.42, 0.06), 0.6, 0, 0, 1), ("Cheese", (0.95, 0.58, 0.08), 0.45, 0, 0, 1), ("Clay", (0.50, 0.20, 0.10), 0.85, 0, 0, 1), ("Leaf", (0.09, 0.27, 0.05), 0.55, 0, 0, 1),
            ("Amberglass", (0.16, 0.055, 0.01), 0.08, 0, 0, 1), ("Amberclear", (0.85, 0.32, 0.03), 0.08, 0, 0, 0.6)):
        plain("Bench" + name, color, rough, metal, glow, alpha)


def render(number, make):
    scene = bpy.context.scene
    for o in list(scene.objects):
        bpy.data.objects.remove(o)
    p = Prop(f"Thing{number}")
    make(p)
    o = bpy.data.objects.new("thing", p.done())
    scene.collection.objects.link(o)
    away = Vector((0.42, 1.0, -0.42)).normalized()
    right = away.cross(Vector((0, 0, 1))).normalized()
    up = right.cross(away)
    points = [v.co for v in o.data.vertices]
    spans = [(min(q.dot(a) for q in points), max(q.dot(a) for q in points)) for a in (right, up, away)]
    middle = sum((a * (lo + hi) / 2 for a, (lo, hi) in zip((right, up, away), spans)), Vector())
    size = max(spans[0][1] - spans[0][0], spans[1][1] - spans[1][0]) * 1.2
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    cam.data.lens, cam.data.sensor_width, cam.data.clip_start = 85, 36, 0.001
    cam.location = middle - away * size * 85 / 36
    cam.rotation_euler = away.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    for side, high, near, watts, big, color in ((-0.9, 1.0, 0.9, 26, 0.9, (1, 0.95, 0.88)), (1.2, 0.3, 0.2, 14, 0.7, (0.7, 0.84, 1)), (0.2, 0.9, -1.2, 24, 0.8, (1, 1, 1))):
        lamp = bpy.data.objects.new("Lamp", bpy.data.lights.new("Lamp", "AREA"))
        lamp.data.size, lamp.data.energy, lamp.data.color = big * size, watts * size * size, color
        lamp.location = middle + (right * side + up * high - away * near) * size
        lamp.rotation_euler = (middle - lamp.location).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(lamp)
    if not scene.world:
        world = bpy.data.worlds.new("Sky")
        world.use_nodes = True
        sky = world.node_tree.nodes.new("ShaderNodeTexEnvironment")
        sky.image = bpy.data.images.load(os.path.join(bench.HERE, "textures", "T_Sky_BC.jpg"), check_existing=True)
        world.node_tree.links.new(sky.outputs[0], world.node_tree.nodes["Background"].inputs[0])
        world.node_tree.nodes["Background"].inputs[1].default_value = 0.5
        scene.world = world
    scene.render.engine, scene.render.film_transparent = "CYCLES", True
    c = scene.cycles
    c.samples, c.use_adaptive_sampling, c.use_denoising, c.max_bounces = 48, True, True, 8
    scene.view_settings.view_transform, scene.view_settings.look = "AgX", "AgX - Medium High Contrast"
    scene.render.resolution_x = scene.render.resolution_y = 256
    scene.render.image_settings.file_format, scene.render.image_settings.color_mode = "PNG", "RGBA"
    scene.render.filepath = os.path.join(OUT, f"{number}.png")
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bench_sets.materials()
    materials()
    os.makedirs(OUT, exist_ok=True)
    wanted = [int(a) for a in sys.argv[1:]] or range(len(MADE))
    for number in wanted:
        render(number, MADE[number])
