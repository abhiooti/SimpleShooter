"""Builds the materials for smoke, fire, sparks, blood and marks on walls. Runs inside the Unreal editor, called by import_art.py.

The pictures are film strips from Source/flipbooks.py and the scripts beside it. SpriteLayerComponent draws them and sends along,
in the extra texture coordinates of every corner:
    0  place in this frame        1  place in the next frame
    2  mix between the two, glow  3  sunlight from the top, and from the right (negative: from the left)
"""

import unreal

FOLDER = "/Game/Materials"
assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
Property = unreal.MaterialProperty

# Blends two frames, and mixes the light from three sides by where the sun is.
FILM_STRIP = """
float4 Strip = lerp(Texture2DSample(Film, FilmSampler, Now), Texture2DSample(Film, FilmSampler, Next), Mix.x);
float Right = max(Sun.y, 0), Left = max(-Sun.y, 0), Around = 0.5;
"""

SMOKE = FILM_STRIP + """
float Sides = dot(Strip.rgb, float3(0.5, 0.25, 0.25));
float Shade = (Strip.r * Sun.x + Strip.g * Right + Strip.b * Left + Sides * Around) / (Sun.x + Right + Left + Around);
Glow = 0;
return float4(lerp(1, Shade, Contrast) * Color, Strip.a);
"""

# Heat is in green. The three powers follow the colour of hot soot, from dark red to nearly white.
HEAT = "max(float3(pow(saturate(Heat) * 2.6, 1.6), pow(max(Heat * 1.75 - 0.12, 0), 2), pow(max(Heat * 1.35 - 0.32, 0), 2.6)), 0)"
BLAST = FILM_STRIP + f"""
float Heat = Strip.g;
float Shade = (Strip.r * (Sun.x + Around) + Strip.b * (Right + Around)) / (Sun.x + Right + 2 * Around);
Glow = {HEAT} * Mix.y;
return float4(lerp(1, Shade, Contrast) * Color, Strip.a);
"""

# Red is the light on the drops, green is their shine, blue is how thick the blood is.
BLOOD = FILM_STRIP + """
Glow = Strip.g * Color * 0.25;
return float4(Color * lerp(1.5, 0.45, Strip.b) * lerp(1, Strip.r, Contrast), Strip.a);
"""

FLAME = FILM_STRIP + f"""
float Heat = Strip.g;
return {HEAT} * Mix.y * Strip.a;
"""

# A streak with a white-hot head at the top that dims towards its tail.
SPARK = """
float Across = (Now.x - 0.5) * 2;
float Core = exp(-Across * Across * 14) + 0.12 * exp(-Across * Across * 3) * saturate(1 - abs(Across));
float Along = pow(saturate(1 - Now.y), 1.4) * smoothstep(0, 0.05, Now.y);
return Core * Along * Mix.y;
"""

DROP = """
float Across = abs(Now.x - 0.5) * 2;
float Wide = sqrt(saturate(1 - pow(abs(Now.y - 0.3) / 0.7, 2)));
Glow = 0;
return float4(Color * lerp(1.3, 0.5, saturate(Across / max(Wide, 0.05))), smoothstep(1.0, 0.7, Across / max(Wide, 0.05)));
"""

MARK = """
float2 Place = (Now + float2(fmod(Cell, 2), floor(Cell / 2))) * 0.5;
float4 Strip = Texture2DSample(Film, FilmSampler, Place);
"""

# Red is how dark it is, green is the torn rim, blue is dust.
HOLE = """
Rough = 0.8;
return float4(lerp(Strip.b * float3(0.17, 0.16, 0.15) + Strip.g * 0.07, 0.01, Strip.r), Strip.a);
"""

SPLAT = """
Rough = lerp(0.4, 0.1, Strip.b);
return float4(float3(0.12, 0.004, 0.003) * lerp(1.4, 0.45, Strip.b), Strip.a);
"""


def new_material(name):
    """Starts from an empty material every time, so changes to this script show up."""
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def new_instance(name, parent, colours=(), numbers=(), textures=()):
    path = f"{FOLDER}/{name}"
    instance = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance, parent)
    for key, value in dict(colours).items():
        materials.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(*value, 1.0))
    for key, value in dict(numbers).items():
        materials.set_material_instance_scalar_parameter_value(instance, key, value)
    for key, value in dict(textures).items():
        materials.set_material_instance_texture_parameter_value(instance, key, value)
    materials.update_material_instance(instance)
    return instance


class Graph:
    """Short names for making and connecting the nodes of one material."""

    def __init__(self, material):
        self.material = material
        self.row = 0

    def node(self, kind, **settings):
        self.row += 160
        node = materials.create_material_expression(self.material, getattr(unreal, f"MaterialExpression{kind}"), -900, self.row)
        for name, value in settings.items():
            node.set_editor_property(name, value)
        return node

    def link(self, start, end, pin="", out=""):
        if not materials.connect_material_expressions(start, out, end, pin):
            raise RuntimeError(f"{self.material.get_name()}: no connection from {start.get_class().get_name()} {out!r} to {end.get_class().get_name()} {pin!r}")

    def output(self, node, target, out=""):
        if not materials.connect_material_property(node, out, target):
            raise RuntimeError(f"{self.material.get_name()}: could not connect {target}")

    def number(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=value)

    def colour(self, name, value=(1.0, 1.0, 1.0)):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(*value, 1.0))

    def film(self, name, texture, kind=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR):
        return self.node("TextureObjectParameter", parameter_name=name, texture=texture, sampler_type=kind)

    def times(self, a, b, a_out="", b_out=""):
        product = self.node("Multiply")
        self.link(a, product, "A", a_out)
        self.link(b, product, "B", b_out)
        return product

    def code(self, text, size, more=(), **inputs):
        """A node with shader code. `more` names extra outputs of three numbers each."""
        node = self.node("Custom", code=text.strip(), output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{size}"))
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        extra = []
        for name in more:
            pin = unreal.CustomOutput()
            pin.set_editor_property("output_name", name)
            pin.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            extra.append(pin)
        if extra:
            node.set_editor_property("additional_outputs", extra)
        for name, source in inputs.items():
            self.link(source, node, name)
        return node

    def part(self, node, channels, out=""):
        mask = self.node("ComponentMask", **{channel: channel in channels for channel in "rgba"})
        self.link(node, mask, out=out)
        return mask

    def corners(self):
        """What SpriteLayerComponent sends along with every corner."""
        return dict(zip(("Now", "Next", "Mix", "Sun"), (self.node("TextureCoordinate", coordinate_index=index) for index in range(4))))


def finish(material):
    materials.layout_material_expressions(material)
    materials.recompile_material(material)
    return material


def lit_master(name, code, film=None):
    """Sees every lamp, the sun and its shadows through the light volume that Unreal keeps for see-through things."""
    material = new_material(name)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    material.set_editor_property("two_sided", True)
    graph = Graph(material)
    vertex = graph.node("VertexColor")
    inputs = {**graph.corners(), "Color": graph.times(graph.colour("Color"), vertex), "Contrast": graph.number("Contrast", 0.8)}
    if film:
        inputs["Film"] = graph.film("Film", film)
    look = graph.code(code, 4, ["Glow"], **inputs)
    graph.output(graph.part(look, "rgb"), Property.MP_BASE_COLOR)
    graph.output(look, Property.MP_EMISSIVE_COLOR, "Glow")
    solid = graph.times(graph.part(look, "a"), vertex, b_out="A")
    fade = graph.node("DepthFade", fade_distance_default=18.0)  # no hard line where a puff meets the floor
    graph.link(solid, fade)
    graph.output(fade, Property.MP_OPACITY)
    graph.output(graph.number("Roughness", 1.0), Property.MP_ROUGHNESS)
    return finish(material)


def glow_master(name, code, size, film=None):
    material = new_material(name)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("two_sided", True)
    graph = Graph(material)
    vertex = graph.node("VertexColor")
    inputs = graph.corners()
    if film:
        inputs["Film"] = graph.film("Film", film)
    light = graph.times(graph.code(code, size, **inputs), graph.times(graph.colour("Color"), vertex))
    graph.output(graph.times(light, vertex, b_out="A"), Property.MP_EMISSIVE_COLOR)
    return finish(material)


def mark_master(name, code, picture):
    """A mark on a wall or the ground. The picture holds four of them, and Cell picks one."""
    material = new_material(name)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)  # first, because the decal domain refuses the usual one
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    graph = Graph(material)
    look = graph.code(MARK + code, 4, ["Rough"], Now=graph.node("TextureCoordinate"), Cell=graph.number("Cell", 0.0), Film=graph.film("Film", picture))
    graph.output(graph.part(look, "rgb"), Property.MP_BASE_COLOR)
    graph.output(graph.times(graph.part(look, "a"), graph.number("Strength", 1.0)), Property.MP_OPACITY)
    graph.output(graph.part(look, "r", "Rough"), Property.MP_ROUGHNESS)
    return finish(material)


def import_textures(folder):
    """The channels are light and heat, not colours, so they are read as plain numbers."""
    textures = {}
    for file in sorted(folder.glob("T_*.png")):
        task = unreal.AssetImportTask()
        for name, value in (("filename", str(file)), ("destination_path", "/Game/Textures"), ("destination_name", file.stem), ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(name, value)
        tools.import_asset_tasks([task])
        texture = assets.load_asset(f"/Game/Textures/{file.stem}")
        if not texture:
            raise RuntimeError(f"Could not import {file}")
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("never_stream", True)  # an effect is over before a sharper copy would arrive
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        textures[file.stem[2:]] = texture
    return textures


def make(folder):
    """Makes a material for every effect whose picture is in the folder. Colours are how much light a thing reflects."""
    pictures = import_textures(folder)
    masters = {}

    def master(build, name, *settings):
        if name not in masters:
            masters[name] = build(name, *settings)
        return masters[name]

    for name, picture, code, colour, contrast in (
        ("Smoke", "Smoke", SMOKE, (0.5, 0.5, 0.52), 0.85),
        ("DustPuff", "Dust", SMOKE, (0.82, 0.79, 0.75), 0.5),
        ("BloodMist", "Smoke", SMOKE, (0.2, 0.012, 0.01), 0.7),
        ("Chip", "Chips", SMOKE, (0.3, 0.29, 0.28), 1.0),
        ("Blast", "Blast", BLAST, (0.18, 0.17, 0.165), 0.9),
        ("BloodSpray", "Blood", BLOOD, (0.17, 0.007, 0.005), 0.8),
    ):
        if picture in pictures:
            parent = master(lit_master, {SMOKE: "M_Smoke", BLAST: "M_Blast", BLOOD: "M_Blood"}[code], code, pictures[picture])
            new_instance(f"MI_{name}", parent, {"Color": colour}, {"Contrast": contrast}, {"Film": pictures[picture]})
    new_instance("MI_BloodDrop", master(lit_master, "M_Drop", DROP), {"Color": (0.15, 0.006, 0.004)}, {"Roughness": 0.2})

    for name in ("Flash", "Flame"):
        if name in pictures:
            new_instance(f"MI_{name}", master(glow_master, "M_Flame", FLAME, 3, pictures[name]), textures={"Film": pictures[name]})
    new_instance("MI_Spark", master(glow_master, "M_Spark", SPARK, 1), {"Color": (1.0, 0.6, 0.28)})

    for name, picture, code in (("BulletHole", "BulletHole", HOLE), ("BloodSplat", "Splat", SPLAT)):
        if picture in pictures:
            new_instance(f"MI_{name}", mark_master(f"M_{name}", code, pictures[picture]))
