"""Measures the real town: every building's roof, every tree, and every paved lot and driveway.

Writes antigo_survey.json, which build_kit.py reads. Run it only to measure again; it downloads about 1 GB.

    pip install numpy scipy opencv-python-headless scikit-image shapely pyproj pyarrow laspy lazrs
    python Art/Source/survey.py /somewhere/with/10GB

Sources, both free to use:
  - USGS 3D Elevation Program lidar, Langlade County, 2017. Public domain.
  - Overture Maps building outlines: (c) OpenStreetMap contributors and Microsoft, ODbL.
  - USDA NAIP aerial photos, 2020s, from The National Map. Public domain. They give the colors of roofs, lots, streets and pools.
  - Overture Maps places: which buildings are businesses, and of what kind. See businesses().
The lidar is a laser survey from a plane. It knows shapes and heights, and how bright the ground is, but no colors.
Nothing here comes from Google: its terms don't allow measuring or tracing Street View or its aerial photos.
"""
import concurrent.futures as cf
import io
import json
import math
import multiprocessing as mp
import os
import sys
import time
import urllib.parse
import urllib.request

import cv2
import numpy as np
import shapely
from scipy import ndimage
from shapely import affinity

HERE = os.path.dirname(os.path.abspath(__file__))
LIDAR = "https://usgs-lidar-public.s3.amazonaws.com/USGS_LPC_WI_Langlade_2017_LAS_2019/"
OVERTURE = "overturemaps-us-west-2/release/2026-12-16.0/theme=buildings/type=building/"
PHOTOS = "https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPImagery/ImageServer/exportImage?"
AREA = (-89.187, 45.118, -89.118, 45.180)  # west, south, east, north
MAP = "+proj=tmerc +lat_0=45.1405 +lon_0=-89.1525 +datum=WGS84 +units=m"
# Game coordinates to map meters. Fitted to 67 outlines that are in both antigo_map.json and OpenStreetMap, half a meter off on average.
TURN = np.array([[1.00111597, 0.0233153651, -117.264066], [-0.0236844606, 0.997925744, -1.45371325]])
BACK = np.linalg.inv(TURN[:, :2])
CELL, WEST, SOUTH, WIDE, HIGH = 0.5, -2110.0, -1840.0, 7984, 10228
GRIDS = ("ground", "roof", "roofs", "roof_top", "tree", "trees", "single", "first", "first_ground", "bright")


def to_game(x, y):
    return (np.c_[x, y] - TURN[:, 2]) @ BACK.T


def fetch(path):
    for attempt in range(5):
        try:
            return urllib.request.urlopen(LIDAR + path, timeout=60).read()
        except OSError:
            if attempt == 4:
                raise


# ---------- download ----------
def outlines(folder):
    path = os.path.join(folder, "outlines.json")
    if os.path.exists(path):
        return json.load(open(path))
    import pyarrow.compute as pc
    import pyarrow.fs as fs
    import pyarrow.parquet as pq
    s3 = fs.S3FileSystem(anonymous=True, region="us-west-2")
    w, s, e, n = AREA

    def one(name):
        f = pq.ParquetFile(s3.open_input_file(name))
        columns = [f.metadata.schema.column(i).path for i in range(f.metadata.num_columns)]
        found = []
        for g in range(f.metadata.num_row_groups):
            q = {k: f.metadata.row_group(g).column(columns.index("bbox." + k)).statistics for k in ("xmin", "xmax", "ymin", "ymax")}
            if q["xmin"].min > e or q["xmax"].max < w or q["ymin"].min > n or q["ymax"].max < s:
                continue
            t = f.read_row_group(g, columns=["bbox", "geometry"])
            b = t["bbox"].combine_chunks()
            hit = pc.and_(pc.and_(pc.less(b.field("xmin"), e), pc.greater(b.field("xmax"), w)), pc.and_(pc.less(b.field("ymin"), n), pc.greater(b.field("ymax"), s)))
            found += [shapely.from_wkb(v).wkt for v in t.filter(hit)["geometry"].to_pylist()]
        return found

    files = [f.path for f in s3.get_file_info(fs.FileSelector(OVERTURE)) if f.path.endswith(".parquet")]
    with cf.ThreadPoolExecutor(16) as pool:
        found = [g for part in pool.map(one, files) for g in part]
    json.dump(found, open(path, "w"))
    return found


def tiles():
    from pyproj import Transformer
    e = json.loads(fetch("ept.json"))["bounds"]
    side = e[3] - e[0]
    turn = Transformer.from_crs(4326, 3857, always_xy=True)
    (x0, y0), (x1, y1) = turn.transform(*AREA[:2]), turn.transform(*AREA[2:])

    def near(key):
        d, x, y, _ = map(int, key.split("-"))
        s = side / 2 ** d
        return e[0] + x * s < x1 and e[0] + (x + 1) * s > x0 and e[1] + y * s < y1 and e[1] + (y + 1) * s > y0

    found, todo = [], ["0-0-0-0"]
    with cf.ThreadPoolExecutor(16) as pool:
        while todo:
            more = []
            for page in pool.map(lambda k: json.loads(fetch(f"ept-hierarchy/{k}.json")), todo):
                for k, n in page.items():
                    if near(k):
                        if n == -1:
                            more.append(k)
                        elif n:
                            found.append(k)
            todo = more
    return sorted(found)


def points(job):
    """Downloads some tiles and keeps the points in game coordinates."""
    path, keys = job
    if os.path.exists(path):
        return
    import laspy
    from pyproj import Transformer
    turn, parts = Transformer.from_crs(3857, MAP, always_xy=True), []
    for k in keys:
        p = laspy.read(io.BytesIO(fetch(f"ept-data/{k}.laz")))
        g = to_game(*turn.transform(np.asarray(p.x), np.asarray(p.y)))
        ok = (g[:, 0] > WEST) & (g[:, 0] < WEST + WIDE * CELL) & (g[:, 1] > SOUTH) & (g[:, 1] < SOUTH + HIGH * CELL)
        a = np.zeros(ok.sum(), dtype=[("x", "f4"), ("y", "f4"), ("z", "f4"), ("c", "u1"), ("r", "u1"), ("n", "u1"), ("i", "u2")])
        a["x"], a["y"] = g[ok].T
        for k_, v in (("z", p.z), ("c", p.classification), ("r", p.return_number), ("n", p.number_of_returns), ("i", p.intensity)):
            a[k_] = np.asarray(v)[ok]
        parts.append(a)
    np.save(path, np.concatenate(parts))


# ---------- grids ----------
def grids(folder, files):
    """Sorts the points into half-meter squares."""
    out = {k: os.path.join(folder, k + ".npy") for k in GRIDS}
    if all(os.path.exists(p) for p in out.values()):
        return
    N = WIDE * HIGH
    count = lambda k, w=None: np.bincount(k, w, N).astype("f4")
    ground, grounds, bright, first, first_ground, roof, roofs, trees, single = (np.zeros(N, "f4") for _ in range(9))
    tree, roof_top = np.full(N, -1e9, "f4"), np.full(N, -1e9, "f4")
    for f in files:
        a = np.load(f)
        i, j = ((a["y"] - SOUTH) / CELL).astype(int), ((a["x"] - WEST) / CELL).astype(int)
        ok = (i >= 0) & (i < HIGH) & (j >= 0) & (j < WIDE)
        a, k = a[ok], (i * WIDE + j)[ok]
        c, z = a["c"], a["z"]
        low, one = (c == 2) | (c == 9), a["r"] == 1  # 2 ground, 5 tall plants, 6 buildings, 9 water
        ground += count(k[low], z[low])
        grounds += count(k[low])
        bright += count(k[low & one], a["i"][low & one])
        first_ground += count(k[low & one])
        first += count(k[one])
        m = c == 6
        roof += count(k[m], z[m])
        roofs += count(k[m])
        np.maximum.at(roof_top, k[m], z[m])
        m = c == 5
        np.maximum.at(tree, k[m], z[m])
        trees += count(k[m])
        single += count(k[m & (a["n"] == 1)])
    shape = (HIGH, WIDE)
    # Ground under houses and trees is filled in from what's around it.
    small = lambda q, w, h: cv2.resize(q, (w, h), interpolation=cv2.INTER_AREA)
    level = [tuple(small(q.reshape(shape), WIDE // 4, HIGH // 4) for q in (ground, grounds))]
    while min(level[-1][0].shape) > 4:
        level.append(tuple(small(q, max(1, q.shape[1] // 2), max(1, q.shape[0] // 2)) for q in level[-1]))
    fill = level[-1][0] / np.maximum(level[-1][1], 1e-6)
    for z, n in level[-2::-1]:
        fill = np.where(n > 1e-3, z / np.maximum(n, 1e-6), cv2.resize(fill, (z.shape[1], z.shape[0])))
    floor = cv2.resize(fill, (WIDE, HIGH)).astype("f4")
    base = floor.ravel()
    made = {"ground": floor, "roof": np.where(roofs > 0, roof / np.maximum(roofs, 1) - base, np.nan), "roofs": roofs, "roof_top": np.where(roofs > 0, roof_top - base, 0),
            "tree": np.where(trees > 0, tree - base, 0), "trees": trees, "single": single, "first": first, "first_ground": first_ground,
            "bright": np.where(first_ground > 0, bright / np.maximum(first_ground, 1), np.nan)}
    for k, q in made.items():
        np.save(out[k], q.reshape(shape).astype("f4"))


# ---------- trees ----------
def find_trees(G):
    """One entry per crown: x, y, height, radius, 1 for evergreen."""
    from skimage.segmentation import watershed
    v = np.clip(G("tree"), 0, 38)
    on_roof = cv2.boxFilter((G("roofs") > 0).astype("f4"), -1, (7, 7)) > 0.25
    v[on_roof & (v < cv2.dilate(G("roof_top"), np.ones((5, 5), "u1")) + 1.6)] = 0  # chimneys and dormers
    v[cv2.boxFilter((v > 1.5).astype("f4"), -1, (7, 7), normalize=False) < 14] = 0  # wires
    top = cv2.dilate(v, np.ones((2, 2), "u1"))
    soft = cv2.GaussianBlur(top, (0, 0), 1.8)
    peaks = np.zeros(v.shape, bool)
    steps = ((2.5, 1.25), (7, 2.0), (11, 2.75), (15, 3.75), (19, 4.5), (99, 0))  # taller trees stand further apart
    for (lo, reach), (hi, _) in zip(steps, steps[1:]):
        k = int(reach / CELL)
        disk = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * k + 1, 2 * k + 1))
        peaks |= (cv2.dilate(soft, disk) <= soft) & (top >= lo) & (top < hi)
    label, n = ndimage.label(peaks & (soft > 1.2))
    at = np.array(ndimage.maximum_position(soft, label, range(1, n + 1)))
    seeds = np.zeros(v.shape, "i4")
    seeds[at[:, 0], at[:, 1]] = np.arange(1, n + 1)
    crown = watershed(-soft, seeds, mask=top > 1.8)
    add = lambda q: np.bincount(crown.ravel(), q.ravel(), n + 1)[1:]
    area = add(np.ones(v.shape, "f4")) * CELL * CELL
    hits = add(G("trees"))
    # The plane flew before the leaves were out. A laser goes through a bare tree and echoes several times, but stops at a spruce.
    dense = add(G("single")) / np.maximum(hits, 1)
    tall = ndimage.maximum(top, crown, range(1, n + 1))
    keep = (area >= 3) & (hits >= 8)
    return [[round(WEST + (j + 0.5) * CELL, 1), round(SOUTH + (i + 0.5) * CELL, 1), round(float(h), 1), round(math.sqrt(a / math.pi), 1), int(d > 0.42)]
            for (i, j), h, a, d in zip(at[keep], tall[keep], area[keep], dense[keep])]


# ---------- paving ----------
def find_paving(G, photo):
    """Asphalt is dark to the laser and grass is bright. Roads from the map say how dark, block by block.

    The photo adds concrete and gravel, which the laser can't tell from grass. Tree shade hides the photo's part, so the two fill in for each other.
    """
    with open(os.path.join(HERE, "antigo_map.json")) as f:
        M = json.load(f)
    bright = G("bright")
    seen = np.isfinite(bright)
    share = cv2.boxFilter(seen.astype("f4"), -1, (3, 3))
    soft = cv2.boxFilter(np.nan_to_num(bright), -1, (3, 3)) / np.maximum(share, 1e-3)
    seen = cv2.boxFilter(seen.astype("f4"), -1, (5, 5)) > 0.3
    road = np.zeros(bright.shape, "u1")
    grid = lambda p: np.round((np.array(p) - [WEST, SOUTH]) / CELL - 0.5).astype("i4")
    for r in M["roads"]:
        if len(r["p"]) > 1 and r["w"] >= 8:
            cv2.polylines(road, [grid(r["p"])], False, 1, 8)

    def around(mask, q):
        k = 64
        level = np.full((HIGH // k + 1, WIDE // k + 1), np.nan)
        for i in range(level.shape[0]):
            for j in range(level.shape[1]):
                w = (slice(max(0, i * k - k), i * k + 2 * k), slice(max(0, j * k - k), j * k + 2 * k))
                m = mask[w] & seen[w]
                if m.sum() > 150:
                    level[i, j] = np.percentile(soft[w][m], q)
        level = np.where(np.isfinite(level), level, np.nanmedian(level)).astype("f4")
        return cv2.resize(cv2.GaussianBlur(level, (0, 0), 1), (WIDE, HIGH))

    dark, light = around(road > 0, 50), around(road == 0, 65)
    tone = (soft - dark) / np.maximum(light - dark, 1)
    wild = np.zeros(bright.shape, "u1")
    for a in M["land"]:
        if a["k"] in ("water", "farm", "forest", "pitch"):
            cv2.fillPoly(wild, [grid(a["p"])] + [grid(h) for h in a["h"]], 1)
    mask = ((tone < 0.5) & seen & (wild == 0) & (G("roofs") == 0)).astype("u1")
    r, g, b = (photo[:, :, k].astype("i2") for k in range(3))
    light, pale = cv2.transform(np.array(photo), np.array([[0.3, 0.59, 0.11]])), g <= np.maximum(r, b) + 1
    tree = cv2.dilate((G("trees") > 0).astype("u1"), np.ones((3, 3), "u1")) > 0
    roof = cv2.dilate((G("roofs") > 0).astype("u1"), np.ones((3, 3), "u1")) > 0
    plain = pale & (light > 128) & (wild == 0) & ~tree & ~roof
    sure = plain & (r - b < 26)  # gray: asphalt or concrete
    dry = plain & (r - b < 48) & (tone < 0.72)  # tan: gravel if the laser agrees, dry grass if not
    seen_grass = (g > r + 6) & (g > b + 10) & (light > 100) & ~tree  # sunny lawn beats the laser
    mask = ((mask > 0) & ~seen_grass | sure | dry).astype("u1")
    # Close the painted lines and parked cars, then drop anything thinner than a driveway.
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, np.ones((3, 3), "u1"))
    mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, np.ones((4, 4), "u1"))
    lanes = np.zeros(mask.shape, "u1")
    for r in M["roads"]:  # streets are drawn from the map; left in, they would join every driveway in town into one shape
        if len(r["p"]) > 1:
            wide = 15 if r["k"] in ("trunk", "prim") else 5 if r["w"] < 7 else min(11, max(8.2, r["w"]))
            cv2.polylines(mask, [grid(r["p"])], False, 0, round(wide / CELL))
            cv2.polylines(lanes, [grid(r["p"])], False, 1, round(wide / CELL))
    mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, np.ones((4, 4), "u1"))
    mask = cv2.medianBlur(mask, 5)  # rounds off the ragged edges
    # Paving leads somewhere. Small patches out in a field or under the trees are bare dirt.
    near = cv2.distanceTransform(1 - (cv2.dilate(lanes, np.ones((3, 3), "u1")) | (G("roofs") > 0)).astype("u1"), cv2.DIST_L2, 3) * CELL
    rings, tree = cv2.findContours(mask, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE)
    place = lambda c: (c[:, 0, :] + 0.5) * CELL + [WEST, SOUTH]
    out = []
    for i, c in enumerate(rings):
        if tree[0][i][3] != -1 or cv2.contourArea(c) * CELL * CELL < 14:
            continue
        if cv2.contourArea(c) * CELL * CELL < 900 and near[c[:, 0, 1], c[:, 0, 0]].min() > 4:
            continue
        holes, k = [], tree[0][i][2]
        while k != -1:
            if cv2.contourArea(rings[k]) * CELL * CELL > 12:
                holes.append(place(rings[k]))
            k = tree[0][k][0]
        g = shapely.Polygon(place(c), holes).buffer(0.25).buffer(0).simplify(0.6)
        for q in getattr(g, "geoms", [g]):
            if q.area > 14 and 2 * q.area / q.length > 1.1:  # its width on average, so big lots that wind around town stay
                out.append([[[round(x, 1), round(y, 1)] for x, y in ring.coords[:-1]] for ring in (q.exterior, *q.interiors)])
    return out


# ---------- buildings ----------
def fit(u, v, z):
    """The best roof over one rectangle: error, kind, height at the eave, height at the top."""
    hu, hv = max(abs(u).max(), 0.5), max(abs(v).max(), 0.5)
    middle = float(np.median(z))
    best = [np.minimum(abs(z - middle), 1.2).mean(), "flat", middle, middle]
    long, short = max(hu, hv), min(hu, hv)
    over, along = (abs(v), abs(u)) if hu >= hv else (abs(u), abs(v))
    # Ridge along u, ridge along v, and a hip. A plainer roof wins a near tie.
    for q, kind, reach, cost in ((abs(v), "u", hv, 0.02), (abs(u), "v", hu, 0.02), (np.maximum(over, along - (long - short)), "hip", short, 0.035)):
        A, w = np.c_[np.ones_like(q), q], np.ones_like(z)
        for _ in range(4):  # ignore chimneys and branches
            c = np.linalg.lstsq(A * w[:, None], z * w, rcond=None)[0]
            e = abs(z - A @ c)
            w = 1 / np.sqrt(np.maximum(e, 0.08))
        error = np.minimum(e, 1.2).mean() + cost
        if 0.12 < -c[1] < 2 and error < best[0]:
            best = [error, kind, float(c[0] + c[1] * reach), float(c[0])]
    return best


def rectangles(p):
    """Cuts an outline into rectangles, biggest first."""
    k = 0.25
    x0, y0, x1, y1 = p.bounds
    w, h = int((x1 - x0) / k) + 1, int((y1 - y0) / k) + 1
    if w * h > 250000:
        return []
    m = np.zeros((h, w), "u1")
    cv2.fillPoly(m, [np.round((np.array(p.exterior.coords) - [x0, y0]) / k).astype("i4")], 1)
    whole, out = m.sum(), []
    while m.sum() > 0.07 * whole and len(out) < 5:
        up, best = np.zeros(w, int), (0,)
        for y in range(h):
            up = np.where(m[y] > 0, up + 1, 0)
            stack = []
            for x in range(w + 1):
                q, start = up[x] if x < w else 0, x
                while stack and stack[-1][1] >= q:
                    start, tall = stack.pop()
                    if tall * (x - start) > best[0]:
                        best = (tall * (x - start), start, y - tall + 1, x, y + 1)
                stack.append((start, q))
        if best[0] * k * k < 5:
            break
        _, a, b, c, d = best
        m[b:d, a:c] = 0
        if min(c - a, d - b) * k >= 1.8:
            out.append([x0 + a * k, y0 + b * k, x0 + c * k, y0 + d * k])
    return out


ROOF = ROOFS = None


def open_roofs(folder):
    global ROOF, ROOFS
    ROOF, ROOFS = (np.load(os.path.join(folder, k + ".npy"), mmap_mode="r") for k in ("roof", "roofs"))


def measure(text):
    """Outline, turn, and a list of [x0, y0, x1, y1, kind, eave, top] in the turned frame. None where the survey saw no building."""
    p = shapely.from_wkt(text)
    a, b, c, d = p.bounds
    i0, i1 = max(0, int((b - 4 - SOUTH) / CELL)), min(HIGH, int((d + 4 - SOUTH) / CELL) + 1)
    j0, j1 = max(0, int((a - 4 - WEST) / CELL)), min(WIDE, int((c + 4 - WEST) / CELL) + 1)
    z = np.array(ROOF[i0:i1, j0:j1])
    ii, jj = np.nonzero(np.isfinite(z) & (z > 1.6))
    zz, xy = z[ii, jj], np.c_[WEST + (j0 + jj + 0.5) * CELL, SOUTH + (i0 + ii + 0.5) * CELL]
    if len(zz) < 8 or len(zz) < 0.12 * p.area / CELL ** 2:
        return None
    # Outlines were traced from photos and can sit a little off, so slide each one onto the measured roof.
    hit = np.zeros(z.shape, "u1")
    hit[ii, jj] = 1
    score, ring, best = cv2.boxFilter(hit.astype("f4"), -1, (3, 3)) - 0.35, np.array(p.exterior.coords), (0, 0, 0)
    for dx in np.arange(-2, 2.1, 0.5):
        for dy in np.arange(-2, 2.1, 0.5):
            q = np.zeros(z.shape, "u1")
            cv2.fillPoly(q, [np.round((ring + [dx, dy] - [WEST + j0 * CELL, SOUTH + i0 * CELL]) / CELL - 0.5).astype("i4")], 1)
            s = (score * q).sum() - 0.4 * math.hypot(dx, dy)
            if s > best[0]:
                best = (s, dx, dy)
    p = affinity.translate(p, best[1], best[2])
    box = np.array(p.minimum_rotated_rectangle.exterior.coords)
    e = max(box[1:3] - box[:2], key=lambda q: math.hypot(*q))
    turn = math.atan2(e[1], e[0]) % math.pi
    uv = xy @ np.array([[math.cos(turn), -math.sin(turn)], [math.sin(turn), math.cos(turn)]])
    out = []

    def cover(r, depth):
        k = (uv[:, 0] > r[0] + 0.1) & (uv[:, 0] < r[2] - 0.1) & (uv[:, 1] > r[1] + 0.1) & (uv[:, 1] < r[3] - 0.1)
        if k.sum() < 6:
            return
        q, h = uv[k], zz[k]
        middle = lambda t: ((t[0] + t[2]) / 2, (t[1] + t[3]) / 2)
        roof = lambda t, m: fit(*(q[m] - middle(t)).T, h[m])
        error, kind, eave, top = roof(r, slice(None))
        if depth < 2 and error > 0.22 and len(h) > 24 and p.area < 900:  # a tall part and a low part side by side
            best = (0.62 * error,)
            for axis in (0, 1):
                for cut in np.arange(r[axis] + 2.4, r[axis + 2] - 2.39, 0.5):
                    left = q[:, axis] < cut
                    if min(left.sum(), (~left).sum()) < 8:
                        continue
                    one, two = list(r), list(r)
                    one[axis + 2] = two[axis] = float(cut)
                    s = (roof(one, left)[0] * left.sum() + roof(two, ~left)[0] * (~left).sum()) / len(h)
                    if s < best[0]:
                        best = (s, one, two)
            if len(best) > 1 and error - best[0] > 0.1:
                cover(best[1], depth + 1)
                cover(best[2], depth + 1)
                return
        out.append([*(round(float(t), 2) for t in r), kind, round(eave, 2), round(top, 2)])

    for r in rectangles(affinity.rotate(p, -turn, origin=(0, 0), use_radians=True)):
        cover(r, 0)
    return [shapely.to_wkt(p, rounding_precision=2), round(turn, 4), out, round(float(np.percentile(zz, 60)), 2)]


def find_buildings(folder, G):
    from pyproj import Transformer
    turn, shapes = Transformer.from_crs(4326, MAP, always_xy=True), []
    for text in outlines(folder):
        g = shapely.from_wkt(text)
        for q in getattr(g, "geoms", [g]):
            p = shapely.Polygon(to_game(*turn.transform(*np.array(q.exterior.coords).T[:2]))).buffer(0)
            if p.geom_type == "Polygon" and p.area > 8 and shapely.box(-2095, -1825, 1867, 3258).contains(p.centroid):
                shapes.append(p.wkt)
    with mp.Pool(initializer=open_roofs, initargs=(folder,)) as pool:
        done = pool.map(measure, shapes, chunksize=20)
        # Sheds and garages the survey saw but nobody has traced.
        left = (G("roofs") > 0).astype("u1")
        grid = lambda p: np.round((np.array(p.exterior.coords) - [WEST, SOUTH]) / CELL - 0.5).astype("i4")
        for text, m in zip(shapes, done):
            p = shapely.from_wkt(m[0] if m else text).buffer(1.2)
            cv2.fillPoly(left, [grid(p)], 0)
        left = cv2.morphologyEx(cv2.morphologyEx(left, cv2.MORPH_CLOSE, np.ones((3, 3), "u1")), cv2.MORPH_OPEN, np.ones((4, 4), "u1"))
        extra = []
        for c in cv2.findContours(left, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)[0]:
            if cv2.contourArea(c) * CELL * CELL < 7:
                continue
            q = shapely.Polygon((c[:, 0, :] + 0.5) * CELL + [WEST, SOUTH]).buffer(0.25)
            r = q.minimum_rotated_rectangle
            if q.area > 0.62 * r.area:
                extra.append(r.wkt)
        more = [m for m in pool.map(measure, extra, chunksize=20) if m and m[2]]
    out = [m or [shapely.to_wkt(shapely.from_wkt(t), rounding_precision=2), None, [], 0] for t, m in zip(shapes, done)] + more
    print(len(shapes), "outlines,", sum(m is None for m in done), "of them not in the survey,", len(more), "more buildings found")
    ring = lambda t: [[round(x, 1), round(y, 1)] for x, y in shapely.from_wkt(t).exterior.coords[:-1]]
    return [[ring(t), a, r, h] for t, a, r, h in out]


# ---------- colors, from the aerial photos ----------
def aerial(folder):
    """The town's aerial photo on the same grid as the survey, as [row from the south, column, RGB]."""
    path = os.path.join(folder, "photo.npy")
    if os.path.exists(path):
        return np.load(path, mmap_mode="r")
    from pyproj import Transformer
    os.makedirs(os.path.join(folder, "photos"), exist_ok=True)
    utm, east, north = Transformer.from_crs(MAP, "EPSG:26916", always_xy=True), WIDE * CELL, HIGH * CELL
    find = lambda q: np.array(utm.transform(*(np.array(q) @ TURN[:, :2].T + TURN[:, 2]).T)).T  # game coordinates to the photo's own
    x, y = find([[WEST, SOUTH], [WEST + east, SOUTH], [WEST, SOUTH + north], [WEST + east, SOUTH + north]]).T
    x0, y0, side = math.floor(min(x)) - 10, math.floor(min(y)) - 10, 500
    nx, ny = math.ceil((max(x) + 10 - x0) / side), math.ceil((max(y) + 10 - y0) / side)

    def one(cell):
        i, j = cell
        name = os.path.join(folder, "photos", f"{i}_{j}.png")
        ask = {"f": "image", "bbox": f"{x0 + i * side},{y0 + j * side},{x0 + (i + 1) * side},{y0 + (j + 1) * side}", "bboxSR": 26916, "imageSR": 26916,
               "size": "1000,1000", "format": "jpgpng", "interpolation": "RSP_BilinearInterpolation", "bandIds": "0,1,2"}
        for attempt in range(7):
            if not os.path.exists(name):
                try:
                    data = urllib.request.urlopen(PHOTOS + urllib.parse.urlencode(ask), timeout=120).read()
                    with open(name, "wb") as f:
                        f.write(data)
                except OSError:
                    time.sleep(2 + 3 * attempt)
        return i, j, cv2.imread(name)

    whole = np.zeros((ny * 1000, nx * 1000, 3), np.uint8)
    with cf.ThreadPoolExecutor(6) as pool:  # more at once and the server gives up
        for i, j, tile in pool.map(one, [(i, j) for i in range(nx) for j in range(ny)]):
            if tile is None:
                raise SystemExit("The photo server is busy. Run this again later: finished pieces are kept.")
            whole[(ny - 1 - j) * 1000:(ny - j) * 1000, i * 1000:(i + 1) * 1000] = tile
    # The two grids differ by a slight turn, which is the same everywhere to within 2 cm.
    at = find([[WEST + 0.5 * CELL, SOUTH + 0.5 * CELL], [WEST + east, SOUTH + 0.5 * CELL], [WEST + 0.5 * CELL, SOUTH + north]])
    pixel = np.c_[(at[:, 0] - x0) * 2 - 0.5, (y0 + ny * side - at[:, 1]) * 2 - 0.5]
    grid = np.array([[0, 0], [WIDE - 0.5, 0], [0, HIGH - 0.5]])
    turn = cv2.getAffineTransform(grid.astype("f4"), pixel.astype("f4"))
    np.save(path, cv2.warpAffine(whole, turn, (WIDE, HIGH), flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP)[:, :, ::-1])
    return np.load(path, mmap_mode="r")


def cut(photo, shape):
    """The photo's pixels inside a shape given in game coordinates."""
    if shape.is_empty:
        return np.zeros((0, 3))
    a, b, c, d = shape.bounds
    j0, i0 = max(0, int((a - WEST) / CELL) - 1), max(0, int((b - SOUTH) / CELL) - 1)
    j1, i1 = min(WIDE, int((c - WEST) / CELL) + 2), min(HIGH, int((d - SOUTH) / CELL) + 2)
    if j1 - j0 < 2 or i1 - i0 < 2:
        return np.zeros((0, 3))
    m = np.zeros((i1 - i0, j1 - j0), "u1")
    for p in getattr(shape, "geoms", [shape]):
        cv2.fillPoly(m, [np.round((np.array(r.coords) - [WEST + j0 * CELL, SOUTH + i0 * CELL]) / CELL - 0.5).astype("i4") for r in (p.exterior, *p.interiors)], 1)
    return np.array(photo[i0:i1, j0:j1])[m > 0].astype(float)


def color(px, low, high):
    """Typical color, leaving out leaves, and taking only the pixels between two brightness percentiles. None if trees hide it."""
    px = px[px.sum(1) > 0]
    if len(px) < 4:
        return None
    r, g, b = px.T
    bare = px[~((g > r * 1.04) & (g > b * 1.12))]
    if len(bare) < max(4, 0.25 * len(px)):
        return None
    light = bare @ [0.3, 0.59, 0.11]
    lo, hi = np.percentile(light, (low, high))
    return np.median(bare[(light >= lo) & (light <= hi)], 0)


def surface(c):
    """What a paved area is made of, from its color."""
    if c is None:
        return "lot"
    light = c @ [0.3, 0.59, 0.11]
    return "gravel" if c[0] - c[2] > 17 and light < 210 else "concrete" if light > 206 else "blacktop" if light < 112 else "lot"


def painted(folder, buildings, paved):
    """Roof colors, as a short list of paints and one number for each building; what each paved area and street is made of; swimming pools."""
    photo = aerial(folder)
    inside = lambda rings, by: (lambda g: g if not g.is_empty else shapely.Polygon(rings[0]))(shapely.Polygon(rings[0], rings[1:]).buffer(0).buffer(-by))
    roofs = [color(cut(photo, inside(b[:1], 0.8)), 50, 90) for b in buildings]  # the sunny side
    seen = np.array([c for c in roofs if c is not None], "f4")
    lab = lambda c: cv2.cvtColor(c[None] / 255, cv2.COLOR_RGB2LAB)[0] * np.array([1, 2.4, 2.4], "f4")  # color counts more than brightness
    cv2.setRNGSeed(1)
    _, group, _ = cv2.kmeans(lab(seen), 22, None, (3, 200, 0.01), 6, cv2.KMEANS_PP_CENTERS)
    group = group[:, 0]
    paints = np.array([np.median(seen[group == k], 0) for k in range(22)])
    # Haze and the photo's own processing make everything pale. This brings asphalt, shingles and white roofs back to how bright they really are.
    paints = 0.8 * (paints / 255 * [1.01, 1, 0.965]) ** 3.3
    numbers = iter(group)
    roofs = [None if c is None else int(next(numbers)) for c in roofs]
    ground = [surface(color(cut(photo, inside(p, 0.6)), 70, 95)) for p in paved]
    with open(os.path.join(HERE, "antigo_map.json")) as f:
        roads = json.load(f)["roads"]
    streets = [surface(color(cut(photo, shapely.LineString(r["p"]).buffer(max(1.2, r["w"] / 2 - 1.8))), 35, 85)) if len(r["p"]) > 1 else "lot" for r in roads]
    # Pools: small patches of a blue that nothing else in a yard has.
    r, g, b = (photo[:, :, k].astype("i2") for k in range(3))
    blue = ((b - r > 45) & (g - r > 25) & (b > 120)).astype("u1")
    n, _, box, middle = cv2.connectedComponentsWithStats(blue)
    solid, pools = shapely.STRtree([shapely.Polygon(q[0]).buffer(0.5) for q in buildings]), []
    for k in range(1, n):
        x0, y0, w, h, size = box[k]
        if not 30 <= size <= 400 or size < 0.6 * w * h or max(w, h) > 2.6 * min(w, h):
            continue
        x, y = WEST + (middle[k][0] + 0.5) * CELL, SOUTH + (middle[k][1] + 0.5) * CELL
        if len(solid.query(shapely.Point(x, y), "within")) == 0:
            pools.append([round(float(x), 1), round(float(y), 1), round(float(w * CELL), 1), round(float(h * CELL), 1)])
    return [[round(float(v), 3) for v in p] for p in paints], roofs, ground, streets, pools


def main(folder):
    os.makedirs(os.path.join(folder, "points"), exist_ok=True)
    files = [os.path.join(folder, "points", f"{i}.npy") for i in range(160)]
    if not all(os.path.exists(f) for f in files):
        keys = tiles()
        with mp.Pool(12) as pool:
            pool.map(points, [(f, keys[i::160]) for i, f in enumerate(files)], chunksize=1)
    grids(folder, files)
    G = lambda k: np.load(os.path.join(folder, k + ".npy"))
    buildings, paved = find_buildings(folder, G), find_paving(G, aerial(folder))
    trees = find_trees(G)
    paints, roofs, ground, streets, pools = painted(folder, buildings, paved)
    out = {"credit": "Measured from USGS 3DEP lidar (Langlade County, 2017, public domain), USDA NAIP aerial photos (public domain) and Overture Maps outlines ((c) OpenStreetMap contributors, Microsoft; ODbL 1.0, https://overturemaps.org).",
           "units": "meters, x east, y north, heights above the ground",
           "paints": paints, "buildings": [[*b, c] for b, c in zip(buildings, roofs)], "trees": trees, "paved": [[k, *p] for k, p in zip(ground, paved)],
           "streets": streets, "pools": pools}
    with open(os.path.join(HERE, "antigo_survey.json"), "w") as f:
        f.write("{" + ",\n".join(f'"{k}": ' + (json.dumps(v) if isinstance(v, str) else "[\n" + ",\n".join(json.dumps(q, separators=(",", ":")) for q in v) + "]") for k, v in out.items()) + "}\n")
    print({k: len(v) for k, v in out.items()})


if __name__ == "__main__":
    main(sys.argv[1])
