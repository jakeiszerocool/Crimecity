"""Makes T_Grime_Masks.png, the tiling masks that the weathering material in Unreal uses to dirty the town.

  python Art/Source/make_grime.py

Needs only numpy. Every channel tiles, so the material can lay it over any wall at any size:
  R  blotches of dirt, a few across the tile
  G  water streaks and drips that run down from the top of the tile, for walls only
  B  fine speckle and grit
  A  clumps, for moss, rust and where the streaks gather
"""
import os
import struct
import zlib

import numpy as np

SIZE = 1024
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures", "T_Grime_Masks.png")
K = np.fft.fftfreq(SIZE) * SIZE
KX, KY = np.meshgrid(K, K)


def filtered(seed, low, high, slope, stretch=1.0):
    """Tileable noise, 0..1. stretch > 1 makes features that many times taller than wide."""
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.normal(size=(SIZE, SIZE)))
    d = np.hypot(KX, KY * stretch)
    f *= np.where((d >= low) & (d <= high), 1 / np.maximum(d, 1) ** slope, 0)
    n = np.fft.ifft2(f).real
    a, b = np.percentile(n, [1, 99])
    return np.clip((n - a) / (b - a), 0, 1)


def blur(img, sx, sy):
    """Gaussian blur that wraps around the edges, so the tile still tiles."""
    g = np.exp(-2 * (np.pi ** 2) * ((KX / SIZE * sx) ** 2 + (KY / SIZE * sy) ** 2))
    return np.fft.ifft2(np.fft.fft2(img) * g).real


def smooth(e0, e1, v):
    t = np.clip((v - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def drips(seed, count):
    """Thin runs of dirty water, strongest where they start and fading as they run down."""
    r = np.random.default_rng(seed)
    img = np.zeros((SIZE, SIZE))
    wobble = filtered(seed + 1, 1, 6, 1.5) - 0.5
    rows = np.arange(SIZE)
    for _ in range(count):
        x, top = r.uniform(0, SIZE), r.uniform(0, SIZE)
        length = r.uniform(0.15, 0.75) * SIZE
        width = r.uniform(3.0, 14.0)
        strength = r.uniform(0.35, 1.0)
        down = (rows - top) % SIZE  # how far below the start, wrapping
        fade = np.clip(1 - down / length, 0, 1) ** 1.6
        fade *= smooth(0, 12, down)  # soft start
        centre = (x + wobble[rows, int(x) % SIZE] * 10) % SIZE
        cols = np.arange(SIZE)
        gap = np.abs(cols[None, :] - centre[:, None])
        gap = np.minimum(gap, SIZE - gap)
        img += strength * fade[:, None] * np.exp(-(gap / width) ** 2)
    return np.clip(img, 0, 1)


def make():
    patches = filtered(1, 1, 40, 1.9)
    patches = smooth(0.25, 0.85, patches * 0.8 + filtered(2, 20, 160, 1.0) * 0.2)

    sheets = filtered(3, 1, 220, 1.3, stretch=9.0)  # long soft vertical sheets of staining
    runs = drips(4, 70)
    streaks = np.clip(smooth(0.4, 0.95, sheets) * 0.6 + runs * 0.7, 0, 1)
    streaks = blur(streaks, 1.2, 2.5)

    grit = filtered(5, 80, 512, 0.6)
    spots = (np.random.default_rng(6).random((SIZE, SIZE)) > 0.9965).astype(float)
    spots = np.clip(blur(spots, 2.0, 2.0) * 12, 0, 1)
    speckle = np.clip(smooth(0.35, 0.95, grit) * 0.75 + spots * 0.6, 0, 1)

    clumps = filtered(7, 3, 90, 1.35)
    clumps = smooth(0.2, 0.9, clumps * 0.85 + grit * 0.15)

    return np.dstack([patches, np.clip(streaks, 0, 1), speckle, clumps])


def write_png(path, rgba):
    """8-bit RGBA PNG with nothing but the standard library."""
    data = (np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8)
    h, w, _ = data.shape
    raw = b"".join(b"\x00" + data[y].tobytes() for y in range(h))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


if __name__ == "__main__":
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    write_png(OUT, make())
    print("made", os.path.relpath(OUT))
