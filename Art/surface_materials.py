"""Builds the materials of the level. Runs inside the Unreal editor, called by import_art.py.

M_Surface  one colour with uneven wear and an optional glow
M_Photo    photographs of real concrete, steel and wood, laid over every shape from three sides, so no model needs its own texture layout
"""

import json

import unreal

from effect_materials import Graph, Property, assets, finish, new_instance, new_material, tools

# The photo is laid on from the side that a surface faces. A far larger copy of it breaks up the repetition.
PHOTO = """
float3 Share = pow(abs(Facing), 8);
Share /= max(dot(Share, 1), 0.001);
float3 At = Place / Size;
float2 SideX = float2(At.y, -At.z), SideY = float2(At.x, -At.z), Top = At.xy;
float3 Weights = float3(0.2126, 0.7152, 0.0722);

float3 Look = Texture2DSample(Colours, ColoursSampler, SideX).rgb * Share.x
    + Texture2DSample(Colours, ColoursSampler, SideY).rgb * Share.y
    + Texture2DSample(Colours, ColoursSampler, Top).rgb * Share.z;
float2 Main = Share.z > 0.5 ? Top : (Share.x > 0.5 ? SideX : SideY);
float Patches = dot(Texture2DSampleLevel(Colours, ColoursSampler, Main / 7.3, 4).rgb, Weights) / Average;
float3 Skin = Texture2DSample(Surface, SurfaceSampler, SideX).rgb * Share.x
    + Texture2DSample(Surface, SurfaceSampler, SideY).rgb * Share.y
    + Texture2DSample(Surface, SurfaceSampler, Top).rgb * Share.z;

float2 BumpX = UnpackNormalMap(Texture2DSample(Bumps, BumpsSampler, SideX)).xy;
float2 BumpY = UnpackNormalMap(Texture2DSample(Bumps, BumpsSampler, SideY)).xy;
float2 BumpZ = UnpackNormalMap(Texture2DSample(Bumps, BumpsSampler, Top)).xy;
float3 Tilt = float3(0, BumpX.x, -BumpX.y) * Share.x + float3(BumpY.x, 0, -BumpY.y) * Share.y + float3(BumpZ, 0) * Share.z;
Bent = normalize(Facing + Tilt * Bump);

// Rain leaves dirt at the foot of a wall.
float Dirt = Grime * (1 - Share.z) * saturate(1 - Place.z / 130) * saturate(0.5 + Patches * 0.6);
float3 Paint = lerp(Tint * dot(Look, Weights) / Average, Look * Tone, Own);
Rest = float3(Skin.r, saturate(lerp(Skin.g * Shine, 0.95, Dirt)), Skin.b * Metal);
return Paint * lerp(1, clamp(Patches, 0.6, 1.5), 0.45) * lerp(1, 0.35, Dirt) * lerp(0.6, 1, Skin.r);
"""


def make_plain():
    surface = new_material("M_Surface")
    surface.set_editor_property("used_with_instanced_static_meshes", True)
    graph = Graph(surface)
    tint = graph.colour("Color")
    noise = graph.node("Noise", scale=0.02, levels=3, turbulence=False, output_min=-1.0, output_max=1.0)
    shade = graph.node("Add", const_b=1.0)
    graph.link(graph.times(noise, graph.number("Wear", 0.25)), shade, "A")
    graph.output(graph.times(tint, shade), Property.MP_BASE_COLOR)
    graph.output(graph.times(tint, graph.number("Glow", 0.0)), Property.MP_EMISSIVE_COLOR)
    graph.output(graph.number("Metallic", 0.0), Property.MP_METALLIC)
    graph.output(graph.number("Roughness", 0.6), Property.MP_ROUGHNESS)
    return finish(surface)


def make_photo(pictures):
    material = new_material("M_Photo")
    material.set_editor_property("tangent_space_normal", False)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    graph = Graph(material)
    first = next(iter(pictures.values()))
    kinds = unreal.MaterialSamplerType
    look = graph.code(
        PHOTO, 3, ["Bent", "Rest"],
        Place=graph.node("WorldPosition"), Facing=graph.node("VertexNormalWS"), Tint=graph.colour("Color"), Tone=graph.colour("Tone"),
        Colours=graph.film("Colours", first["colour"], kinds.SAMPLERTYPE_COLOR), Bumps=graph.film("Bumps", first["normal"], kinds.SAMPLERTYPE_NORMAL),
        Surface=graph.film("Surface", first["surface"], kinds.SAMPLERTYPE_LINEAR_COLOR),
        **{name: graph.number(name, value) for name, value in (("Size", 200.0), ("Average", 0.2), ("Own", 1.0), ("Bump", 1.0), ("Grime", 0.0), ("Shine", 1.0), ("Metal", 1.0))})
    graph.output(look, Property.MP_BASE_COLOR)
    graph.output(look, Property.MP_NORMAL, "Bent")
    for channel, target in (("r", Property.MP_AMBIENT_OCCLUSION), ("g", Property.MP_ROUGHNESS), ("b", Property.MP_METALLIC)):
        graph.output(graph.part(look, channel, "Rest"), target)
    return finish(material)


def import_photos(folder):
    """Three pictures for every surface: its colours, its bumps, and one with shadows in red, roughness in green and metal in blue."""
    pictures = {}
    for file in sorted(folder.glob("*.jpg")):
        name, kind = file.stem.rsplit("_", 1)
        task = unreal.AssetImportTask()
        for key, value in (("filename", str(file)), ("destination_path", "/Game/Photos"), ("destination_name", file.stem), ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        texture = assets.load_asset(f"/Game/Photos/{file.stem}")
        if not texture:
            raise RuntimeError(f"Could not import {file}")
        texture.set_editor_property("srgb", kind == "colour")
        if kind == "normal":
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif kind == "surface":
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        pictures.setdefault(name, {})[kind] = texture
    return pictures


def make(plan, photos):
    """MI_<name> for everything in materials.json, and MI_<name>_Body without photo or wear, which would slide over things that move."""
    pictures = import_photos(photos)
    plain = make_plain()
    photo = make_photo(pictures) if pictures else None
    for name, spec in json.loads(plan.read_text()).items():
        numbers = {"Metallic": spec.get("metallic", 0.0), "Roughness": spec.get("roughness", 0.6), "Glow": spec.get("glow", 0.0)}
        new_instance(f"MI_{name}_Body", plain, {"Color": spec["color"]}, {**numbers, "Wear": 0.0})
        real = spec.get("photo")
        if not real or not photo:
            new_instance(f"MI_{name}", plain, {"Color": spec["color"]}, {**numbers, "Wear": spec.get("wear", 0.25)})
            continue
        picture = pictures[real["name"]]
        new_instance(f"MI_{name}", photo, {"Color": spec["color"], "Tone": real.get("tone", (1.0, 1.0, 1.0))},
                     {"Size": real["size"], "Average": real["average"], "Own": real["own"], "Bump": real.get("bump", 1.0),
                      "Grime": real.get("grime", 0.0), "Shine": real.get("shine", 1.0), "Metal": real.get("metal", 1.0)},
                     {"Colours": picture["colour"], "Bumps": picture["normal"], "Surface": picture["surface"]})
