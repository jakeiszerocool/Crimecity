"""Imports every Art/Export/CityKit*.glb into /Game/CityKit. In Unreal: Tools > Execute Python Script, then pick this file. Restart Unreal afterwards."""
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
SOLID = ("SM_Ground", "SM_Blocks", "SM_House", "SM_Car", "SM_UtilityPole", "SM_PowerPole", "SM_WaterTower", "SM_PoolRound", "SM_FarmStore", "SM_Shop", "SM_Jail")
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    if str(asset.asset_name).startswith(SOLID):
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
# Nanite also makes a simpler stand-in, which people bump into and which is drawn where Nanite is off. Left alone, it is up to 1% of the size of a
# mesh out of place, which is a meter on a city block. Keep it within 2 cm.
tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)  # None when Unreal runs without its window


def set_nanite(mesh, now=True, **values):
    """Not now means Unreal builds the mesh when it next loads it. Now takes about five seconds a mesh, because its shadow data is made again too."""
    settings = mesh.get_editor_property("nanite_settings")
    for key, value in values.items():
        settings.set_editor_property(key, value)
    if not now:
        mesh.set_editor_property("nanite_settings", settings, unreal.PropertyAccessChangeNotifyMode.NEVER)
    elif tools:
        tools.set_nanite_settings(mesh, settings, True)
    else:
        mesh.set_editor_property("nanite_settings", settings)
    settings = mesh.get_editor_property("nanite_settings")
    for key, value in values.items():
        found = settings.get_editor_property(key)
        if (abs(found - value) > 1e-6) if isinstance(value, float) else (found != value):
            raise RuntimeError(f"{key} did not stick")
    unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)


def two_centimeters(mesh):
    """2 cm as a percentage of the size of a mesh, the way Nanite counts it."""
    box = mesh.get_bounding_box()
    x, y, z = box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z
    return min(1.0, 200.0 / max(1.0, (2.0 * (x * y + y * z + z * x)) ** 0.5))


def drop_old_glass(mesh):
    """An import over an older one can leave materials on a mesh that nothing on it uses any more. One see-through one is enough to keep all of it out of Nanite."""
    slots = [slot.material_interface for slot in mesh.get_editor_property("static_materials")]
    old = [i for i, material in enumerate(slots) if material and material.get_blend_mode() not in (unreal.BlendMode.BLEND_OPAQUE, unreal.BlendMode.BLEND_MASKED)]
    solid = [material for i, material in enumerate(slots) if material and i not in old]
    for i in old:
        mesh.set_material(i, solid[0])
    if old:
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
    return bool(old)


# A mesh that once had glass in it may still have Nanite off after an import over the old one, so tell it that it can use Nanite now.
plainer, leafy, exact, woken, cleared, stuck = 0, 0, 0, [], [], []
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    name = str(asset.asset_name)
    if not name.startswith("SM_"):
        continue
    try:
        mesh = asset.get_asset()
        if name not in glassy and drop_old_glass(mesh):
            cleared.append(name)
        asleep = name not in glassy and not mesh.get_editor_property("nanite_settings").get_editor_property("enabled")
        if name in glassy:
            set_nanite(mesh, enabled=False)
            plainer += 1
        elif name.startswith("SM_Bench"):  # seen from up close, so the stand-in is the whole mesh
            set_nanite(mesh, now=False, fallback_target=unreal.NaniteFallbackTarget.PERCENT_TRIANGLES, fallback_percent_triangles=1.0)
        elif name.startswith(("SM_Tree", "SM_Shrub")) or name.endswith("Pine"):
            set_nanite(mesh, enabled=True, shape_preservation=unreal.NaniteShapePreservation.PRESERVE_AREA)
            leafy += 1
        elif name.startswith(SOLID):
            if name.startswith("SM_Ground"):  # the game cuts holes in it where people dig
                mesh.set_editor_property("allow_cpu_access", True, unreal.PropertyAccessChangeNotifyMode.NEVER)
            set_nanite(mesh, now=False, enabled=True, fallback_target=unreal.NaniteFallbackTarget.RELATIVE_ERROR, fallback_relative_error=two_centimeters(mesh))
            exact += 1
        elif asleep:
            set_nanite(mesh, now=False, enabled=True)
        if asleep:
            woken.append(name)
    except Exception as error:
        stuck.append(f"{name}: {error}")
if stuck:
    unreal.log_warning(f"City kit: windows, walls or far trees may look wrong on {len(stuck)} meshes, such as {stuck[0]}")
unreal.log(f"City kit: Nanite is off for {plainer} of {len(glassy)} meshes with glass, keeps the leaves on {leafy} kinds of plant, and keeps {exact} stand-ins within 2 cm.")
if cleared:
    unreal.log(f"City kit: took leftover glass off {len(cleared)} meshes: {', '.join(sorted(cleared))}.")
if woken:
    unreal.log(f"City kit: Nanite was off for {len(woken)} meshes without glass, and is on again after you restart Unreal: {', '.join(sorted(woken))}.")

# A mini-game opens right in front of you, and Unreal can take too long to swap in the sharp version of a picture. Keep all of those loaded.
sharp, blurry = 0, []
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(f"{TARGET}/CityKitBench", recursive=True):
    if str(asset.asset_class_path.asset_name) != "Texture2D":
        continue
    try:
        picture = asset.get_asset()
        picture.set_editor_property("never_stream", True)
        if not unreal.EditorAssetLibrary.save_loaded_asset(picture, False):
            raise RuntimeError("it could not be saved")
        sharp += 1
    except Exception as error:
        blurry.append(f"{asset.asset_name}: {error}")
if blurry:
    unreal.log_warning(f"City kit: mini-games may look blurry, because of {len(blurry)} pictures, such as {blurry[0]}")
unreal.log(f"City kit: {sharp} pictures in the mini-games are always sharp.")

# Leaves let light through, and Unreal makes that light white unless a material gives it a color. The materials made from the kit can't, so leaves get their own.
edit = unreal.MaterialEditingLibrary


def leaf_material():
    path = f"{TARGET}/M_TownLeaf"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        leaf = unreal.EditorAssetLibrary.load_asset(path)
        edit.delete_all_material_expressions(leaf)
    else:
        leaf = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TownLeaf", TARGET, unreal.Material, unreal.MaterialFactoryNew())
    leaf.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    leaf.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    leaf.set_editor_property("two_sided", True)
    picture = edit.create_material_expression(leaf, unreal.MaterialExpressionTextureSampleParameter2D, -800, 0)
    picture.set_editor_property("parameter_name", "BaseColorTexture")
    tint = edit.create_material_expression(leaf, unreal.MaterialExpressionVectorParameter, -800, 300)
    tint.set_editor_property("parameter_name", "BaseColorFactor")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    color = edit.create_material_expression(leaf, unreal.MaterialExpressionMultiply, -500, 0)
    through = edit.create_material_expression(leaf, unreal.MaterialExpressionMultiply, -300, 200)
    through.set_editor_property("const_b", 0.8)
    rough = edit.create_material_expression(leaf, unreal.MaterialExpressionConstant, -300, 400)
    rough.set_editor_property("r", 0.75)
    joined = [
        edit.connect_material_expressions(picture, "RGB", color, "A"),
        edit.connect_material_expressions(tint, "", color, "B"),
        edit.connect_material_expressions(color, "", through, "A"),
        edit.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR),
        edit.connect_material_property(through, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR),
        edit.connect_material_property(picture, "A", unreal.MaterialProperty.MP_OPACITY_MASK),
        edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS),
    ]
    if not all(joined):
        raise RuntimeError(f"its parts did not join: {joined}")
    for usage in (unreal.MaterialUsage.MATUSAGE_NANITE, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES):
        edit.set_material_usage(leaf, usage)
    edit.recompile_material(leaf)
    unreal.EditorAssetLibrary.save_loaded_asset(leaf)
    return leaf


green, pale = 0, []
leaf = None
for asset in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True):
    if not str(asset.asset_name).startswith(("M_Leaves", "M_Needles")):
        continue
    try:
        material = asset.get_asset()
        names = [str(n) for n in edit.get_texture_parameter_names(material)]
        if "BaseColorTexture" not in names:
            raise RuntimeError(f"it has no BaseColorTexture, only {', '.join(names)}")
        picture = edit.get_material_instance_texture_parameter_value(material, "BaseColorTexture")
        tint = edit.get_material_instance_vector_parameter_value(material, "BaseColorFactor")
        leaf = leaf or leaf_material()
        edit.set_material_instance_parent(material, leaf)
        edit.set_material_instance_texture_parameter_value(material, "BaseColorTexture", picture)
        edit.set_material_instance_vector_parameter_value(material, "BaseColorFactor", tint)
        edit.update_material_instance(material)
        unreal.EditorAssetLibrary.save_loaded_asset(material)
        unreal.log(f"City kit: {asset.asset_name} uses {picture.get_name()}, tinted {tint.r:.2f} {tint.g:.2f} {tint.b:.2f}.")
        green += 1
    except Exception as error:
        pale.append(f"{asset.asset_name}: {error}")
if pale or not green:
    unreal.log_warning(f"City kit: light won't come through these leaves: {'; '.join(pale) or 'no leaf materials found'}")
else:
    unreal.log(f"City kit: light comes through {green} kinds of leaf in their own color.")

# The photo of the farmland around town has 4 meters to a dot, so up close it is a blur. Give it the grain of grass, which averages out from far away.
def far_material():
    path = f"{TARGET}/M_TownFar"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        far = unreal.EditorAssetLibrary.load_asset(path)
        edit.delete_all_material_expressions(far)
    else:
        far = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TownFar", TARGET, unreal.Material, unreal.MaterialFactoryNew())
    joined = []

    def node(kind, x, y, **values):
        made = edit.create_material_expression(far, kind, x, y)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made

    def join(a, out, b, into):
        joined.append(edit.connect_material_expressions(a, out, b, into))

    color = node(unreal.MaterialExpressionTextureSampleParameter2D, -900, -200, parameter_name="BaseColorTexture")
    where = node(unreal.MaterialExpressionWorldPosition, -1800, 200)
    flat = node(unreal.MaterialExpressionComponentMask, -1600, 200, r=True, g=True, b=False, a=False)
    join(where, "", flat, "")
    gray = node(unreal.MaterialExpressionConstant3Vector, -900, 600, constant=unreal.LinearColor(0.3 / 0.126, 0.59 / 0.126, 0.11 / 0.126))  # 0.126: how bright the grass picture is on average
    for number, size in enumerate((430.0, 5900.0)):  # centimeters
        spread = node(unreal.MaterialExpressionDivide, -1400, 200 + number * 250, const_b=size)
        join(flat, "", spread, "A")
        grain = node(unreal.MaterialExpressionTextureSampleParameter2D, -1200, 200 + number * 250, parameter_name=f"Grain{number}")
        join(spread, "", grain, "UVs")
        level = node(unreal.MaterialExpressionDotProduct, -800, 200 + number * 250)
        join(grain, "RGB", level, "A")
        join(gray, "", level, "B")
        mixed = node(unreal.MaterialExpressionMultiply, -500, number * 250)
        join(color, "RGB" if number == 0 else "", mixed, "A")
        join(level, "", mixed, "B")
        color = mixed
    rough = node(unreal.MaterialExpressionConstant, -300, 400, r=0.95)
    joined.append(edit.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR))
    joined.append(edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS))
    if not all(joined):
        raise RuntimeError(f"its parts did not join: {joined}")
    for usage in (unreal.MaterialUsage.MATUSAGE_NANITE, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES):
        edit.set_material_usage(far, usage)
    edit.recompile_material(far)
    unreal.EditorAssetLibrary.save_loaded_asset(far)
    return far


try:
    kit_materials = {str(a.asset_name): a for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(TARGET, recursive=True)}
    fields, lawn = kit_materials["M_Country"].get_asset(), kit_materials["M_Grass"].get_asset()
    photo = edit.get_material_instance_texture_parameter_value(fields, "BaseColorTexture")
    blades = edit.get_material_instance_texture_parameter_value(lawn, "BaseColorTexture")
    if not photo or not blades or not photo.get_name().startswith("T_Country") or not blades.get_name().startswith("T_Grass"):
        raise RuntimeError(f"found the pictures {photo and photo.get_name()} and {blades and blades.get_name()}")
    edit.set_material_instance_parent(fields, far_material())
    for key, value in (("BaseColorTexture", photo), ("Grain0", blades), ("Grain1", blades)):
        edit.set_material_instance_texture_parameter_value(fields, key, value)
    edit.update_material_instance(fields)
    unreal.EditorAssetLibrary.save_loaded_asset(fields)
    unreal.log("City kit: the farmland around town has the grain of grass.")
except Exception as error:
    unreal.log_warning(f"City kit: the farmland around town will look blurry: {error}")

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
    unreal.log(f"City kit: {len(meshes)} meshes are in {TARGET}. Press Play to see them, after restarting Unreal.")
else:
    unreal.log_error(f"City kit: {', '.join(missing)} not found in {TARGET}. Try dragging every CityKit file from {FOLDER} into that folder by hand.")
