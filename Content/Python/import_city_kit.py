"""Imports every Art/Export/CityKit*.glb into /Game/CityKit. In Unreal: Tools > Execute Python Script, then pick this file."""
import glob
import json
import os
import struct

import unreal

FOLDER = os.path.abspath(os.path.join(unreal.Paths.project_dir(), "Art", "Export"))
SOURCES = sorted(glob.glob(os.path.join(FOLDER, "CityKit*.glb")))
TARGET = "/Game/CityKit"

tasks = []
for source in SOURCES:  # the town is split over several files because GitHub limits file size
    task = unreal.AssetImportTask()
    task.filename = source
    task.destination_path = TARGET
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

# Walk on the real ground and bump into the real houses, not into rough boxes around them.
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    if str(asset.asset_name).startswith(("SM_Ground", "SM_Blocks", "SM_House", "SM_Car", "SM_UtilityPole", "SM_PowerPole", "SM_WaterTower", "SM_PoolRound", "SM_FarmStore", "SM_Shop", "SM_Jail")):
        body = asset.get_asset().get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            unreal.EditorAssetLibrary.save_loaded_asset(asset.get_asset())

# Nanite can't draw glass. It would show a rough stand-in for the whole building, so meshes with glass in them go without it.
glassy = set()
for source in SOURCES:
    with open(source, "rb") as file:
        kit = json.loads(file.read(struct.unpack("<5I", file.read(20))[3]))
    clear = {i for i, m in enumerate(kit["materials"]) if m.get("alphaMode") == "BLEND"}
    glassy |= {m["name"] for m in kit["meshes"] if any(p.get("material") in clear for p in m["primitives"])}
# Leaves are thousands of loose cards, and Nanite throws those away first. Told to keep the area, it makes the ones left bigger, so far trees stay full.
tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)  # None when Unreal runs without its window


def set_nanite(mesh, name, value):
    settings = mesh.get_editor_property("nanite_settings")
    settings.set_editor_property(name, value)
    if tools:
        tools.set_nanite_settings(mesh, settings, True)
    else:
        mesh.set_editor_property("nanite_settings", settings)
    if mesh.get_editor_property("nanite_settings").get_editor_property(name) != value:
        raise RuntimeError("the setting did not stick")
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)


plainer, leafy, stuck = 0, 0, []
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    name = str(asset.asset_name)
    try:
        if name in glassy:
            set_nanite(asset.get_asset(), "enabled", False)
            plainer += 1
        elif name.startswith(("SM_Tree", "SM_Shrub")) or (name.startswith("SM_") and name.endswith("Pine")):
            set_nanite(asset.get_asset(), "shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
            leafy += 1
    except Exception as error:
        stuck.append(f"{name}: {error}")
if stuck:
    unreal.log_warning(f"City kit: windows or far trees may look wrong on {len(stuck)} meshes, such as {stuck[0]}")
unreal.log(f"City kit: Nanite is off for {plainer} of {len(glassy)} meshes with glass, and keeps the leaves on {leafy} kinds of plant.")

# Leaves let light through. If this Unreal version won't take the setting, trees still work, just darker.
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    if str(asset.asset_name).startswith(("M_Leaves", "M_Needles")):
        try:
            material = asset.get_asset()
            if isinstance(material, unreal.MaterialInstanceConstant):
                changes = material.get_editor_property("base_property_overrides")
                changes.set_editor_property("override_shading_model", True)
                changes.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
                material.set_editor_property("base_property_overrides", changes)
            else:
                material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
            unreal.EditorAssetLibrary.save_loaded_asset(material)
        except Exception as error:
            unreal.log_warning(f"City kit: could not set {asset.asset_name} to foliage shading: {error}")

# Unreal swaps in its plain gray material during Play unless each material says what it is used on.
painted, plain = 0, []
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    if str(asset.asset_class_path.asset_name) != "MaterialInstanceConstant":
        continue
    material = asset.get_asset()
    try:
        for usage in (unreal.MaterialUsage.MATUSAGE_NANITE, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES):
            unreal.MaterialEditingLibrary.set_material_usage_override(material, usage, True, True)
        unreal.MaterialEditingLibrary.update_material_instance(material)
        unreal.EditorAssetLibrary.save_loaded_asset(material)
        painted += 1
    except Exception as error:
        plain.append(str(asset.asset_name))
        reason = error
unreal.log(f"City kit: {painted} materials are ready for the game.")
if plain:
    unreal.log_warning(f"City kit: {len(plain)} materials may show up plain gray during Play, such as {plain[0]}: {reason}")

# The game turns windows and lamps up after dark. It can only do that if Unreal kept their brightness as a setting.
lamps = [a for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True) if str(a.asset_name).startswith("M_Night")]
dull = []
for asset in lamps:
    settings = [str(n) for n in unreal.MaterialEditingLibrary.get_scalar_parameter_names(asset.get_asset())]
    if "EmissiveStrength" not in settings:
        dull.append(f"{asset.asset_name} (it has {', '.join(settings)})")
if dull or not lamps:
    unreal.log_warning(f"City kit: lights won't come on at night: {'; '.join(dull) or 'no M_Night materials found'}")
else:
    unreal.log(f"City kit: {len(lamps)} kinds of light can come on at night.")

# Dirt, water streaks, mud, moss and rust on the buildings. weather_city_kit.py says what to tweak.
try:
    import importlib
    import sys
    if "__file__" in globals():
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import weather_city_kit
    importlib.reload(weather_city_kit).run()
except Exception as error:
    unreal.log_warning(f"City kit: the buildings stay clean, because weathering failed: {error}")

names = [str(a.asset_name) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True)]
meshes = sorted(n for n in names if n.startswith("SM_"))
missing = [n for n in ("SM_CornerStore", "SM_BlocksHospital", "SM_ShopRoomN714", "SM_JailCounty") if n not in meshes]
missing += [n + "..." for n in ("SM_Ground_", "SM_Blocks_", "SM_Houses_") if not any(m.startswith(n) for m in meshes)]
if not missing:
    unreal.log(f"City kit: {len(meshes)} meshes are in {TARGET}. Press Play to see them.")
else:
    unreal.log_error(f"City kit: {', '.join(missing)} not found in {TARGET}. Try dragging every CityKit file from {FOLDER} into that folder by hand.")
