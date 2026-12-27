# Crimecity art

The city is modeled on Antigo, Wisconsin, on a summer evening. 5th Avenue from Edison to Superior and the main public buildings are built by hand. Every other house, building, tree, driveway and parking lot stands where public aerial surveys saw it. The map runs from Forrest Avenue north to the farm store on US 45, and from Western Avenue east to Eastview Drive.

| Main street | Neighborhood |
| --- | --- |
| ![Real blocks](Previews/real_blocks.jpg) | ![Side street](Previews/side_street.jpg) |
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
| ![Home improvement store](Previews/value_barn.jpg) | ![Shopping plaza](Previews/plaza.jpg) |
| ![Outdoor store](Previews/outfitter.jpg) | ![Crossroads](Previews/crossroads.jpg) |
| ![Truck terminal](Previews/truck_terminal.jpg) | ![Row of shops](Previews/shop_row.jpg) |
| ![Fire station](Previews/fire_station.jpg) | ![Police station](Previews/police_station.jpg) |
| ![College](Previews/college.jpg) | ![Dairy farm](Previews/dairy_farm.jpg) |
| ![Milking parlor](Previews/milking_parlor.jpg) | ![Cattle yard](Previews/cattle_yard.jpg) |
| ![Potato farm](Previews/potato_farm.jpg) | ![Saw shed](Previews/saw_shed.jpg) |

These are Blender renders. The game will look different until its lighting is tuned.

## What's real and what isn't

| Part | Real | Made up |
| --- | --- | --- |
| 5th Avenue, two blocks | Building order, sizes, rough shapes and colors | Mural, and everything inside the 21 shops you can walk into |
| County jail and state prison | Nothing | Everything |
| Fire station, police station, technical college | Position, outline and roof heights. The fire station's doors face its real apron | Fronts, colors, windows, rooms |
| Dairy, cattle and potato farms, saw shed | The open fields and the yard they stand in | Everything on them |
| Streets, water, parks | Position from OpenStreetMap; street widths, alleys and most sidewalks measured on the aerial photo | Curbs, sidewalks where trees hide them, and which corners have traffic lights or stop signs |
| Lots, driveways | Lots and driveways: position, shape, and whether they are asphalt, concrete or gravel | Stall lines, patches |
| About 6,600 houses, garages, shops and other buildings | Outline, height, roof shape and roof color. About 160 newer or tree-covered ones have only a real outline | Siding, windows, doors, porches' posts, chimneys |
| About 79,000 trees | Position, height, crown width, evergreen or not | Species |
| Two cemeteries | About 2,400 headstones, each where the photo shows one | The kind of stone. They are blank |
| Farmland and woods for 5 miles around | The aerial photo, laid on flat ground, with raised woods | Tree tops are flat blocks: this is only for looking at from town |
| Backyard pools | Position and size | Type |
| Businesses | About 210 have their kind (diner, garage, bar...), 44 of them also their main colors | Fronts |
| Courthouse, museum, water tower | Position and general look | Details |
| Hospital, schools, churches, library, post office, fairgrounds | Position, footprint and rough layout. Two churches also follow the style in public historical records | Fronts, colors, windows, heights |
| The 11 biggest factories and warehouses | Mapped outlines | What they make, fronts, stacks, tanks, trucks |
| Stadium, ball fields, courts and picnic shelters | Position | Layout, stands, playgrounds, piers, gazebo |
| Motel, care home | Mapped outline or position | Everything else, including which building is the motel |
| Big stores on US 45 and Highway 64 | Mapped outlines, parking lots, main colors on four of them | Fronts |
| Cars, poles, bushes, mailboxes | None | Everything |

**Signs are blank on purpose.** No real or made-up business name is shown until the project decides on the text. `WORDS` in `build_kit.py` lists the few words that are still drawn, such as STOP.

The brick lodge at 737 5th Avenue is included even though the real one came down in 2026.

## Licenses

- The models and scripts were made from scratch for this project and are MIT.
- Most surfaces and all leaves come from **public-domain (CC0) scans** by [ambientCG](https://ambientcg.com) and [Poly Haven](https://polyhaven.com). `Source/scan_textures.py` lists each one. No credit is required, but they earned it.
- The map data is **(c) OpenStreetMap contributors**, under the [Open Database License](https://www.openstreetmap.org/copyright). That covers `Source/antigo_map.json`, the map pictures in `Content/UI` and the positions taken from it in `CityKitLayout.inl`, `CityKitHouses.inl` and `CityKitSolid.inl`. Keep the credit in the game, and share changes to the map data under the same license.
- `Source/antigo_survey.json` was measured by `survey.py`. Heights, roofs and trees come from the **USGS 3D Elevation Program** laser survey of 2017, and colors from **USDA NAIP** aerial photos. Both are public domain. The building outlines are from **Overture Maps**: (c) OpenStreetMap contributors and Microsoft, under the same Open Database License.
- `Source/antigo_shops.json` holds kinds and positions of businesses from Overture Maps places (CDLA Permissive 2.0 and Apache 2.0), without their names.
- The fonts are **Big Shoulders** and **Libre Franklin**, both under the SIL Open Font License, and the icons are **Phosphor**, under the MIT License. The texts are in `Content/UI/Fonts/LICENSE.txt`.
- Street View was only looked at, to see which materials and roadside things the real town has. No picture, texture or measurement comes from it. Please keep it that way: Google's terms don't allow copying from it.

## Put it in the game

1. Open the project in Unreal and choose **Tools > Execute Python Script**.
2. Pick `Content/Python/import_city_kit.py`.
3. Restart Unreal and press Play. The first start after an import takes longer, because Unreal builds the walls and ground exactly as people bump into them. The kit replaces the plain cubes, which stay as invisible collision. If the log says scenery casts shadows without Nanite, import again and restart. Ten seconds into Play the log also lists everything in town that could cast a shadow without Nanite, in view or not. To see which model a numbered batch in one of Unreal's warnings is, type `Log LogCrimeTown Verbose` before you press Play. Run the import from the menu, not with `-nullrhi`: on the PC some materials failed that way.

If the script fails, make a folder called `CityKit` in the Content Browser and drag every `CityKit` file from `Export` into it. The town is split over six files because GitHub refuses any file over 100 MB.

## Dirt and wear

The import also runs `Content/Python/weather_city_kit.py`, which dirties the walls and roofs in Unreal: blotches that break up the repeating textures, dirt in mortar lines and siding laps, water stains running down the walls, mud and road salt along the bottom, moss on roofs and shady north walls, and rust on sheet metal. It works from where each surface is in the town and which way it faces, so no two walls look the same and nothing in `Export` has to be rebuilt.

![Before and after: a sided house, and brick on 5th Avenue](Previews/weathering.jpg)

Clean on the left, weathered on the right, photographed by the Unreal check. It draws without a graphics card and with the heavy lighting off, so the light is flatter than in the game.

- **The whole town:** open `/Game/CityKit/Weathering/MPC_CityWeathering` and change `Overall` (0 is clean, 2 is neglected), `Splash`, `Streaks`, `Moss`, `Rust` and the rest. Changes show at once, also during Play, and a later import keeps them.
- **One kind of wall or roof:** open its material in `/Game/CityKit` (it is now a child of `M_CityWeathered`) and change `Amount`, `SplashAmount`, `StreakAmount`, `MossAmount` or `RustAmount`.
- **Which materials get dirty:** `RULES` and `CLEAN` at the top of `weather_city_kit.py`. Run it again after changing them. Shop rooms, the jail, glass, lamps, plants, cars and the ground stay clean.
- **Clean again:** set `Overall` to 0.

`Source/make_grime.py` makes the masks it uses, `Source/textures/T_Grime_Masks.png`.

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
| `make_grime.py` | The masks that dirty the town in Unreal: blotches, water streaks, grit and clumps |
| `scan_textures.py` | The real-world surfaces: brick, siding, shingles, asphalt, concrete, grass, gravel, bark, leaves |
| `antigo.py` | The two hand-built blocks of 5th Avenue |
| `antigo_civic.py` | The hospital, schools, churches, library, post office, fairgrounds and playing fields |
| `antigo_works.py` | The biggest factories, mills and warehouses, and the trucks at their docks |
| `antigo_parks.py` | The motel, the care home, and the parks: shelters, playgrounds, courts, piers |
| `antigo_stores.py` | Six of the biggest stores, and the bowling alley |
| `antigo_streets.py` | Traffic lights, stop signs, crosswalks, manholes and road patches |
| `survey.py` | Measures the real town into `antigo_survey.json`. Only needed to measure again |
| `antigo_homes.py` | Houses, garages, sheds and small shops, from the survey |
| `antigo_town.py` | Ground, flat-roofed buildings, trees, poles, signs and the rest of town |
| `make_map.py` | The in-game town map in `Content/UI`. Run it after changing the map or survey data |
| `bench.py`, `bench_sets.py` | The close-up scenes the mini-games are played in: 41 sets of props. Writes `CityKitBench.glb` and `BenchStages.inl`, which says where each piece goes, how it moves and where the camera stands. Name a scene after it to render only that one |
| `things.py` | The pictures of everything you can carry, in `Content/UI/Things`, numbered like `Things()` in `TownLoot.cpp`. Run it after adding a thing |
| `antigo_shops.py` | The rooms and furniture inside the shops on 5th Avenue. `ROOMS` lists which are open |
| `walk_paths.py` | Where people can walk: from the sidewalk to every counter, seat and nearby front door. Run it last, without Blender |
| `antigo_jail.py` | The county jail and the state prison |
| `antigo_jobs.py` | Fire station, police station, college, three farms, the saw shed, and the vehicles, cows and cut-tree pieces that go with them. Prints the spots where people work |
| `antigo_halls.py` | The rooms inside the hospital and the courthouse. Prints the spots where people work there |
| `build_kit.py` | The store and props, then the export and previews. Its `VIEWS` list has the camera names |

`build_kit.py` also rewrites `CityKitLayout.inl` (where each piece goes), `CityKitHouses.inl` (the houses people live in, and their front doors) and `CityKitSolid.inl` (collision for downtown). Only the corner store's own walls and shelves are still typed by hand, in `TownProps.cpp`. On Linux, install the `fonts-liberation-sans-narrow` package first, or every sign comes out in the wrong font. The export is split by `kit_file()`: ground, houses (west and east), other buildings, landmarks, and everything else. The build stops if a file gets too big for GitHub. Glass comes out as a mesh of its own (`SM_...Glass`), because one window would keep a whole building out of Nanite. A mesh whose name starts with `SM_Blocks` or `SM_House` collides with its real shape in the game, and so do `SM_Shop` and `SM_Jail`. Materials whose name starts with `M_Night` are dark by day and lit after dark by `TownSky.cpp`. Prefer modeling by hand? Add your own `.blend` or `.glb`: it doesn't have to be a script.

## Wanted next

- People: bodies, clothes and animation (the NPCs are still cylinders)
- A drivable car
- The sales center, the home plot, and rooms inside the motel
- Insides for the other 5th Avenue buildings and for public buildings
- Litter, and stains on the ground (the walls and roofs already weather)
