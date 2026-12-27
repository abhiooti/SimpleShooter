"""Imports the art into the Unreal project and builds the level. Runs inside the Unreal editor.

    UnrealEditor.exe <project>.uproject -ExecutePythonScript="<path>/import_art.py"

or paste the path into the editor under Tools > Execute Python Script. Compile the project first.
It can be run again: everything it made is replaced.
"""

import json
import shutil
import sys
from pathlib import Path

import unreal

ART = Path(__file__).resolve().parent
sys.path.insert(0, str(ART))
for name in ("effect_materials", "surface_materials"):
    sys.modules.pop(name, None)  # the editor keeps old versions between two runs

import effect_materials  # noqa: E402
import surface_materials  # noqa: E402

EXPORT = ART / "Export"
MAP = "/Game/Maps/Outpost"
NO_COLLISION = {"SM_FloorMark", "SM_Tower"}
EXPOSURE = 1.0  # EV100 that the scene is lit for
LOOPS = {"S_Ambience", "S_Music"}

# Epic's mannequin, rifle and animations come with every copy of the engine. They are copied from there and are not in this repository.
FROM_ENGINE = {
    "High/Characters/Content/Mannequins": "Characters/Mannequins",
    "Standard/Weapons/Content": "Weapons",
}
MADE_HERE = ("Materials", "Textures", "Photos", "Props", "Sounds", "Maps")
FROM_OLDER_VERSIONS = ("/Game/Animations", "/Game/Characters/SK_Soldier", "/Game/Characters/SK_Robot", "/Game/Characters/SK_Soldier_Skeleton")

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
colour = lambda rgb: unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0)


def full(path):
    return Path(unreal.Paths.convert_relative_path_to_full(path))


# ---------------------------------------------------------------- the mannequin

def copy_mannequin():
    templates = full(unreal.Paths.engine_dir()).parent / "Templates" / "TemplateResources"
    content = full(unreal.Paths.project_content_dir())
    for source, target in FROM_ENGINE.items():
        if not (templates / source).is_dir():
            raise RuntimeError(f"{templates / source} is missing. Install the Templates and Feature Packs option of Unreal Engine 5.8.")
        if not (content / target).is_dir():
            shutil.copytree(templates / source, content / target)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([f"/Game/{target}" for target in FROM_ENGINE.values()], True)


def remove_old():
    for path in FROM_OLDER_VERSIONS:
        if assets.does_directory_exist(path):
            assets.delete_directory(path)
        elif assets.does_asset_exist(path):
            assets.delete_asset(path)


# ---------------------------------------------------------------- props and sounds

def import_prop(file):
    options = unreal.FbxImportUI()
    for name, value in (
        ("import_materials", False), ("import_textures", False), ("create_physics_asset", False), ("automated_import_should_detect_type", False),
        ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH), ("import_mesh", True), ("import_as_skeletal", False), ("import_animations", False),
    ):
        options.set_editor_property(name, value)
    for name, value in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False)):
        options.static_mesh_import_data.set_editor_property(name, value)
    return import_file(file, "/Game/Props", options)


def import_file(file, folder, options=None):
    task = unreal.AssetImportTask()
    for name, value in (("filename", str(file)), ("destination_path", folder), ("destination_name", file.stem), ("automated", True), ("replace_existing", True), ("save", False)):
        task.set_editor_property(name, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    asset = assets.load_asset(f"{folder}/{file.stem}")
    if not asset:
        raise RuntimeError(f"Could not import {file}")
    return asset


def import_props():
    props = {}
    for file in sorted((EXPORT / "Props").glob("*.fbx")):
        prop = import_prop(file)
        # Photos are laid on by the place in the level, so they would slide over something that flies.
        suffix = "_Body" if file.stem == "SM_Dropship" else ""
        for index, slot in enumerate(prop.static_materials):
            prop.set_material(index, assets.load_asset(f"/Game/Materials/MI_{slot.material_slot_name}{suffix}"))
        # Collide with the real shape instead of a box around it.
        prop.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        props[file.stem] = prop
    return props


def import_sounds():
    for file in sorted((EXPORT / "Sounds").glob("*.wav")):
        import_file(file, "/Game/Sounds").set_editor_property("looping", file.stem in LOOPS)


# ---------------------------------------------------------------- level

def build_level(props):
    plan = json.loads((EXPORT / "layout.json").read_text())
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if assets.does_asset_exist(MAP):
        levels.load_level(MAP)
        # Volumes are brushes too, but only the level's own brush has to stay.
        actors.destroy_actors([actor for actor in actors.get_all_level_actors() if isinstance(actor, unreal.Volume) or not isinstance(actor, (unreal.WorldSettings, unreal.Brush))])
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

    # A low sun behind real clouds. The air itself gives the evening its colours.
    sun_plan = plan["sun"]
    light = spawn(unreal.DirectionalLight, (0, 0, 2000), pitch=sun_plan["pitch"], yaw=-(90 + sun_plan["yaw"])).light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_intensity(sun_plan["lux"])
    light.set_light_color(colour(sun_plan["color"]))
    light.set_editor_property("atmosphere_sun_light", True)
    light.set_editor_property("volumetric_scattering_intensity", 1.5)
    spawn(unreal.SkyAtmosphere)
    spawn(unreal.VolumetricCloud)

    ambient = spawn(unreal.SkyLight).light_component
    ambient.set_mobility(unreal.ComponentMobility.MOVABLE)
    ambient.set_editor_property("real_time_capture", True)
    ambient.set_editor_property("lower_hemisphere_is_black", False)  # the ground reflects light into the shade as well
    ambient.set_intensity(sun_plan["sky_light"])

    for item in plan["lights"]:
        light = spawn(unreal.PointLight, item["at"]).point_light_component
        light.set_mobility(unreal.ComponentMobility.MOVABLE)
        light.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        light.set_intensity(item["power"] / 400.0)
        light.set_light_color(colour(item["color"]))
        light.set_attenuation_radius(item["radius"])
        light.set_editor_property("source_radius", 12.0)
        light.set_cast_shadows(False)

    fog = spawn(unreal.ExponentialHeightFog).component
    fog.set_editor_property("fog_density", sun_plan["fog_density"])
    fog.set_editor_property("fog_inscattering_luminance", colour(sun_plan["fog"]))
    fog.set_editor_property("enable_volumetric_fog", True)

    look = spawn(unreal.PostProcessVolume)
    look.set_editor_property("unbound", True)
    settings = look.get_editor_property("settings")
    grade = unreal.Vector4  # red, green, blue, all
    for name, value in (
        ("auto_exposure_min_brightness", EXPOSURE),
        ("auto_exposure_max_brightness", EXPOSURE),
        ("bloom_intensity", 0.5),
        ("vignette_intensity", 0.45),
        ("scene_fringe_intensity", 0.2),
        ("film_grain_intensity", 0.12),
        ("motion_blur_amount", 0.35),
        ("local_exposure_shadow_contrast_scale", 0.7),  # opens the shade like an eye does, without touching the sunny side
        ("color_saturation", grade(1.0, 1.0, 1.0, 0.92)),
        ("color_contrast", grade(1.0, 1.0, 1.0, 1.06)),
        ("color_gain_shadows", grade(0.95, 1.0, 1.06, 1.0)),
    ):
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
    copy_mannequin()
    remove_old()
    surface_materials.make(ART / "Source" / "materials.json", ART / "Photos")
    effect_materials.make(EXPORT / "Textures")
    import_sounds()
    build_level(import_props())
    for folder in MADE_HERE:
        assets.save_directory(f"/Game/{folder}", only_if_is_dirty=False, recursive=True)
    unreal.log("Art import finished.")


main()
