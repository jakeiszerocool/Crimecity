# Crimecity art

The city is modeled on Antigo, Wisconsin, on a summer evening. 5th Avenue from Edison to Superior is built by hand; the rest of town is generated from map data. The map runs from Forrest Avenue north to the farm store on US 45, and from Western Avenue east to Eastview Drive.

| Main street | Neighborhood |
| --- | --- |
| ![Main street](Previews/main_street.jpg) | ![Neighborhood](Previews/neighborhood.jpg) |
| ![Courthouse](Previews/courthouse.jpg) | ![From above](Previews/from_above.jpg) |
| ![Farm store](Previews/farm_store.jpg) | ![US 45 and Highway 64](Previews/highway_45.jpg) |

These are Blender renders. The game will look different until its lighting is tuned.

## What's real and what isn't

| Part | Real | Made up |
| --- | --- | --- |
| 5th Avenue, two blocks | Building order, sizes, rough shapes and colors | Business names, signs, mural, interiors |
| Roads, water, parks | Traced from OpenStreetMap | Sidewalks, curbs, exact widths |
| Larger buildings | Mapped outlines | Height, walls, windows, roofs |
| Courthouse, museum, water tower | Position and general look | Details |
| Big stores on US 45 and Highway 64 | Mapped outlines and parking lots | Fronts, names, colors |
| Houses, trees, cars, poles | Some house positions | Everything else. No house copies a real home |

Residential blocks use eight invented house plans with four deterministic facade-detail variants each. Mapped footprints guide placement and scale; the house designs are original combinations of siding, roof, trim, windows, porches, and chimneys.

The brick lodge at 737 5th Avenue is included even though the real one came down in 2026.

## Licenses

- The models, textures and scripts were made from scratch for this project and are MIT.
- The map data is **(c) OpenStreetMap contributors**, under the [Open Database License](https://www.openstreetmap.org/copyright). That covers `Source/antigo_map.json` and the positions taken from it in `CityKitLayout.inl` and `CityKitSolid.inl`. Keep the credit in the game, and share changes to the map data under the same license.
- Street-level photos were only looked at for reference. Nothing was traced or copied from them.

## Put it in the game

1. Open the project in Unreal and choose **Tools > Execute Python Script**.
2. Pick `Content/Python/import_city_kit.py`.
3. Press Play. The kit replaces the plain cubes, which stay as invisible collision.

If the script fails, make a folder called `CityKit` in the Content Browser and drag `Export/CityKit.glb` into it. This import has not been tried in Unreal yet.

## Change it

You need Python 3.13. Units are meters: x is east, y is north, and 0,0 is the corner store on 5th Avenue.

```
pip install bpy==5.3.1 numpy opencv-python-headless shapely
python Art/Source/make_textures.py
python Art/Source/build_kit.py main_street
python Art/Source/check_art.py
```

| File | Makes |
| --- | --- |
| `make_textures.py` | Every texture |
| `antigo.py` | The two hand-built blocks of 5th Avenue |
| `antigo_town.py` | The rest of town |
| `build_kit.py` | The store and props, then the export and previews. Its `VIEWS` list has the camera names |
| `check_art.py` | Texture completeness, house prototype exports, and GLB UV/material mapping |

`build_kit.py` also rewrites `CityKitLayout.inl` (where each piece goes) and `CityKitSolid.inl` (collision for downtown). Only the corner store's own walls and shelves are still typed by hand, in `TownProps.cpp`. Prefer modeling by hand? Add your own `.blend` or `.glb`: it doesn't have to be a script.

## Wanted next

- People: bodies, clothes and animation (the NPCs are still cylinders)
- A drivable car, and better parked ones
- The motel, sales center and home plot
- Schools, churches and the hospital by hand: they're plain blocks now
- Insides for more 5th Avenue buildings
- Dirt decals, litter, night lighting
