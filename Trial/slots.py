import unreal
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path("/Game/CityKit", recursive=True):
    name = str(asset.asset_name)
    if not name.startswith("SM_") or name.endswith("Glass"):
        continue
    mesh = asset.get_asset()
    slots = [s.material_interface for s in mesh.get_editor_property("static_materials")]
    clear = [m.get_name() for m in slots if m and m.get_blend_mode() not in (unreal.BlendMode.BLEND_OPAQUE, unreal.BlendMode.BLEND_MASKED)]
    if clear or name in ("SM_N722", "SM_JailCounty"):
        print(f"TRIAL {name}: nanite={mesh.get_editor_property('nanite_settings').get_editor_property('enabled')} slots={len(slots)} see-through={clear}")
print("TRIAL listed")
