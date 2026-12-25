# Crimecity art

The city is modeled on Antigo, Wisconsin, on a summer evening. 5th Avenue from Edison to Superior and the main public buildings are built by hand; the rest of town is generated from map data. The map runs from Forrest Avenue north to the farm store on US 45, and from Western Avenue east to Eastview Drive.

| Main street | Neighborhood |
| --- | --- |
| ![Main street](Previews/main_street.jpg) | ![Neighborhood](Previews/neighborhood.jpg) |
| ![Courthouse](Previews/courthouse.jpg) | ![From above](Previews/from_above.jpg) |
| ![Farm store](Previews/farm_store.jpg) | ![US 45 and Highway 64](Previews/highway_45.jpg) |
| ![Gas station](Previews/gas_station.jpg) | ![Lake](Previews/lake.jpg) |
| ![Hospital](Previews/hospital.jpg) | ![High school](Previews/high_school.jpg) |
| ![Stone church](Previews/stone_church.jpg) | ![Wood church](Previews/wood_church.jpg) |
| ![Middle school](Previews/middle_school.jpg) | ![Stadium](Previews/stadium.jpg) |
| ![Library](Previews/library.jpg) | ![Post office](Previews/post_office.jpg) |
| ![Glove works](Previews/glove_works.jpg) | ![Feed mill](Previews/feed_mill.jpg) |
| ![Motel](Previews/motel.jpg) | ![Lake park](Previews/lake_park.jpg) |
| ![Value Barn](Previews/value_barn.jpg) | ![Lake Country Plaza](Previews/plaza.jpg) |
| ![The Outfitter](Previews/outfitter.jpg) | ![Crossroads](Previews/crossroads.jpg) |
| ![Truck terminal](Previews/truck_terminal.jpg) | ![Row of shops](Previews/shop_row.jpg) |

These are Blender renders. The game will look different until its lighting is tuned.

## What's real and what isn't

| Part | Real | Made up |
| --- | --- | --- |
| 5th Avenue, two blocks | Building order, sizes, rough shapes and colors | Business names, signs, mural, interiors |
| Roads, water, parks | Traced from OpenStreetMap | Sidewalks, curbs, exact widths, and which corners have traffic lights or stop signs |
| Larger buildings | Mapped outlines | Height, walls, windows, roofs |
| Courthouse, museum, water tower | Position and general look | Details |
| Hospital, schools, churches, library, post office, fairgrounds | Position, footprint and rough layout. Two churches also follow the style in public historical records | Fronts, colors, windows, heights, every name |
| The 11 biggest factories and warehouses | Mapped outlines | What they make, names, fronts, stacks, tanks, trucks |
| Stadium, ball fields, courts and picnic shelters | Position | Layout, stands, team name, playgrounds, piers, gazebo |
| Motel, care home | Mapped outline or position | Everything else, including which building is the motel |
| Big stores on US 45 and Highway 64 | Mapped outlines and parking lots | Fronts, names, colors |
| Houses, trees, cars, poles | Some house positions | Everything else. No house copies a real home |

The brick lodge at 737 5th Avenue is included even though the real one came down in 2026.

## Licenses

- The models and scripts were made from scratch for this project and are MIT.
- Most surfaces and all leaves come from **public-domain (CC0) scans** by [ambientCG](https://ambientcg.com) and [Poly Haven](https://polyhaven.com). `Source/scan_textures.py` lists each one. No credit is required, but they earned it.
- The map data is **(c) OpenStreetMap contributors**, under the [Open Database License](https://www.openstreetmap.org/copyright). That covers `Source/antigo_map.json` and the positions taken from it in `CityKitLayout.inl` and `CityKitSolid.inl`. Keep the credit in the game, and share changes to the map data under the same license.
- Street View was only looked at, to see which materials and roadside things the real town has. No picture, texture or measurement comes from it. Please keep it that way: Google's terms don't allow copying from it.

## Put it in the game

1. Open the project in Unreal and choose **Tools > Execute Python Script**.
2. Pick `Content/Python/import_city_kit.py`.
3. Press Play. The kit replaces the plain cubes, which stay as invisible collision.

If the script fails, make a folder called `CityKit` in the Content Browser and drag every `CityKit` file from `Export` into it. The town is split over four files because GitHub refuses any file over 100 MB. This import has not been tried in Unreal yet.

## Change it

You need Python 3.13. Units are meters: x is east, y is north, and 0,0 is the corner store on 5th Avenue.

```
pip install bpy==5.3.1 numpy opencv-python-headless shapely mapbox_earcut
python Art/Source/make_textures.py
python Art/Source/scan_textures.py
python Art/Source/build_kit.py main_street
```

| File | Makes |
| --- | --- |
| `make_textures.py` | The hand-made textures: shop floor, product labels, plaster, wood |
| `scan_textures.py` | The real-world surfaces: brick, siding, shingles, asphalt, concrete, grass, gravel, bark, leaves |
| `antigo.py` | The two hand-built blocks of 5th Avenue |
| `antigo_civic.py` | The hospital, schools, churches, library, post office, fairgrounds and playing fields |
| `antigo_works.py` | The biggest factories, mills and warehouses, and the trucks at their docks |
| `antigo_parks.py` | The motel, the care home, and the parks: shelters, playgrounds, courts, piers |
| `antigo_stores.py` | Six of the biggest stores, and the bowling alley |
| `antigo_streets.py` | Traffic lights, stop signs, crosswalks, manholes and road patches |
| `antigo_town.py` | The rest of town, including the lists of made-up shop names |
| `build_kit.py` | The store and props, then the export and previews. Its `VIEWS` list has the camera names |

`build_kit.py` also rewrites `CityKitLayout.inl` (where each piece goes) and `CityKitSolid.inl` (collision for downtown). Only the corner store's own walls and shelves are still typed by hand, in `TownProps.cpp`. On Linux, install the `fonts-liberation-sans-narrow` package first, or every sign comes out in the wrong font. The export is split by `kit_file()`: ground, ordinary buildings, landmarks, and everything else. The build stops if a file gets too big for GitHub. A mesh whose name starts with `SM_Blocks` collides with its real shape in the game. Prefer modeling by hand? Add your own `.blend` or `.glb`: it doesn't have to be a script.

## Wanted next

- People: bodies, clothes and animation (the NPCs are still cylinders)
- A drivable car
- The sales center, the home plot, and rooms inside the motel
- Insides for more 5th Avenue buildings
- Dirt decals, litter, night lighting
