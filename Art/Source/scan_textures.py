"""Swaps the hand-made base textures for public-domain (CC0) scans of real materials, matched by eye to Antigo.

The scans come from ambientCG and Poly Haven, through the zuujis-cc0 mirror on GitHub. Run after make_textures.py:
    python scan_textures.py
"""
import os
import urllib.error
import urllib.request

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT, RAW = os.path.join(HERE, "textures"), os.path.join(HERE, "scans")  # scans/ is a download cache, not committed
MIRROR = "https://raw.githubusercontent.com/zuujis-cc0/"

# our texture: (scan, repository, average color it should end up with or None, contrast, saturation)
# Neutral ones are pale on purpose: the models tint them to each paint or roof color.
SCANS = {
    "Brick": ("Bricks059", "ambientcg-materials-bricks-3", (142, 84, 66), 0.9, 0.85),
    "BrickPale": ("Bricks060", "ambientcg-materials-bricks-3", (212, 207, 200), 1.0, 0.6),
    "Block": ("Bricks063", "ambientcg-materials-bricks-3", (205, 200, 190), 1.0, 0.5),
    "Siding": ("WoodSiding009", "ambientcg-materials-wood-siding", (222, 221, 217), 0.9, 0.25),
    "Shingle": ("RoofingTiles003", "ambientcg-materials-roofing-tiles", (196, 192, 186), 1.0, 0.3),
    "Asphalt": ("Asphalt026B", "ambientcg-materials-asphalt-2", (136, 130, 122), 1.25, 0.6),  # sun-bleached, long cracks
    "AsphaltOld": ("Asphalt027C", "ambientcg-materials-asphalt-2", (108, 105, 101), 1.1, 0.5),
    "Concrete": ("Concrete042A", "ambientcg-materials-concrete-2", (166, 158, 145), 0.9, 0.8),
    "Grass": ("Grass005", "ambientcg-materials-grass", (94, 108, 58), 0.9, 0.62),
    "GrassWild": ("Grass004", "ambientcg-materials-grass", (112, 118, 58), 1.0, 0.9),
    "Gravel": ("Gravel003", "ambientcg-materials-gravel", (172, 158, 138), 1.0, 0.8),
    "Soil": ("brown_mud_leaves_01", "polyhaven-textures-ground-and-terrain", (84, 72, 50), 1.0, 0.9),
    "Bark": ("tree_bark_03", "polyhaven-textures-wood-3", (112, 100, 86), 1.0, 0.12),
}


def get(repo, path):
    file = os.path.join(RAW, os.path.basename(path))
    if not os.path.exists(file):
        os.makedirs(RAW, exist_ok=True)
        urllib.request.urlretrieve(f"{MIRROR}{repo}/main/{path}", file)
    return cv2.imread(file)


def maps(scan, repo):
    if scan[0].islower():  # Poly Haven
        base = f"{scan}/1k/{scan}_"
        arm = get(repo, base + "arm_1k.jpg")
        return get(repo, base + "diff_1k.jpg"), get(repo, base + "nor_gl_1k.jpg"), arm[:, :, 1], arm[:, :, 2]
    base = f"{scan}/1K-JPG/{scan}_1K-JPG_"
    rough = get(repo, base + "Roughness.jpg")[:, :, 0]
    try:
        ao = get(repo, base + "AmbientOcclusion.jpg")[:, :, 0]
    except urllib.error.HTTPError:  # flat materials come without one
        ao = np.full_like(rough, 255)
    return get(repo, base + "Color.jpg"), get(repo, base + "NormalGL.jpg"), rough, ao


def match(img, mean, contrast, saturation):
    """Keeps the scan's detail and moves its average color."""
    f = img.astype(np.float32)
    grey = f.mean(2, keepdims=True)
    f = grey + (f - grey) * saturation
    f = f - f.mean((0, 1)) + 0.0
    return np.clip(f * contrast + np.array(mean[::-1], np.float32), 0, 255).astype(np.uint8)


def write(name, kind, img, quality=88):
    cv2.imwrite(os.path.join(OUT, f"T_{name}_{kind}.jpg"), img, [cv2.IMWRITE_JPEG_QUALITY, quality])


def surfaces():
    for name, (scan, repo, mean, contrast, saturation) in SCANS.items():
        color, normal, rough, ao = (cv2.resize(m, (1024, 1024), interpolation=cv2.INTER_CUBIC) if m.shape[:2] != (1024, 1024) else m for m in maps(scan, repo))
        color = match(color, mean, contrast, saturation)
        if name == "Concrete":  # sidewalk joints: one tile is 3 m, so 2 x 2 slabs
            for v in (0, color.shape[0] // 2):
                for w, k in ((5, 0.72), (2, 0.42)):
                    for box in (np.s_[max(0, v - w):v + w + 1, :], np.s_[:, max(0, v - w):v + w + 1]):
                        color[box] = (color[box] * k).astype(np.uint8) if w == 2 else np.minimum(color[box], (color[box] * 0.93).astype(np.uint8))
        if name.startswith("Grass"):  # big soft patches, so lawns don't look like carpet
            r = np.random.default_rng(5)
            small = r.normal(size=(6, 6)).astype(np.float32)
            n = cv2.resize(np.tile(small, (3, 3)), (3072, 3072), interpolation=cv2.INTER_CUBIC)[1024:2048, 1024:2048]
            t = np.clip(0.5 + n * 0.22, 0, 1)[..., None]
            color = np.clip(color * (1 - t) * 0.94 + color * t * np.array((0.80, 1.04, 1.16)), 0, 255).astype(np.uint8)
        if name in ("Grass", "GrassWild", "Soil", "Gravel", "Bark"):
            rough = np.maximum(rough, 235)
        elif name.startswith("Asphalt") or name == "Concrete":
            rough = np.maximum(rough, 205)
        write(name, "BC", color, 84)
        write(name, "N", normal, 72)
        write(name, "ORM", np.dstack([np.zeros_like(rough), rough, ao]), 72)  # OpenCV order: metal, roughness, occlusion
        print(name, "from", scan)


def cutouts(scan):
    """Each leaf or twig in an atlas, as color and alpha."""
    base = f"{scan}/1K-JPG/{scan}_1K-JPG_"
    color, alpha = get("ambientcg-atlases", base + "Color.jpg"), get("ambientcg-atlases", base + "Opacity.jpg")[:, :, 0]
    n, _, stats, _ = cv2.connectedComponentsWithStats((alpha > 100).astype(np.uint8))
    out = []
    for x, y, w, h, area in stats[1:]:
        if area > 2500:
            out.append((color[y:y + h, x:x + w], alpha[y:y + h, x:x + w]))
    return out


def stamp(img, leaf, c, size, angle, light):
    color, alpha = leaf
    h, w = alpha.shape
    k = size / max(h, w)
    M = cv2.getRotationMatrix2D((w / 2, h / 2), angle, k)
    s = int(size * 1.5)
    M[:, 2] += s / 2 - np.array((w / 2, h / 2))
    if k < 0.5:  # shrink cleanly
        color, alpha = cv2.GaussianBlur(color, (0, 0), 0.4 / k), cv2.GaussianBlur(alpha, (0, 0), 0.3 / k)
    a = cv2.warpAffine(alpha, M, (s, s), flags=cv2.INTER_LINEAR) > 110
    p = np.clip(cv2.warpAffine(color, M, (s, s), flags=cv2.INTER_LINEAR).astype(np.float32) * light, 0, 255).astype(np.uint8)
    x, y = int(c[0] - s / 2), int(c[1] - s / 2)
    x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + s, img.shape[1]), min(y + s, img.shape[0])
    if x1 <= x0 or y1 <= y0:
        return
    a, p = a[y0 - y:y1 - y, x0 - x:x1 - x], p[y0 - y:y1 - y, x0 - x:x1 - x]
    part = img[y0:y1, x0:x1]
    part[a, :3] = p[a]
    part[a, 3] = 255


def shrink(img):
    """Down to 512 px without a dark or pale fringe around the leaves."""
    solid = (img[:, :, 3:] > 0).astype(np.float32)
    color, cover = cv2.resize(img[:, :, :3] * solid, (512, 512), interpolation=cv2.INTER_AREA), cv2.resize(solid, (512, 512), interpolation=cv2.INTER_AREA)[..., None]
    color = np.where(cover > 0.02, color / np.maximum(cover, 0.02), img[0, 0, :3])
    return np.dstack([np.clip(color, 0, 255), cover * 255]).astype(np.uint8)


def leaves():
    S, r = 1024, np.random.default_rng(7)
    maple = cutouts("LeafSet010")
    img = np.zeros((S, S, 4), np.uint8)
    img[:, :, :3] = (28, 62, 46)
    twigs = [(r.uniform(0, 6.28), r.uniform(0.5, 1)) for _ in range(15)]
    for a, d in twigs:
        cv2.line(img, (S // 2, S // 2), (int(S / 2 + S * 0.42 * d * np.cos(a)), int(S / 2 + S * 0.42 * d * np.sin(a))), (52, 66, 78, 255), 5)
    for k in range(230):  # dark leaves behind, bright ones in front
        a, d = twigs[r.integers(len(twigs))]
        d *= r.uniform(0.15, 1.0)
        c = (S / 2 + S * 0.42 * d * np.cos(a) + r.normal(0, 34), S / 2 + S * 0.42 * d * np.sin(a) + r.normal(0, 34))
        light = np.array((0.72, 0.70, 0.66)) * (0.62 + 0.65 * k / 230) * r.uniform(0.85, 1.12)
        stamp(img, maple[r.integers(len(maple))], np.clip(c, 60, S - 60), r.uniform(82, 122), r.uniform(0, 360), light)
    cv2.imwrite(os.path.join(OUT, "T_LeafBroad.png"), shrink(img))

    twig = sorted(cutouts("LeafSet019"), key=lambda q: -q[1].size)[:2]
    img = np.zeros((S, S, 4), np.uint8)  # an evergreen spray: twigs fanning out from the left edge, with gaps
    img[:, :, :3] = (30, 48, 34)
    cv2.line(img, (0, S // 2), (int(S * 0.8), S // 2), (44, 56, 72, 255), 8)
    for i in range(34):
        t = i / 33
        side = (-1, 1)[i % 2]
        a = side * r.uniform(18, 62) * (1 - 0.4 * t)
        size = S * r.uniform(0.26, 0.40) * (1 - 0.25 * t)
        x, y = S * (0.04 + 0.76 * t) + np.cos(np.radians(a)) * size * 0.45, S / 2 + np.sin(np.radians(a)) * size * (0.5 + 0.55 * (1 - t))
        light = np.array((0.95, 1.0, 1.0)) * (0.55 + 0.6 * i / 33) * r.uniform(0.8, 1.15)
        stamp(img, twig[r.integers(len(twig))], (x, y), size, -a + r.uniform(-14, 14), light)
    cv2.imwrite(os.path.join(OUT, "T_LeafNeedle.png"), shrink(img))
    print("leaves from LeafSet010 and LeafSet019")


def sky():
    """Backdrop for the Blender previews only."""
    img = get("ambientcg-hdris-4", "DaySkyHDRI047B/2K/DaySkyHDRI047B_2K_TONEMAPPED.jpg")
    write("Sky", "BC", img, 88)


if __name__ == "__main__":
    surfaces()
    leaves()
    sky()
