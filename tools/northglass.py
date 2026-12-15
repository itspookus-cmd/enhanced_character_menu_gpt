"""Builds the mod's copy of the Northglass icon pack.

Usage: python3 -I northglass.py <unzipped Northglass folder> <output icons folder> <size>

- New illustrations: the pack's transparent artwork (Transparent/), one file per distinct picture.
- Weapons from the earlier supplied pack: their flat tier-coloured background is taken out, so the mod's rarity
  colour can sit behind them as the frame design asks. Antialiased edges are un-mixed from the old background.
- Every picture is scaled to <size> square, keeping its transparency (scaled premultiplied, so edges don't darken).
- index.csv lists names and pictures. Rarity rules live separately in rarity.csv.
"""
import csv
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

SRC, OUT, SIZE = sys.argv[1], sys.argv[2], int(sys.argv[3])

BG_CORE = 6  # a pixel this close to the background colour (max channel difference) can be background
MIN_REGION = 40  # background-coloured regions smaller than this many pixels belong to the weapon
EDGE_BAND = 2  # pixels next to the background whose transparency is worked out from their colour


def unbake(path):
    """The weapon without its flat background, as RGBA."""
    rgb = np.asarray(Image.open(path).convert("RGB")).astype(np.float32)
    h, w, _ = rgb.shape
    corners = np.array([rgb[0, 0], rgb[0, w - 1], rgb[h - 1, 0], rgb[h - 1, w - 1]])
    bg = np.median(corners, axis=0)
    dist = np.abs(rgb - bg).max(axis=2)

    # background: background-coloured regions big enough not to be part of the weapon. this also clears the gap
    # between a bow and its string, which doesn't touch the border
    near = dist <= BG_CORE
    labels, n = ndimage.label(near)
    sizes = ndimage.sum(near, labels, index=np.arange(1, n + 1))
    keep = np.zeros(n + 1, dtype=bool)
    keep[1:] = sizes >= MIN_REGION
    background = keep[labels]

    alpha = np.where(background, 0.0, 1.0).astype(np.float32)

    # the weapon's edge: mixes of the weapon and the old background. how far a pixel's colour is from the background,
    # against the nearest solid weapon colour's distance, says how much of it is weapon
    band = ndimage.binary_dilation(background, iterations=EDGE_BAND) & ~background
    solid = ~background & ~band
    ref = ndimage.maximum_filter(np.where(solid, dist, 0.0), size=2 * EDGE_BAND + 3)
    ref = np.maximum(ref, 24.0)
    edge_alpha = np.clip((dist - BG_CORE * 0.5) / ref, 0.0, 1.0)
    alpha = np.where(band, edge_alpha, alpha)

    # un-mix the background out of the edge pixels: colour = bg + (pixel - bg) / alpha
    a = np.maximum(alpha, 1e-3)[..., None]
    fg = np.where(band[..., None], bg + (rgb - bg) / a, rgb)
    fg = np.clip(fg, 0, 255)

    out = np.dstack([fg, alpha * 255.0]).round().astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def scaled(img):
    img = img.convert("RGBA")
    if img.size == (SIZE, SIZE):
        return img
    return img.convert("RGBa").resize((SIZE, SIZE), Image.LANCZOS).convert("RGBA")


def main():
    with open(os.path.join(SRC, "catalog.csv"), encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))

    by_image = {}  # image_id -> output path, relative to OUT's parent (the mod's folder)
    index = []
    for row in rows:
        # one file per distinct picture: new illustrations by their transparent source (the same art can have tiles in
        # two tier colours), supplied weapons by their tile
        image = row["source_ref"] if row["source"] == "New illustration" else row["image_id"]
        if image not in by_image:
            if row["source"] == "New illustration":
                art = Image.open(os.path.join(SRC, row["source_ref"]))
                stem = os.path.splitext(os.path.basename(row["source_ref"]))[0]
            else:
                art = unbake(os.path.join(SRC, row["file"]))
                stem = os.path.splitext(os.path.basename(row["file"]))[0]
            folder = os.path.join(row["category"], row["type"])
            rel = os.path.join(folder, stem + ".png")
            # two pictures can't share a file name
            n = 2
            while any(v == rel for v in by_image.values()):
                rel = os.path.join(folder, f"{stem}_{n}.png")
                n += 1
            os.makedirs(os.path.join(OUT, folder), exist_ok=True)
            scaled(art).save(os.path.join(OUT, rel), optimize=True)
            by_image[image] = rel
        index.append((row["name"], by_image[image].replace(os.sep, "/"), row["category"], row["type"]))

    with open(os.path.join(OUT, "index.csv"), "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["name", "file", "category", "type"])
        for line in sorted(index, key=lambda r: r[0].lower()):
            w.writerow(line)
    print(f"{len(by_image)} pictures for {len(index)} names in {OUT}")


if __name__ == "__main__":
    main()
