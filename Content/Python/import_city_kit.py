"""Imports Art/Export/CityKit.glb into /Game/CityKit. In Unreal: Tools > Execute Python Script, then pick this file."""
import os

import unreal

SOURCE = os.path.abspath(os.path.join(unreal.Paths.project_dir(), "Art", "Export", "CityKit.glb"))
TARGET = "/Game/CityKit"

task = unreal.AssetImportTask()
task.filename = SOURCE
task.destination_path = TARGET
task.automated = True
task.replace_existing = True
task.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

# Walk on the real ground and bump into the real houses, not into rough boxes around them.
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    if str(asset.asset_name).startswith(("SM_Ground", "SM_Blocks", "SM_House", "SM_Garage", "SM_Car", "SM_UtilityPole", "SM_WaterTower", "SM_FarmStore")):
        body = asset.get_asset().get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            unreal.EditorAssetLibrary.save_loaded_asset(asset.get_asset())

names = [str(a.asset_name) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True)]
meshes = sorted(n for n in names if n.startswith("SM_"))
if "SM_CornerStore" in meshes:
    unreal.log(f"City kit: {len(meshes)} meshes are in {TARGET}. Press Play to see them.")
else:
    unreal.log_error(f"City kit: no store mesh found in {TARGET}. Try dragging {SOURCE} into that folder by hand.")
