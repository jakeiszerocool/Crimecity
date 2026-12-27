"""Dirt, water streaks, mud splash, moss and rust on the town's buildings.

import_city_kit.py runs this after every import. To run it alone: Tools > Execute Python Script, then pick this file.

How it works: the importer gives every material in the kit a plain glTF parent. This script makes one parent of its own,
/Game/CityKit/Weathering/M_CityWeathered, copies each building material's textures and colors onto it, and lays
dirt over the top. Nothing in Art/Export changes, and importing again puts the clean materials back until this runs.

Turn it up or down for the whole town, live, in /Game/CityKit/Weathering/MPC_CityWeathering:
  Overall        0 is a clean town, 1 the default, 2 a neglected one
  Patches        blotches of dirt that break up the repeating textures
  Crevices       dirt that settles in mortar lines and under siding boards
  Splash         mud and road salt on the bottom of the walls; SplashHeight is how high it reaches, in cm
  Streaks        water stains running down the walls; StreakScale is how tall one run of them is, in cm
  PatchScale     how big the dirt blotches are, in cm
  Moss, Rust     how much of each
  GroundHeight   the ground's height in the level, in cm. The town is built on flat ground at 0
  DirtRoughness  how much dirt dulls the shine
  DirtColor, MudColor, MossColor, RustColor

Each building material also has its own amounts (Amount, SplashAmount, StreakAmount, MossAmount, RustAmount).
RULES below sets them, by material name; change them there and run this again, or by hand on the material instance.
"""
import os

import unreal

FOLDER = "/Game/CityKit/Weathering"
KIT = "/Game/CityKit"
MASTER = "M_CityWeathered"
COLLECTION = "MPC_CityWeathering"
GRIME = "T_Grime_Masks"
GRIME_FILE = os.path.abspath(os.path.join(unreal.Paths.project_dir(), "Art", "Source", "textures", GRIME + ".png"))

# The whole town. Scalars, then colors in linear RGB.
TOWN = {"Overall": 1.0, "Patches": 0.6, "Crevices": 0.5, "Splash": 0.8, "SplashHeight": 60.0, "Streaks": 0.7, "StreakScale": 350.0,
        "PatchScale": 700.0, "Moss": 0.6, "Rust": 0.5, "GroundHeight": 0.0, "DirtRoughness": 0.25}
COLORS = {"DirtColor": (0.55, 0.50, 0.42), "MudColor": (0.16, 0.13, 0.10), "MossColor": (0.07, 0.09, 0.03), "RustColor": (0.20, 0.075, 0.025)}

# Which materials get dirty, and how much. The first match wins. Names are the Blender ones, without M_.
# Rooms inside shops and the jail stay clean, and so do glass, lamps, plants, cars, people's things and the ground.
CLEAN = ("PlasterDark", "PlasterYellow", "PlasterTeal", "PlasterGrey", "PlasterNavy", "Pavers", "Carpet", "Jail")
RULES = (
    (("Siding",), dict(Amount=1.0, SplashAmount=1.0, StreakAmount=1.0, MossAmount=0.3, RustAmount=0.0)),
    (("Brick", "Pale", "Stone", "Stucco"), dict(Amount=0.9, SplashAmount=1.0, StreakAmount=0.8, MossAmount=0.3, RustAmount=0.0)),
    (("Plaster",), dict(Amount=0.7, SplashAmount=0.7, StreakAmount=0.8, MossAmount=0.2, RustAmount=0.0)),
    (("Concrete",), dict(Amount=0.8, SplashAmount=0.6, StreakAmount=0.6, MossAmount=0.25, RustAmount=0.0)),
    (("Granite",), dict(Amount=0.7, SplashAmount=0.5, StreakAmount=0.5, MossAmount=0.6, RustAmount=0.0)),
    (("PoleWood",), dict(Amount=0.7, SplashAmount=0.8, StreakAmount=0.5, MossAmount=0.4, RustAmount=0.0)),
    (("Rib",), dict(Amount=0.9, SplashAmount=0.8, StreakAmount=1.0, MossAmount=0.1, RustAmount=1.0)),
    (("RoofOrange",), dict(Amount=0.9, SplashAmount=0.0, StreakAmount=0.5, MossAmount=0.3, RustAmount=0.6)),
    (("Sheet",), dict(Amount=0.9, SplashAmount=0.0, StreakAmount=0.6, MossAmount=0.3, RustAmount=0.8)),
    (("Roof", "Shingle"), dict(Amount=0.9, SplashAmount=0.0, StreakAmount=0.4, MossAmount=1.0, RustAmount=0.0)),
    (("Flat",), dict(Amount=1.0, SplashAmount=0.0, StreakAmount=0.3, MossAmount=0.6, RustAmount=0.0)),
)
AMOUNTS = ("Amount", "SplashAmount", "StreakAmount", "MossAmount", "RustAmount")

TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LIB = unreal.MaterialEditingLibrary
ASSETS = unreal.EditorAssetLibrary
ALWAYS = unreal.PropertyAccessChangeNotifyMode.ALWAYS

# The shader. Inputs are named in INPUTS below. World units are cm, Z is up, and north is -Y in Unreal.
CODE = r"""
float3 base = Tint.rgb * lerp(float3(1.0, 1.0, 1.0), BaseTex.rgb, HasTex);
float ao = lerp(1.0, MRTex.r, HasTex);
float rough = RoughF * lerp(1.0, MRTex.g, HasTex);
float metal = MetalF * lerp(1.0, MRTex.b, HasTex);

float k = gOverall * Amount;
float3 n = normalize(Nrm);
float wall = saturate(1.0 - abs(n.z) * 1.4);
float up = saturate(n.z);
float north = saturate(-n.y);
float side = length(n.xy);
float2 t = side > 0.001 ? float2(-n.y, n.x) / side : float2(1.0, 0.0);
float along = dot(Pos.xy, t);
float h = Pos.z - gGround;

float ps = max(gPatchScale, 1.0);
float2 wuv = float2(along, -Pos.z) / ps;
float2 tuv = Pos.xy / ps;
float4 big = lerp(Texture2DSample(Grime, GrimeSampler, tuv), Texture2DSample(Grime, GrimeSampler, wuv), wall);
float4 huge = lerp(Texture2DSample(Grime, GrimeSampler, tuv * 0.23 + 0.61), Texture2DSample(Grime, GrimeSampler, wuv * 0.23 + 0.37), wall);
float ss = max(gStreakScale, 1.0);
float4 st = Texture2DSample(Grime, GrimeSampler, float2(along / ss + huge.a * 0.5, -Pos.z / ss));

float patch = saturate((big.r * 0.65 + huge.r * 0.6 - 0.45) * 1.6);
float crevice = saturate((1.0 - ao) * 3.0) * (0.4 + 0.6 * big.r);
float dirt = saturate(patch * gPatches + crevice * gCrevices) * k;

float streak = st.g * wall * saturate(huge.a * 1.2 + 0.25) * gStreaks * StreakAmount * k;

float hs = max(gSplashHeight, 1.0);
float edge = h + (big.b - 0.5) * hs * 0.8 - st.g * hs * 0.4;
float splash = (1.0 - smoothstep(0.0, hs, edge)) * wall * gSplash * SplashAmount * k;

float damp = saturate(up * 1.4 - 0.25) * (0.5 + 0.5 * north) + splash * north * 0.8;
float mossAmt = gMoss * MossAmount * k;
float mossNoise = huge.a * 0.6 + big.b * 0.25 + big.r * 0.15;
float moss = smoothstep(1.0 - mossAmt * 0.75, 1.15 - mossAmt * 0.75, mossNoise) * saturate(damp) * (0.35 + 0.65 * big.b);

float rustAmt = gRust * RustAmount * k;
float rustNoise = st.g * wall * 0.6 + big.a * 0.45 + big.b * 0.35 + (1.0 - ao) * 0.5 + (1.0 - smoothstep(0.0, 120.0, h)) * wall * 0.35;
float rust = smoothstep(1.25 - rustAmt * 0.9, 1.4 - rustAmt * 0.9, rustNoise);

float3 c = base;
c = lerp(c, c * cDirt.rgb, dirt);
c = lerp(c, c * cDirt.rgb * 0.6, saturate(streak * 0.9));
c = lerp(c, cMud.rgb * (0.8 + 0.4 * big.b), saturate(splash * 0.75));
c = lerp(c, cMoss.rgb * (0.6 + 0.8 * big.b), moss);
c = lerp(c, cRust.rgb * (0.6 + 0.8 * big.b), rust * 0.9);

OutRoughness = lerp(rough, max(rough, 0.9), saturate(dirt * gDirtRoughness * 2.0 + splash + moss + rust));
OutMetallic = metal * (1.0 - rust);
return c;
"""
FLAT_WHEN_PLAIN = "return normalize(lerp(float3(0.0, 0.0, 1.0), NTex.rgb, HasTex));"


def log(text):
    unreal.log(f"City kit weathering: {text}")


def short(name):
    for prefix in ("MI_", "M_"):
        if name.startswith(prefix):
            return name[len(prefix):]
    return name


def rule_for(name):
    n = short(name)
    if n.startswith(CLEAN):
        return None
    for prefixes, amounts in RULES:
        if n.startswith(prefixes):
            return amounts
    return None


# ---------- assets ----------
def find(name):
    path = f"{FOLDER}/{name}"
    return ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None


def grime_texture():
    if not os.path.exists(GRIME_FILE):
        raise RuntimeError(f"{GRIME_FILE} is missing. Run Art/Source/make_grime.py")
    task = unreal.AssetImportTask()
    task.filename = GRIME_FILE
    task.destination_path = FOLDER
    task.destination_name = GRIME
    task.automated = True
    task.replace_existing = True
    task.save = True
    TOOLS.import_asset_tasks([task])
    texture = find(GRIME)
    if not texture:
        raise RuntimeError(f"could not import {GRIME_FILE}")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    ASSETS.save_loaded_asset(texture)
    return texture


def collection():
    """The town-wide settings. Values already in it are kept, so your tweaks survive the next import."""
    mpc = find(COLLECTION) or TOOLS.create_asset(COLLECTION, FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    scalars = list(mpc.get_editor_property("scalar_parameters"))
    vectors = list(mpc.get_editor_property("vector_parameters"))
    have = {str(p.get_editor_property("parameter_name")) for p in scalars + vectors}
    added = False
    for name, value in TOWN.items():
        if name not in have:
            p = unreal.CollectionScalarParameter()
            p.set_editor_property("parameter_name", name)
            p.set_editor_property("default_value", value)
            scalars.append(p)
            added = True
    for name, (r, g, b) in COLORS.items():
        if name not in have:
            p = unreal.CollectionVectorParameter()
            p.set_editor_property("parameter_name", name)
            p.set_editor_property("default_value", unreal.LinearColor(r, g, b, 1.0))
            vectors.append(p)
            added = True
    if added:
        mpc.set_editor_property("scalar_parameters", scalars, ALWAYS)
        mpc.set_editor_property("vector_parameters", vectors, ALWAYS)
    ASSETS.save_loaded_asset(mpc)
    return mpc


# ---------- reading the imported materials ----------
def is_ours(texture):
    return texture is not None and texture.get_path_name().startswith("/Game/")


def pick(names, must, avoid=("offset", "rotation", "texcoord", "uv", "scale", "tiling")):
    """The parameter whose name has every word in must and none in avoid."""
    for name in names:
        low = str(name).lower()
        if all(m in low for m in must) and not any(a in low for a in avoid):
            return name
    return None


def read_gltf(mic):
    """The textures and colors the glTF importer gave this material, whatever it named them."""
    textures = LIB.get_texture_parameter_names(mic)
    vectors = LIB.get_vector_parameter_names(mic)
    scalars = LIB.get_scalar_parameter_names(mic)

    def texture(*must):
        name = pick(textures, must)
        value = LIB.get_material_instance_texture_parameter_value(mic, name) if name else None
        return value if is_ours(value) else None

    def scalar(default, *must):
        name = pick(scalars, must + ("factor",)) or pick(scalars, must)
        return LIB.get_material_instance_scalar_parameter_value(mic, name) if name else default

    tint = pick(vectors, ("basecolor", "factor")) or pick(vectors, ("basecolor",))
    color = LIB.get_material_instance_vector_parameter_value(mic, tint) if tint else unreal.LinearColor(1, 1, 1, 1)
    found = {"BaseColorTexture": texture("basecolor"), "NormalTexture": texture("normal"), "MetallicRoughnessTexture": texture("roughness")}
    return {
        "textures": found,
        "BaseColorFactor": color,
        "RoughnessFactor": scalar(1.0, "roughness"),
        "MetallicFactor": scalar(1.0 if found["MetallicRoughnessTexture"] else 0.0, "metallic"),
        "HasTextures": 1.0 if found["BaseColorTexture"] else 0.0,
    }


def read_ours(mic):
    """The same, from a material this script already moved over."""
    textures = {n: LIB.get_material_instance_texture_parameter_value(mic, n) for n in ("BaseColorTexture", "NormalTexture", "MetallicRoughnessTexture")}
    return {
        "textures": {n: t if is_ours(t) and t.get_path_name().find(f"{FOLDER}/") < 0 else None for n, t in textures.items()},
        "BaseColorFactor": LIB.get_material_instance_vector_parameter_value(mic, "BaseColorFactor"),
        "RoughnessFactor": LIB.get_material_instance_scalar_parameter_value(mic, "RoughnessFactor"),
        "MetallicFactor": LIB.get_material_instance_scalar_parameter_value(mic, "MetallicFactor"),
        "HasTextures": LIB.get_material_instance_scalar_parameter_value(mic, "HasTextures"),
    }


def sampler_for(texture):
    """The sampler type Unreal insists on for this texture."""
    S, C = unreal.MaterialSamplerType, unreal.TextureCompressionSettings
    virtual = bool(texture.get_editor_property("virtual_texture_streaming"))
    srgb = bool(texture.get_editor_property("srgb"))
    kind = texture.get_editor_property("compression_settings")
    if kind == C.TC_NORMALMAP:
        name = "NORMAL"
    elif kind == C.TC_MASKS:
        name = "MASKS"
    elif kind == C.TC_GRAYSCALE:
        name = "GRAYSCALE" if srgb else "LINEAR_GRAYSCALE"
    elif kind == C.TC_ALPHA:
        name = "ALPHA"
    else:
        name = "COLOR" if srgb else "LINEAR_COLOR"
    return getattr(S, ("SAMPLERTYPE_VIRTUAL_" if virtual else "SAMPLERTYPE_") + name)


# ---------- the parent material ----------
def node(material, kind, x, y, **settings):
    expression = LIB.create_material_expression(material, kind, x, y)
    for key, value in settings.items():
        expression.set_editor_property(key, value, ALWAYS)
    return expression


def custom_input(name):
    i = unreal.CustomInput()
    i.set_editor_property("input_name", name)
    return i


def link(a, outputs, b, pin):
    for out in outputs:
        if LIB.connect_material_expressions(a, out, b, pin):
            return
    raise RuntimeError(f"could not connect {a.get_name()} to {b.get_name()}.{pin}")


def feed(a, outputs, prop):
    for out in outputs:
        if LIB.connect_material_property(a, out, prop):
            return
    raise RuntimeError(f"could not connect {a.get_name()} to {prop}")


def build_master(grime, mpc, samples):
    """samples: one texture of each kind, for its sampler type and as the default."""
    material = find(MASTER) or TOOLS.create_asset(MASTER, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    LIB.delete_all_material_expressions(material)
    for usage in (unreal.MaterialUsage.MATUSAGE_NANITE, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES):
        LIB.set_material_usage(material, usage)

    G = "Weathering"
    main = node(material, unreal.MaterialExpressionCustom, 0, 0, description="CityWeathering",
                output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code=CODE)
    INPUTS = ["BaseTex", "MRTex", "Tint", "RoughF", "MetalF", "HasTex", "Pos", "Nrm", "Grime", *AMOUNTS,
              "gOverall", "gPatches", "gCrevices", "gSplash", "gSplashHeight", "gStreaks", "gStreakScale", "gPatchScale",
              "gMoss", "gRust", "gGround", "gDirtRoughness", "cDirt", "cMud", "cMoss", "cRust"]
    main.set_editor_property("inputs", [custom_input(n) for n in INPUTS], ALWAYS)
    outs = []
    for name in ("OutRoughness", "OutMetallic"):
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", name)
        o.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        outs.append(o)
    main.set_editor_property("additional_outputs", outs, ALWAYS)

    y = -1400
    def texture_param(name, kind):
        nonlocal y
        sample = samples[kind]
        e = node(material, unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=name, group="glTF",
                 texture=sample, sampler_type=sampler_for(sample))
        y += 260
        return e

    base = texture_param("BaseColorTexture", "BaseColorTexture")
    mr = texture_param("MetallicRoughnessTexture", "MetallicRoughnessTexture")
    normal = texture_param("NormalTexture", "NormalTexture")
    link(base, ("RGB", ""), main, "BaseTex")
    link(mr, ("RGB", ""), main, "MRTex")

    def scalar(name, default, group):
        nonlocal y
        e = node(material, unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=default, group=group)
        y += 90
        return e

    tint = node(material, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name="BaseColorFactor",
                default_value=unreal.LinearColor(1, 1, 1, 1), group="glTF")
    y += 200
    link(tint, ("", "RGB"), main, "Tint")
    has = scalar("HasTextures", 1.0, "glTF")
    link(scalar("RoughnessFactor", 1.0, "glTF"), ("",), main, "RoughF")
    link(scalar("MetallicFactor", 0.0, "glTF"), ("",), main, "MetalF")
    link(has, ("",), main, "HasTex")
    for name in AMOUNTS:
        link(scalar(name, 0.0 if name in ("MossAmount", "RustAmount") else 1.0, G), ("",), main, name)

    link(node(material, unreal.MaterialExpressionWorldPosition, -900, y), ("",), main, "Pos")
    link(node(material, unreal.MaterialExpressionVertexNormalWS, -900, y + 120), ("",), main, "Nrm")
    grime_node = node(material, unreal.MaterialExpressionTextureObjectParameter, -900, y + 240, parameter_name="GrimeMasks",
                      group=G, texture=grime, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(grime_node, ("",), main, "Grime")

    y = 400
    town = {"gOverall": "Overall", "gPatches": "Patches", "gCrevices": "Crevices", "gSplash": "Splash", "gSplashHeight": "SplashHeight",
            "gStreaks": "Streaks", "gStreakScale": "StreakScale", "gPatchScale": "PatchScale", "gMoss": "Moss", "gRust": "Rust",
            "gGround": "GroundHeight", "gDirtRoughness": "DirtRoughness", "cDirt": "DirtColor", "cMud": "MudColor", "cMoss": "MossColor", "cRust": "RustColor"}
    for pin, name in town.items():
        e = LIB.create_material_expression(material, unreal.MaterialExpressionCollectionParameter, -500, y)
        e.set_editor_property("collection", mpc, ALWAYS)
        e.set_editor_property("parameter_name", name, ALWAYS)
        link(e, ("",), main, pin)
        y += 90

    flat = node(material, unreal.MaterialExpressionCustom, 0, -500, description="FlatWhenPlain",
                output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code=FLAT_WHEN_PLAIN)
    flat.set_editor_property("inputs", [custom_input("NTex"), custom_input("HasTex")], ALWAYS)
    link(normal, ("RGB", ""), flat, "NTex")
    link(has, ("",), flat, "HasTex")

    feed(main, ("return", ""), unreal.MaterialProperty.MP_BASE_COLOR)
    feed(main, ("OutRoughness",), unreal.MaterialProperty.MP_ROUGHNESS)
    feed(main, ("OutMetallic",), unreal.MaterialProperty.MP_METALLIC)
    feed(flat, ("", "return"), unreal.MaterialProperty.MP_NORMAL)

    LIB.recompile_material(material)
    ASSETS.save_loaded_asset(material)
    return material


# ---------- moving the building materials over ----------
def run():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    grime = grime_texture()
    mpc = collection()

    plans = []
    for asset in registry.get_assets_by_path(KIT, recursive=True):
        if str(asset.asset_class_path.asset_name) != "MaterialInstanceConstant" or str(asset.package_path).startswith(FOLDER):
            continue
        amounts = rule_for(str(asset.asset_name))
        if amounts is None:
            continue
        mic = asset.get_asset()
        parent = mic.get_editor_property("parent")
        ours = parent is not None and parent.get_name() == MASTER
        if not ours and parent is not None and any(w in parent.get_name().lower() for w in ("blend", "translucent", "mask")):
            continue  # see-through: leave it alone
        plans.append((mic, ours, read_ours(mic) if ours else read_gltf(mic), amounts))
    if not plans:
        log("no building materials found. Import the city kit first.")
        return

    # One sampler type per texture slot. Materials whose textures don't fit stay clean.
    samples, kinds = {}, {}
    for _, _, found, _ in plans:
        for slot, texture in found["textures"].items():
            if texture:
                kinds.setdefault(slot, {}).setdefault(str(sampler_for(texture)), texture)
    fallback = {"BaseColorTexture": "/Engine/EngineResources/WhiteSquareTexture", "NormalTexture": "/Engine/EngineMaterials/DefaultNormal"}
    for slot in ("BaseColorTexture", "NormalTexture", "MetallicRoughnessTexture"):
        options = kinds.get(slot, {})
        if options:
            counts = {k: sum(1 for _, _, f, _ in plans if f["textures"][slot] and str(sampler_for(f["textures"][slot])) == k) for k in options}
            samples[slot] = options[max(counts, key=counts.get)]
        else:
            samples[slot] = ASSETS.load_asset(fallback[slot]) if slot in fallback else grime

    master = build_master(grime, mpc, samples)

    moved, skipped = 0, []
    for mic, ours, found, amounts in plans:
        fits = all(t is None or sampler_for(t) == sampler_for(samples[slot]) for slot, t in found["textures"].items())
        if not fits:
            skipped.append(mic.get_name())
            continue
        if not ours:
            LIB.set_material_instance_parent(mic, master)
            LIB.clear_all_material_instance_parameters(mic)
        for slot, texture in found["textures"].items():
            if texture:
                LIB.set_material_instance_texture_parameter_value(mic, slot, texture)
        LIB.set_material_instance_vector_parameter_value(mic, "BaseColorFactor", found["BaseColorFactor"])
        for name in ("RoughnessFactor", "MetallicFactor", "HasTextures"):
            LIB.set_material_instance_scalar_parameter_value(mic, name, float(found[name]))
        for name in AMOUNTS:
            LIB.set_material_instance_scalar_parameter_value(mic, name, float(amounts[name]))
        LIB.update_material_instance(mic)
        ASSETS.save_loaded_asset(mic)
        moved += 1
    log(f"{moved} building materials are weathered. Tweak {FOLDER}/{COLLECTION} to change the whole town.")
    if skipped:
        unreal.log_warning(f"City kit weathering: {len(skipped)} materials stay clean because their textures were imported differently, such as {skipped[0]}")


if __name__ == "__main__":
    run()
