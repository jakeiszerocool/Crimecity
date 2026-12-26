"""Draws the in-game town map from the same traced streets and surveyed buildings the town is built from.

Writes Content/UI/TownMap.png and a small copy for when the map is zoomed out. Run it again when antigo_map.json or
antigo_survey.json change. Needs only Pillow. STownMap.cpp repeats EDGES, so change both together.
"""
import json
import pathlib

from PIL import Image, ImageDraw

HERE = pathlib.Path(__file__).parent
OUT = HERE.parents[1] / "Content" / "UI"
EDGES = (-2099.0, -1829.0, 1872.0, 3263.0)  # meters: west, south, east, north
STEP = 1.6  # meters in one pixel
FINE = 2  # drawn this much bigger, then shrunk, for smooth lines
GROUND, TREES, WATER, FIELD, PARK = "#1b2922", "#22342b", "#2a5263", "#202f27", "#2b4a38"
LOT, HOUSE, SHOP, ROAD, MAIN = "#26352e", "#3f5349", "#5b7267", "#8fa399", "#e4e8dc"
LAND = {"farm": FIELD, "forest": TREES, "water": WATER, "pitch": PARK, "yard": LOT, "lot": LOT, "shop": LOT, "works": LOT}


def main():
    city = json.loads((HERE / "antigo_map.json").read_text())
    survey = json.loads((HERE / "antigo_survey.json").read_text())
    west, south, east, north = EDGES
    scale = FINE / STEP
    spot = lambda p: ((p[0] - west) * scale, (north - p[1]) * scale)
    size = [round((east - west) / STEP), round((north - south) / STEP)]
    image = Image.new("RGB", (size[0] * FINE, size[1] * FINE), GROUND)
    draw = ImageDraw.Draw(image)

    def area(points, color):
        if len(points) > 2:
            draw.polygon([spot(p) for p in points], fill=color)

    for x, y, _, crown, _ in survey["trees"]:
        (u, v), r = spot((x, y)), crown * scale
        draw.ellipse((u - r, v - r, u + r, v + r), fill=TREES)
    for piece in sorted(city["land"], key=lambda piece: ("farm", "forest").count(piece["k"]), reverse=True):
        if piece["k"] in LAND and piece["k"] != "forest":
            area(piece["p"], LAND[piece["k"]])
            for hole in piece.get("h", []):
                area(hole, GROUND)
    for kind, points, *_ in survey["paved"]:
        if kind == "lot":
            area(points, LOT)
    for building in survey["buildings"]:
        points = building[0]
        size_m2 = abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1]))) / 2
        area(points, SHOP if size_m2 > 350 else HOUSE)
    # Side streets first, so the highways lie on top.
    for road in sorted(city["roads"], key=lambda road: (road["k"] != "road", road["w"])):
        big = road["k"] != "road"
        wide = max(road["w"] * (1.25 if big else 1.0), 5.0) * scale
        line = [spot(p) for p in road["p"]]
        color = MAIN if big else ROAD if road["w"] >= 7 else "#5f7268"
        draw.line(line, fill=color, width=round(wide), joint="curve")
        for u, v in line:
            draw.ellipse((u - wide / 2, v - wide / 2, u + wide / 2, v + wide / 2), fill=color)

    OUT.mkdir(parents=True, exist_ok=True)
    for name, shrink in (("TownMap", 1), ("TownMapSmall", 3)):
        small = image.resize((size[0] // shrink, size[1] // shrink), Image.LANCZOS)
        small.quantize(128, dither=Image.Dither.NONE).convert("RGB").save(OUT / f"{name}.png", optimize=True)
        print(name, small.size, (OUT / f"{name}.png").stat().st_size // 1024, "KB")


if __name__ == "__main__":
    main()
