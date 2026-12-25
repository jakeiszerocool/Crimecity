"""Checks that generated art assets and UV mapping hooks are present."""

import ast
import json
import math
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent.parent
ART = ROOT / "Art"
TEXTURES = ART / "Source" / "textures"

PBR_TEXTURES = (
    "Asphalt",
    "Brick",
    "BrickPale",
    "Ceiling",
    "Concrete",
    "Grass",
    "Labels",
    "Lino",
    "PaintedMetal",
    "Plaster",
    "Shingle",
    "Siding",
    "Stucco",
    "Wood",
)
ALPHA_TEXTURES = ("LeafBroad", "LeafNeedle")


def jpeg_size(path):
    data = path.read_bytes()
    offset = 2
    while offset + 9 < len(data):
        if data[offset] != 0xff:
            offset += 1
            continue
        marker = data[offset + 1]
        offset += 2
        if marker in (0xd8, 0xd9) or 0xd0 <= marker <= 0xd7:
            continue
        length = struct.unpack(">H", data[offset:offset + 2])[0]
        if 0xc0 <= marker <= 0xcf and marker not in (0xc4, 0xc8, 0xcc):
            height, width = struct.unpack(">HH", data[offset + 3:offset + 7])
            return width, height
        offset += length
    raise ValueError("JPEG has no start-of-frame marker")


def png_size(path):
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    width, height = struct.unpack(">II", data[16:24])
    return width, height


def check_texture_set():
    errors = []
    for name in PBR_TEXTURES:
        for kind in ("BC", "N", "ORM"):
            path = TEXTURES / f"T_{name}_{kind}.jpg"
            if not path.is_file():
                errors.append(f"missing {path.relative_to(ROOT)}")
                continue
            try:
                size = jpeg_size(path)
            except (OSError, ValueError, struct.error) as error:
                errors.append(f"invalid {path.relative_to(ROOT)}: {error}")
                continue
            if size != (1024, 1024):
                errors.append(f"{path.relative_to(ROOT)} is {size[0]}x{size[1]}, expected 1024x1024")

    for name in ALPHA_TEXTURES:
        path = TEXTURES / f"T_{name}.png"
        if not path.is_file():
            errors.append(f"missing {path.relative_to(ROOT)}")
            continue
        try:
            size = png_size(path)
        except (OSError, ValueError, struct.error) as error:
            errors.append(f"invalid {path.relative_to(ROOT)}: {error}")
            continue
        if size != (512, 512):
            errors.append(f"{path.relative_to(ROOT)} is {size[0]}x{size[1]}, expected 512x512")
    return errors


def check_mapping_sources():
    errors = []
    build_kit = ART / "Source" / "build_kit.py"
    town = ART / "Source" / "antigo_town.py"
    for path in (build_kit, town):
        if not path.is_file():
            errors.append(f"missing {path.relative_to(ROOT)}")
            continue
        source = path.read_text(encoding="utf-8")
        if "UVMap" not in source:
            errors.append(f"{path.relative_to(ROOT)} does not create UVMap")

    kit = ART / "Export" / "CityKit.glb"
    if not kit.is_file() or kit.stat().st_size == 0:
        errors.append("missing or empty Art/Export/CityKit.glb")

    layout = ROOT / "Source" / "CrimeTown" / "World" / "CityKitLayout.inl"
    collision = ROOT / "Source" / "CrimeTown" / "World" / "CityKitSolid.inl"
    for path in (layout, collision):
        if not path.is_file() or path.stat().st_size == 0:
            errors.append(f"missing or empty {path.relative_to(ROOT)}")
    return errors


def parse_glb(path):
    data = path.read_bytes()
    if len(data) < 20 or data[:4] != b"glTF":
        raise ValueError("not a GLB file")
    version, = struct.unpack_from("<I", data, 4)
    total_length, = struct.unpack_from("<I", data, 8)
    if version != 2 or total_length != len(data):
        raise ValueError("unsupported or truncated GLB")
    json_length, json_type = struct.unpack_from("<I4s", data, 12)
    if json_type != b"JSON":
        raise ValueError("GLB JSON chunk is missing")
    document = json.loads(data[20:20 + json_length].decode("utf-8").rstrip("\0 "))
    chunk_offset = 20 + json_length
    if chunk_offset + 8 <= len(data):
        binary_length, binary_type = struct.unpack_from("<I4s", data, chunk_offset)
        if binary_type == b"BIN\0":
            binary = data[chunk_offset + 8:chunk_offset + 8 + binary_length]
        else:
            binary = b""
    else:
        binary = b""
    return document, binary


def expected_house_meshes():
    path = ART / "Source" / "antigo_town.py"
    if not path.is_file():
        return set(), [f"missing {path.relative_to(ROOT)}"]
    try:
        tree = ast.parse(path.read_text(encoding="utf-8"), filename=str(path))
    except (OSError, SyntaxError) as error:
        return set(), [f"cannot parse {path.relative_to(ROOT)}: {error}"]

    variant_count = None
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(
            isinstance(target, ast.Name) and target.id == "HOUSE_VARIANT_COUNT"
            for target in node.targets
        ):
            try:
                variant_count = ast.literal_eval(node.value)
            except ValueError:
                pass
            break
    if not isinstance(variant_count, int) or variant_count < 1:
        return set(), [f"{path.relative_to(ROOT)} has no positive HOUSE_VARIANT_COUNT"]

    functions = {node.name: node for node in tree.body if isinstance(node, ast.FunctionDef)}
    for caller in ("fill_homes", "place_buildings"):
        function = functions.get(caller)
        if function is None or not any(
            isinstance(node, ast.Call)
            and isinstance(node.func, ast.Name)
            and node.func.id == "house_variant_name"
            for node in ast.walk(function)
        ):
            return set(), [f"{path.relative_to(ROOT)} does not assign facade variants in {caller}"]

    repeated = functions.get("repeated")
    styles = None
    if repeated:
        for node in repeated.body:
            if isinstance(node, ast.Assign) and any(
                isinstance(target, ast.Name) and target.id == "styles"
                for target in node.targets
            ):
                try:
                    styles = ast.literal_eval(node.value)
                except ValueError:
                    pass
                break
    if not isinstance(styles, tuple) or not styles or any(
        not isinstance(style, tuple) or not style or not isinstance(style[0], str)
        for style in styles
    ):
        return set(), [f"{path.relative_to(ROOT)} has no readable house style list"]

    return {
        f"SM_House{style[0]}_{variant}"
        for style in styles
        for variant in range(variant_count)
    }, []


def check_glb_mapping():
    errors = []
    path = ART / "Export" / "CityKit.glb"
    if not path.is_file() or path.stat().st_size == 0:
        return errors
    try:
        document, binary = parse_glb(path)
    except (OSError, ValueError, json.JSONDecodeError, struct.error) as error:
        return [f"invalid {path.relative_to(ROOT)}: {error}"]

    meshes = document.get("meshes", [])
    materials = document.get("materials", [])
    accessors = document.get("accessors", [])
    buffer_views = document.get("bufferViews", [])
    expected_houses, house_errors = expected_house_meshes()
    errors.extend(house_errors)
    if not meshes:
        errors.append("GLB has no meshes")
    if not materials:
        errors.append("GLB has no materials")
    if expected_houses:
        exported = {mesh.get("name") for mesh in meshes}
        missing = sorted(expected_houses - exported)
        if missing:
            shown = ", ".join(missing[:4])
            errors.append(
                f"GLB is missing {len(missing)} of {len(expected_houses)} expected house variants; "
                f"rebuild the city kit (for example: {shown})"
            )

    checked_primitives = 0
    checked_uv_values = 0
    for mesh_index, mesh in enumerate(meshes):
        name = mesh.get("name", f"mesh-{mesh_index}")
        for primitive_index, primitive in enumerate(mesh.get("primitives", [])):
            label = f"{name}/primitive-{primitive_index}"
            attributes = primitive.get("attributes", {})
            uv_accessor_index = attributes.get("TEXCOORD_0")
            if uv_accessor_index is None:
                errors.append(f"{label} has no TEXCOORD_0")
                continue
            checked_primitives += 1

            material_index = primitive.get("material")
            textured_material = False
            if material_index is not None and material_index >= len(materials):
                errors.append(f"{label} references missing material {material_index}")
            elif material_index is not None:
                material = materials[material_index]
                pbr = material.get("pbrMetallicRoughness", {})
                textured_material = any((
                    "baseColorTexture" in pbr,
                    "normalTexture" in material,
                    "occlusionTexture" in material,
                    "metallicRoughnessTexture" in pbr,
                ))

            if uv_accessor_index >= len(accessors):
                errors.append(f"{label} references missing UV accessor {uv_accessor_index}")
                continue
            accessor = accessors[uv_accessor_index]
            if accessor.get("componentType") != 5126 or accessor.get("type") != "VEC2":
                errors.append(f"{label} TEXCOORD_0 is not float VEC2")
                continue
            view_index = accessor.get("bufferView")
            if view_index is None or view_index >= len(buffer_views):
                errors.append(f"{label} UV accessor has no valid bufferView")
                continue
            view = buffer_views[view_index]
            view_offset = view.get("byteOffset", 0)
            accessor_offset = accessor.get("byteOffset", 0)
            start = view_offset + accessor_offset
            count = accessor.get("count", 0)
            stride = view.get("byteStride", 8)
            if stride < 8:
                stride = 8
            if start + count * stride > len(binary):
                errors.append(f"{label} UV data is outside the GLB binary chunk")
                continue

            uv_values = []
            for i in range(count):
                u, v = struct.unpack_from("<ff", binary, start + i * stride)
                if not (math.isfinite(u) and math.isfinite(v)):
                    errors.append(f"{label} contains a non-finite UV value")
                    break
                uv_values.append((u, v))
            if uv_values:
                checked_uv_values += len(uv_values)
                us = [uv[0] for uv in uv_values]
                vs = [uv[1] for uv in uv_values]
                if textured_material and max(us) == min(us) and max(vs) == min(vs):
                    errors.append(f"{label} UV coordinates do not vary")

    if meshes and checked_primitives == 0:
        errors.append("GLB primitives have no UV coordinates")
    if checked_uv_values == 0:
        errors.append("GLB has no readable UV values")
    return errors


def main():
    errors = check_texture_set() + check_mapping_sources() + check_glb_mapping()
    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1
    print("Art check passed: textures, UV mapping hooks, export, layout and collision are present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
