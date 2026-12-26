"""Imports the art into the Unreal project and builds the level. Runs inside the Unreal editor.

    UnrealEditor.exe <project>.uproject -ExecutePythonScript="<path>/import_art.py"

or paste the path into the editor under Tools > Execute Python Script. Compile the project first.
It can be run again after build.py: everything it made is replaced.
"""

import json
from pathlib import Path

import unreal

ART = Path(__file__).resolve().parent
EXPORT = ART / "Export"
MAP = "/Game/Maps/Outpost"
NO_COLLISION = {"SM_FloorMark", "SM_Tower"}
EXPOSURE = 0.0  # EV100 that the scene is lit for

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
colour = lambda rgb: unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0)


# ---------------------------------------------------------------- materials

def new_asset(name, folder, asset_class, factory):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        return assets.load_asset(path), False
    return tools.create_asset(name, folder, asset_class, factory), True


def new_master(name):
    """Starts from an empty material every time, so changes to this script show up."""
    if assets.does_asset_exist(f"/Game/Materials/{name}"):
        assets.delete_asset(f"/Game/Materials/{name}")
    return new_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())[0]


def make_masters():
    """M_Surface: one colour with uneven wear and an optional glow. M_Sky: a gradient from the horizon up."""
    surface = new_master("M_Surface")
    surface.set_editor_property("used_with_skeletal_mesh", True)
    surface.set_editor_property("used_with_instanced_static_meshes", True)
    make = lambda kind, x, y: materials.create_material_expression(surface, kind, x, y)

    def number(name, value, y):
        node = make(unreal.MaterialExpressionScalarParameter, -900, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", value)
        return node

    tint = make(unreal.MaterialExpressionVectorParameter, -900, -300)
    tint.set_editor_property("parameter_name", "Color")
    noise = make(unreal.MaterialExpressionNoise, -900, -100)
    noise.set_editor_property("scale", 0.02)
    noise.set_editor_property("levels", 3)
    noise.set_editor_property("turbulence", False)
    noise.set_editor_property("output_min", -1.0)
    noise.set_editor_property("output_max", 1.0)
    wear, one = number("Wear", 0.25, 100), make(unreal.MaterialExpressionConstant, -700, 200)
    one.set_editor_property("r", 1.0)
    amount, base, light = (make(unreal.MaterialExpressionMultiply, x, y) for x, y in ((-700, 0), (-350, -200), (-350, 400)))
    shade = make(unreal.MaterialExpressionAdd, -520, 50)
    link = materials.connect_material_expressions
    link(noise, "", amount, "A"), link(wear, "", amount, "B")
    link(amount, "", shade, "A"), link(one, "", shade, "B")
    link(tint, "", base, "A"), link(shade, "", base, "B")
    link(tint, "", light, "A"), link(number("Glow", 0.0, 500), "", light, "B")
    output = materials.connect_material_property
    output(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    output(light, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    output(number("Metallic", 0.0, 250), "", unreal.MaterialProperty.MP_METALLIC)
    output(number("Roughness", 0.6, 330), "", unreal.MaterialProperty.MP_ROUGHNESS)
    materials.recompile_material(surface)

    sky = new_master("M_Sky")
    sky.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    sky.set_editor_property("two_sided", True)
    sky.set_editor_property("is_sky", True)
    make = lambda kind, x, y: materials.create_material_expression(sky, kind, x, y)
    view = make(unreal.MaterialExpressionCameraVectorWS, -1100, 0)
    up = make(unreal.MaterialExpressionComponentMask, -950, 0)
    for channel in "rgba":
        up.set_editor_property(channel, channel == "b")
    flip = make(unreal.MaterialExpressionMultiply, -800, 0)
    flip.set_editor_property("const_b", -1.0)  # the vector points at the camera
    clamp = make(unreal.MaterialExpressionSaturate, -650, 0)
    curve = make(unreal.MaterialExpressionPower, -500, 0)
    curve.set_editor_property("const_exponent", 0.45)
    blend = make(unreal.MaterialExpressionLinearInterpolate, -300, 0)
    low, high = (make(unreal.MaterialExpressionVectorParameter, -500, y) for y in (-300, -150))
    low.set_editor_property("parameter_name", "Horizon")
    high.set_editor_property("parameter_name", "Zenith")
    link = materials.connect_material_expressions
    link(view, "", up, ""), link(up, "", flip, "A"), link(flip, "", clamp, ""), link(clamp, "", curve, "Base")
    link(low, "", blend, "A"), link(high, "", blend, "B"), link(curve, "", blend, "Alpha")
    materials.connect_material_property(blend, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    materials.recompile_material(sky)
    return surface, sky


def make_instances(surface, sky):
    """MI_<name> for props, and MI_<name>_Body without the noise, which would slide over a moving character."""
    for name, spec in json.loads((ART / "Source" / "materials.json").read_text()).items():
        for suffix, wear in (("", spec.get("wear", 0.25)), ("_Body", 0.0)):
            instance, _ = new_asset(f"MI_{name}{suffix}", "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            materials.set_material_instance_parent(instance, surface)
            materials.set_material_instance_vector_parameter_value(instance, "Color", colour(spec["color"]))
            for key, value in (("Metallic", spec.get("metallic", 0.0)), ("Roughness", spec.get("roughness", 0.6)), ("Glow", spec.get("glow", 0.0)), ("Wear", wear)):
                materials.set_material_instance_scalar_parameter_value(instance, key, value)
    instance, _ = new_asset("MI_Sky", "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance, sky)
    return instance


# ---------------------------------------------------------------- models and animations

def import_fbx(file, folder, kind, skeleton=None):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("create_physics_asset", False)
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("mesh_type_to_import", kind)
    options.set_editor_property("import_mesh", kind != unreal.FBXImportType.FBXIT_ANIMATION)
    options.set_editor_property("import_as_skeletal", kind != unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property("import_animations", kind == unreal.FBXImportType.FBXIT_ANIMATION)
    if skeleton:
        options.set_editor_property("skeleton", skeleton)
    if kind == unreal.FBXImportType.FBXIT_STATIC_MESH:
        options.static_mesh_import_data.set_editor_property("combine_meshes", True)
        options.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
        options.static_mesh_import_data.set_editor_property("generate_lightmap_u_vs", False)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(file))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", file.stem)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    asset = assets.load_asset(f"{folder}/{file.stem}")
    if not asset:
        raise RuntimeError(f"Could not import {file}")
    return asset


def import_characters():
    skeleton = None
    for file in sorted((EXPORT / "Characters").glob("*.fbx"), key=lambda file: file.stem != "SK_Soldier"):
        body = import_fbx(file, "/Game/Characters", unreal.FBXImportType.FBXIT_SKELETAL_MESH, skeleton)
        skeleton = skeleton or body.skeleton
        slots = []
        for slot in body.materials:
            slot.set_editor_property("material_interface", assets.load_asset(f"/Game/Materials/MI_{slot.material_slot_name}_Body"))
            slots.append(slot)
        body.set_editor_property("materials", slots)
    for file in sorted((EXPORT / "Animations").glob("*.fbx")):
        import_fbx(file, "/Game/Animations", unreal.FBXImportType.FBXIT_ANIMATION, skeleton)


def import_props():
    props = {}
    for file in sorted((EXPORT / "Props").glob("*.fbx")):
        prop = import_fbx(file, "/Game/Props", unreal.FBXImportType.FBXIT_STATIC_MESH)
        for index, slot in enumerate(prop.static_materials):
            prop.set_material(index, assets.load_asset(f"/Game/Materials/MI_{slot.material_slot_name}"))
        # Collide with the real shape instead of a box around it.
        prop.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        props[file.stem] = prop
    return props


def import_sounds():
    for file in sorted((EXPORT / "Sounds").glob("*.wav")):
        task = unreal.AssetImportTask()
        for name, value in (("filename", str(file)), ("destination_path", "/Game/Sounds"), ("destination_name", file.stem), ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(name, value)
        tools.import_asset_tasks([task])
        sound = assets.load_asset(f"/Game/Sounds/{file.stem}")
        if not sound:
            raise RuntimeError(f"Could not import {file}")
        sound.set_editor_property("looping", file.stem == "S_Music")


# ---------------------------------------------------------------- level

def build_level(props, sky_material):
    plan = json.loads((EXPORT / "layout.json").read_text())
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if assets.does_asset_exist(MAP):
        levels.load_level(MAP)
        actors.destroy_actors([actor for actor in actors.get_all_level_actors() if not isinstance(actor, (unreal.WorldSettings, unreal.Brush))])
    else:
        levels.new_level(MAP)

    def spawn(kind, at=(0, 0, 0), pitch=0.0, yaw=0.0, folder="Lighting"):
        rotation = unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)
        place = unreal.Vector(*at)
        actor = actors.spawn_actor_from_class(kind, place, rotation) if isinstance(kind, type) else actors.spawn_actor_from_object(kind, place, rotation)
        actor.set_folder_path(folder)
        return actor

    for name, x, y, z, yaw, scale in plan["pieces"]:
        actor = spawn(props[name], (x, y, z), yaw=yaw, folder=name[3:])
        actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        if name in NO_COLLISION:
            actor.static_mesh_component.set_collision_profile_name("NoCollision")
            actor.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)

    sun_plan = plan["sun"]
    sun = spawn(unreal.DirectionalLight, (0, 0, 2000), pitch=sun_plan["pitch"], yaw=-(90 + sun_plan["yaw"]))
    light = sun.light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_intensity(sun_plan["lux"])
    light.set_light_color(colour(sun_plan["color"]))

    for item in plan["lights"]:
        light = spawn(unreal.PointLight, item["at"]).point_light_component
        light.set_mobility(unreal.ComponentMobility.MOVABLE)
        light.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        light.set_intensity(item["power"] / 400.0)
        light.set_light_color(colour(item["color"]))
        light.set_attenuation_radius(item["radius"])
        light.set_editor_property("source_radius", 12.0)
        light.set_cast_shadows(False)

    dome = spawn(assets.load_asset("/Engine/BasicShapes/Sphere"))
    dome.set_actor_label("Sky")
    dome.set_actor_scale3d(unreal.Vector(800, 800, 800))
    dome.static_mesh_component.set_collision_profile_name("NoCollision")
    dome.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
    dome.static_mesh_component.set_cast_shadow(False)
    materials.set_material_instance_vector_parameter_value(sky_material, "Zenith", colour([value * 0.6 for value in sun_plan["sky"]]))
    materials.set_material_instance_vector_parameter_value(sky_material, "Horizon", colour([value * 1.6 for value in sun_plan["fog"]]))
    dome.static_mesh_component.set_material(0, sky_material)

    ambient = spawn(unreal.SkyLight).light_component
    ambient.set_mobility(unreal.ComponentMobility.MOVABLE)
    ambient.set_editor_property("real_time_capture", True)
    ambient.set_intensity(sun_plan["sky_light"])

    fog = spawn(unreal.ExponentialHeightFog).component
    fog.set_editor_property("fog_density", sun_plan["fog_density"])
    fog.set_editor_property("fog_inscattering_luminance", colour(sun_plan["fog"]))

    look = spawn(unreal.PostProcessVolume)
    look.set_editor_property("unbound", True)
    settings = look.get_editor_property("settings")
    for name, value in (("auto_exposure_min_brightness", EXPOSURE), ("auto_exposure_max_brightness", EXPOSURE), ("bloom_intensity", 0.6), ("vignette_intensity", 0.45)):
        settings.set_editor_property(f"override_{name}", True)
        settings.set_editor_property(name, value)
    look.set_editor_property("settings", settings)

    spawn(unreal.PlayerStart, plan["start"], yaw=-90.0, folder="Game")
    if plan["nav_size"]:
        nav = spawn(unreal.NavMeshBoundsVolume, (0, 0, 150), folder="Game")
        size = nav.get_actor_bounds(False)[1]
        nav.set_actor_scale3d(unreal.Vector(plan["nav_size"][0] / 2 / size.x, plan["nav_size"][1] / 2 / size.y, 300 / size.z))
    levels.save_current_level()


def main():
    # An open level locks the files it uses, so nothing in it could be replaced.
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    unreal.SystemLibrary.collect_garbage()
    # The newer importer ignores some of the options above.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    sky_material = make_instances(*make_masters())
    import_characters()
    import_sounds()
    props = import_props()
    build_level(props, sky_material)
    assets.save_directory("/Game", only_if_is_dirty=False, recursive=True)
    unreal.log("Art import finished.")


main()
