"""Imports every Art/Export/CityKit*.glb into /Game/CityKit. In Unreal: Tools > Execute Python Script, then pick this file."""
import glob
import os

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
    if str(asset.asset_name).startswith(("SM_Ground", "SM_Blocks", "SM_House", "SM_Garage", "SM_Car", "SM_UtilityPole", "SM_PowerPole", "SM_WaterTower", "SM_FarmStore")):
        body = asset.get_asset().get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            unreal.EditorAssetLibrary.save_loaded_asset(asset.get_asset())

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

names = [str(a.asset_name) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True)]
meshes = sorted(n for n in names if n.startswith("SM_"))
missing = [n for n in ("SM_CornerStore", "SM_BlocksHospital") if n not in meshes]
missing += [n + "..." for n in ("SM_Ground_", "SM_Blocks_") if not any(m.startswith(n) for m in meshes)]
if not missing:
    unreal.log(f"City kit: {len(meshes)} meshes are in {TARGET}. Press Play to see them.")
else:
    unreal.log_error(f"City kit: {', '.join(missing)} not found in {TARGET}. Try dragging every CityKit file from {FOLDER} into that folder by hand.")
