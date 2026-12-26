"""Makes every texture in the city kit from scratch. All of them tile. Run: python make_textures.py"""
import math
import os

import cv2
import numpy as np

SIZE = 1024
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures")
rng = np.random.default_rng(11)
Y, X = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32) / SIZE


def noise(low, high, slope=1.6, seed=0):
    """Tileable noise, 0..1. low/high are the biggest and smallest feature counts across the tile."""
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.normal(size=(SIZE, SIZE)))
    k = np.fft.fftfreq(SIZE) * SIZE
    d = np.hypot(*np.meshgrid(k, k))
    f *= np.where((d >= low) & (d <= high), 1 / np.maximum(d, 1) ** slope, 0)
    n = np.fft.ifft2(f).real
    a, b = np.percentile(n, [1, 99])
    return np.clip((n - a) / (b - a), 0, 1).astype(np.float32)


def step(e0, e1, v):
    t = np.clip((v - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a * (1 - t[..., None]) + b * t[..., None]


def rgb(*c):
    return np.array(c, np.float32) / 255 * np.ones((SIZE, SIZE, 3), np.float32)


def save(name, color, height, rough, strength, metal=0.0):
    """Writes base color, OpenGL normal, and packed occlusion/roughness/metal."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.dstack([-dx, dy, np.ones_like(dx)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    wide = np.tile(height, (3, 3))
    soft = cv2.GaussianBlur(wide, (0, 0), 10)[SIZE:2 * SIZE, SIZE:2 * SIZE]
    ao = np.clip(1 - np.maximum(soft - height, 0) * 1.6, 0.35, 1)
    orm = np.dstack([ao, np.clip(rough, 0.04, 1), np.full_like(ao, metal) if np.isscalar(metal) else metal])
    for kind, img in (("BC", color), ("N", n * 0.5 + 0.5), ("ORM", orm)):
        img8 = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
        ext, args = ".jpg", [cv2.IMWRITE_JPEG_QUALITY, 88 if kind == "N" else 88, cv2.IMWRITE_JPEG_SAMPLING_FACTOR, cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444]
        cv2.imwrite(os.path.join(OUT, f"T_{name}_{kind}{ext}"), cv2.cvtColor(img8, cv2.COLOR_RGB2BGR), args)


def bricks(name="Brick", neutral=False):  # 1 tile = 1.6 m
    rows, cols = 20, 7
    wobble = (noise(4, 40, seed=1) - 0.5) * 0.004
    v = (Y + wobble) * rows
    row = np.floor(v).astype(int) % rows
    u = (X + wobble) * cols + (row % 2) * 0.5
    col = np.floor(u).astype(int) % cols
    fu, fv = u % 1, v % 1
    edge = np.minimum(np.minimum(fu, 1 - fu) * (1.6 / cols), np.minimum(fv, 1 - fv) * (1.6 / rows))  # meters
    chip = noise(20, 200, 1.0, 2)
    face = step(0.004, 0.008 + 0.004 * chip.mean(), edge - 0.003 * chip)
    tone = rng.random((rows, cols))[row, col].astype(np.float32)
    odd = rng.random((rows, cols))[row, col]
    base = mix(rgb(124, 62, 45), rgb(158, 86, 62), tone)
    base = mix(base, rgb(86, 48, 40), (odd > 0.88).astype(np.float32) * 0.8)
    if neutral:  # pale brick that the models tint to any paint or clay color
        base = mix(rgb(196, 192, 186), rgb(226, 222, 216), tone)
        base = mix(base, rgb(182, 177, 170), (odd > 0.93).astype(np.float32) * 0.5)
    base *= (0.80 + 0.4 * noise(8, 400, 0.9, 3))[..., None]
    mortar = rgb(150, 141, 128) * (0.75 + 0.4 * noise(20, 400, 0.8, 4))[..., None]
    color = mix(mortar, base, face)
    soot = step(0.55, 0.95, noise(1, 12, 1.4, 5))
    color = mix(color, color * (0.9 if neutral else 0.8), soot)
    height = face * (0.55 + 0.12 * tone + 0.25 * chip) + (1 - face) * 0.12 * noise(40, 400, 0.6, 6)
    save(name, color, height, 0.86 + 0.1 * chip, 5.0)


def plaster():
    n, fine = noise(2, 60, 1.5, 21), noise(60, 500, 0.7, 22)
    color = rgb(196, 178, 146) * (0.86 + 0.22 * n)[..., None]
    ridge = np.abs(noise(2, 90, 1.3, 23) - 0.5)
    crack = (1 - step(0.0, 0.006, ridge)) * step(0.55, 0.75, noise(1, 6, 1.5, 24))
    streak = step(0.5, 0.95, np.tile(cv2.GaussianBlur(noise(6, 200, 0.6, 25).mean(0, keepdims=True), (1, 1), 0), (SIZE, 1)) * 0.4 + n * 0.6)
    color = mix(color, rgb(112, 98, 80), streak * 0.45)
    color = mix(color, rgb(70, 60, 50), crack * 0.8)
    save("Plaster", color, 0.5 + 0.1 * n + 0.18 * fine - 0.4 * crack, 0.84 + 0.1 * fine, 3.0)


def concrete():  # sidewalk, 1 tile = 3 m = 2 x 2 slabs
    n, fine = noise(2, 80, 1.4, 31), noise(80, 512, 0.4, 32)
    fu, fv = (X * 2) % 1, (Y * 2) % 1
    gap = step(0.004, 0.010, np.minimum(np.minimum(fu, 1 - fu), np.minimum(fv, 1 - fv)))
    slab = rng.random((2, 2))[(Y * 2).astype(int) % 2, (X * 2).astype(int) % 2].astype(np.float32)
    color = rgb(158, 152, 142) * (0.76 + 0.2 * n + 0.1 * fine + 0.1 * slab)[..., None]
    gum = np.zeros((SIZE, SIZE), np.float32)
    for _ in range(46):
        cx, cy, r = rng.random(), rng.random(), rng.uniform(0.003, 0.008)
        dx, dy = np.abs(X - cx), np.abs(Y - cy)
        gum = np.maximum(gum, 1 - step(r * 0.6, r, np.hypot(np.minimum(dx, 1 - dx), np.minimum(dy, 1 - dy))))
    ridge = np.abs(noise(2, 60, 1.4, 33) - 0.5)
    crack = (1 - step(0.0, 0.004, ridge)) * step(0.6, 0.8, noise(1, 5, 1.5, 34))
    stain = step(0.6, 1.0, noise(1, 20, 1.5, 35))
    color = mix(color, color * 0.82, stain)
    color = mix(color, rgb(66, 62, 58), np.maximum(gum * 0.75, crack * 0.8))
    color = mix(rgb(62, 57, 49), color, gap)
    save("Concrete", color, 0.6 * gap + 0.12 * fine + 0.1 * n - 0.3 * crack * gap, 0.82 + 0.12 * fine - 0.2 * gum, 4.0)


def asphalt():  # 1 tile = 3 m
    stones, n = noise(120, 512, 0.2, 41), noise(1, 30, 1.4, 42)
    color = rgb(150, 142, 133) * (0.72 + 0.32 * stones + 0.16 * n)[..., None]
    color = mix(color, rgb(188, 180, 168), step(0.86, 0.98, stones) * 0.5)
    ridge = np.abs(noise(2, 40, 1.4, 43) - 0.5)
    seal = (1 - step(0.004, 0.009, ridge)) * step(0.45, 0.6, noise(1, 5, 1.5, 44))
    oil = step(0.72, 1.0, noise(1, 14, 1.5, 45))
    color = mix(color, color * 0.88, oil)
    color = mix(color, rgb(52, 50, 50), seal * 0.85)
    save("Asphalt", color, 0.35 * stones * (1 - seal) + 0.2 * n, 0.92 - 0.25 * seal - 0.08 * oil, 4.0)


def lino():  # shop floor, 1 tile = 1.2 m = 4 x 4 squares
    n = noise(2, 200, 1.1, 51)
    fu, fv = (X * 4) % 1, (Y * 4) % 1
    gap = step(0.006, 0.014, np.minimum(np.minimum(fu, 1 - fu), np.minimum(fv, 1 - fv)))
    check = ((X * 4).astype(int) + (Y * 4).astype(int)) % 2
    color = mix(rgb(206, 198, 178), rgb(92, 122, 112), check.astype(np.float32))
    color *= (0.84 + 0.2 * n)[..., None]
    scuff = step(0.62, 0.95, noise(2, 60, 1.2, 52))
    color = mix(color, color * 0.72, scuff)
    color = mix(rgb(70, 64, 54), color, gap)
    save("Lino", color, gap * 0.4 + 0.03 * n, 0.34 + 0.35 * scuff + 0.12 * n, 2.0)


def metal():  # neutral painted metal; the models tint it. 1 tile = 1 m
    n, fine = noise(2, 120, 1.3, 61), noise(60, 500, 0.6, 62)
    chips = step(0.985, 0.995, noise(4, 200, 1.05, 63))
    grime = step(0.5, 1.0, noise(1, 16, 1.4, 64))
    color = rgb(214, 212, 208) * (0.9 + 0.12 * n)[..., None]
    color = mix(color, color * 0.72, grime * 0.6)
    color = mix(color, mix(rgb(88, 48, 28), rgb(132, 74, 38), fine), chips)
    save("PaintedMetal", color, 0.5 - 0.25 * chips + 0.05 * fine, 0.42 + 0.2 * grime + 0.35 * chips, 3.0)


def ribs():  # sheet metal for sheds and factories, ribs up and down. 1 tile = 2 m, 8 ribs
    n, fine = noise(2, 60, 1.3, 65), noise(60, 500, 0.6, 66)
    streak = cv2.resize(cv2.resize(noise(3, 200, 0.8, 67), (SIZE, 8), interpolation=cv2.INTER_AREA), (SIZE, SIZE), interpolation=cv2.INTER_LINEAR)
    u = (X * 8) % 1
    rib = step(0.0, 0.07, u) * (1 - step(0.17, 0.24, u))
    low = step(0.55, 0.59, u) * (1 - step(0.63, 0.67, u))
    lap = step(0.0, 0.002, np.minimum(Y, 1 - Y))
    color = rgb(212, 211, 208) * (0.93 + 0.06 * n + 0.08 * (streak - 0.5))[..., None]
    color *= (0.94 + 0.06 * rib)[..., None] * (0.85 + 0.15 * lap)[..., None]
    save("RibMetal", color, 0.4 * rib + 0.12 * low + 0.01 * fine, 0.46 + 0.1 * n, 9.0)


def wood():  # 1 tile = 1 m, 5 planks, grain runs along U
    plank = np.floor(Y * 5).astype(int) % 5
    shift = rng.random(5)[plank].astype(np.float32)
    stretch = cv2.resize(noise(2, 300, 0.9, 71), (SIZE * 1, SIZE))[:, :]
    grain = np.stack([np.roll(np.convolve(np.r_[r, r, r], np.ones(61) / 61, "same")[SIZE:2 * SIZE], int(s * SIZE)) for r, s in zip(stretch, shift[:, 0])])
    grain = (grain - grain.min()) / (grain.max() - grain.min())
    fv = (Y * 5) % 1
    gap = step(0.01, 0.03, np.minimum(fv, 1 - fv))
    color = mix(rgb(92, 60, 36), rgb(168, 120, 78), grain) * (0.82 + 0.3 * shift)[..., None]
    color = mix(rgb(34, 24, 16), color, gap)
    save("Wood", color, gap * 0.5 + 0.22 * grain, 0.6 + 0.2 * grain, 3.0)


def ceiling():  # 1 tile = 1.2 m = 2 x 2 panels
    fu, fv = (X * 2) % 1, (Y * 2) % 1
    d = np.minimum(np.minimum(fu, 1 - fu), np.minimum(fv, 1 - fv))
    bar = 1 - step(0.018, 0.024, d)
    pits = step(0.72, 0.8, noise(80, 400, 0.5, 81))
    color = mix(rgb(214, 208, 192), rgb(150, 144, 130), pits * 0.6)
    color = mix(color, rgb(176, 142, 92), step(0.78, 1.0, noise(1, 8, 1.5, 82)) * 0.5)
    color = mix(color, rgb(226, 224, 218), bar)
    save("Ceiling", color, bar * 0.5 + 0.3 * (1 - pits * 0.5), 0.9 - 0.4 * bar, 3.0)


def stucco():  # neutral, 1 tile = 3 m
    n, fine = noise(2, 60, 1.5, 101), noise(80, 512, 0.4, 102)
    streak = step(0.55, 1.0, noise(1, 14, 1.5, 103))
    color = rgb(222, 219, 212) * (0.86 + 0.14 * n + 0.08 * fine)[..., None]
    save("Stucco", mix(color, color * 0.9, streak), 0.5 + 0.25 * fine, 0.88 + 0.08 * fine, 3.0)


def siding():  # neutral clapboard, 1 tile = 1 m, 8 boards
    v = (Y * 8) % 1
    n = noise(2, 200, 1.2, 111)
    shade = step(0.0, 0.07, 1 - v)
    color = rgb(222, 220, 214) * (0.88 + 0.14 * n)[..., None] * (0.55 + 0.45 * shade)[..., None]
    save("Siding", color, v * 0.6 * shade, 0.6 + 0.15 * n, 5.0)


def shingles():  # neutral, 1 tile = 1.5 m, 10 rows
    v = Y * 10
    row = np.floor(v).astype(int) % 10
    u = X * 8 + (row % 2) * 0.5 + rng.random(10)[row] * 0.2
    col = np.floor(u).astype(int) % 8
    tone = rng.random((10, 8))[row, col].astype(np.float32)
    gap = step(0.02, 0.05, np.minimum(u % 1, 1 - u % 1)) * step(0.0, 0.12, 1 - v % 1)
    n = noise(30, 500, 0.6, 121)
    color = rgb(205, 200, 194) * (0.62 + 0.3 * tone + 0.2 * n)[..., None] * (0.45 + 0.55 * gap)[..., None]
    save("Shingle", color, gap * (0.3 + 0.5 * (v % 1) + 0.1 * tone), 0.88 + 0.1 * n, 4.0)


def grass():  # 1 tile = 4 m
    n, fine = noise(1, 40, 1.3, 131), noise(120, 512, 0.2, 132)
    color = mix(rgb(74, 88, 38), rgb(98, 108, 48), n) * (0.55 + 0.75 * fine)[..., None]
    save("Grass", color, fine, 0.92 + 0 * n, 5.0)


def labels():
    """8 x 4 made-up product labels for boxes, bottles and cans."""
    words = ["DUSTY O'S", "MOONPOP", "GRITTLES", "KELPO", "ZIP!", "BIG LOAF", "SNAPJAX", "OLD MULE", "FIZZWICK", "TUM TUM", "NOODELUX", "CRUNKLE",
             "PEP-UP", "SALT LICK", "BEANO GRANDE", "HUSH", "WAFFLO", "RED MESA", "CHUM & CO", "GOLD RUT", "SUDZO", "TIN SUN", "MR. OAT", "PLONK",
             "YAMMO", "CACTUS CO", "SLICK", "DOUBLE D", "PUDDIN", "HOT ROCK", "LEMONTOP", "NITE OWL"]
    img = np.zeros((SIZE, SIZE, 3), np.uint8)
    w, h = SIZE // 8, SIZE // 4
    for i, word in enumerate(words):
        x, y = (i % 8) * w, (i // 8) * h
        hue = [2, 10, 18, 24, 60, 98, 108, 114][(i * 3 + i // 8) % 8]
        a = cv2.cvtColor(np.uint8([[[hue, 175, 165]]]), cv2.COLOR_HSV2RGB)[0, 0].tolist()
        b = cv2.cvtColor(np.uint8([[[(hue + 14) % 180, 110, 235]]]), cv2.COLOR_HSV2RGB)[0, 0].tolist()
        cv2.rectangle(img, (x, y), (x + w, y + h), a, -1)
        style = i % 4
        c = (x + w // 2, y + int(h * 0.62))
        if style == 0:
            cv2.circle(img, c, 42, b, -1, cv2.LINE_AA)
        elif style == 1:
            cv2.fillPoly(img, [np.array([[x, y + h], [x + w, y + h - 90], [x + w, y + h]])], b, cv2.LINE_AA)
        elif style == 2:
            for k in range(5):
                cv2.rectangle(img, (x, y + 120 + k * 26), (x + w, y + 132 + k * 26), b, -1)
        else:
            cv2.ellipse(img, c, (52, 30), -18, 0, 360, b, -1, cv2.LINE_AA)
        cv2.rectangle(img, (x + 6, y + 34), (x + w - 6, y + 88), (245, 240, 225), -1)
        scale = min(0.95, (w - 24) / cv2.getTextSize(word, cv2.FONT_HERSHEY_DUPLEX, 1, 2)[0][0])
        tw, th = cv2.getTextSize(word, cv2.FONT_HERSHEY_DUPLEX, scale, 2)[0]
        cv2.putText(img, word, (x + (w - tw) // 2, y + 61 + th // 2), cv2.FONT_HERSHEY_DUPLEX, scale, (30, 26, 30), 2, cv2.LINE_AA)
    color = img.astype(np.float32) / 255 * (0.9 + 0.12 * noise(4, 200, 1.1, 91))[..., None]
    save("Labels", color, np.full((SIZE, SIZE), 0.5, np.float32), np.full((SIZE, SIZE), 0.42, np.float32), 1.0)


def leaves():
    """Leaf clusters with see-through gaps: broadleaf and needles."""
    for name, needles in (("LeafBroad", False), ("LeafNeedle", True)):
        s = 512
        img = np.zeros((s, s, 4), np.uint8)
        img[:, :, :3] = (40, 62, 30) if not needles else (34, 52, 40)
        r = np.random.default_rng(141 + needles)
        if needles:
            for k in range(26):  # twigs hanging off a center branch
                x = int(s * (0.06 + 0.88 * k / 25))
                for side in (-1, 1):
                    reach = s * (0.46 - 0.30 * k / 25) * r.uniform(0.8, 1)
                    for q in range(26):
                        t = q / 26
                        p = (x + int(reach * 0.55 * t), int(s / 2 + side * reach * t))
                        a = r.uniform(-0.9, 0.9) + side * 1.1
                        e = (int(p[0] + 26 * math.cos(a)), int(p[1] + 26 * math.sin(a)))
                        g = r.uniform(0.6, 1.25)
                        cv2.line(img, p, e, (int(58 * g), int(88 * g), int(62 * g), 255), 2)
            cv2.line(img, (0, s // 2), (s - 30, s // 2), (70, 52, 38, 255), 7)
        else:
            for _ in range(330):
                a, d = r.uniform(0, 6.28), s * 0.44 * math.sqrt(r.random())
                c = (int(s / 2 + d * math.cos(a)), int(s / 2 + d * math.sin(a)))
                g = r.uniform(0.62, 1.3)
                size = r.uniform(13, 24)
                cv2.ellipse(img, c, (int(size), int(size * 0.55)), r.uniform(0, 360), 0, 360, (int(80 * g), int(112 * g), int(44 * g), 255), -1)
                b = r.uniform(0, 6.28)
                cv2.line(img, c, (int(c[0] + size * 0.7 * math.cos(b)), int(c[1] + size * 0.7 * math.sin(b))), (int(100 * g), int(132 * g), int(62 * g), 255), 1)
        cv2.imwrite(os.path.join(OUT, f"T_{name}.png"), cv2.cvtColor(img, cv2.COLOR_RGBA2BGRA))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    bricks()
    bricks("BrickPale", True)
    for make in (stucco, siding, shingles, grass, plaster, concrete, asphalt, lino, metal, ribs, wood, ceiling, labels, leaves):
        make()
        print("made", make.__name__)
