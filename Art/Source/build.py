"""Builds every model and animation for Simple Shooter with Blender.

    pip install bpy==5.3.1        (needs Python 3.13)
    python build.py

Or with Blender itself:  blender --background --python build.py

Writes editable .blend files to ../Blend, and FBX files and layout.json to ../Export for the Unreal import script.
"""

import json
import sys
from pathlib import Path

import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import characters  # noqa: E402
import scenes  # noqa: E402,F401  (adds its clips to the characters)
import world  # noqa: E402
from artkit import Materials, attach, export_fbx, make_skeleton, new_scene, record  # noqa: E402

EXPORT, BLEND = HERE.parent / "Export", HERE.parent / "Blend"


def save_blend(name):
    BLEND.mkdir(parents=True, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(BLEND / f"{name}.blend"), compress=True)


def build_character(build, with_animations):
    scene = new_scene()
    rig = make_skeleton()
    body = build(Materials(HERE / "materials.json"))
    attach(body, rig)
    export_fbx(EXPORT / "Characters" / f"{body.name}.fbx", [rig, body])
    # Both characters share the skeleton, so one set of animation files is enough.
    for name, (seconds, pose_at) in characters.ANIMATIONS.items():
        action = record(rig, name, seconds, pose_at)
        scene.frame_start, scene.frame_end = 0, round(seconds * scene.render.fps)
        if with_animations:
            export_fbx(EXPORT / "Animations" / f"A_{name}.fbx", [rig], animated=True)
    rig.animation_data.action = bpy.data.actions[next(iter(characters.ANIMATIONS))]
    save_blend(body.name)


def build_world():
    new_scene()
    materials = Materials(HERE / "materials.json")
    meshes = {}
    for prop in world.PROPS:
        thing = prop(materials).finish()
        export_fbx(EXPORT / "Props" / f"{thing.name}.fbx", [thing])
        meshes[thing.name] = thing.data
        bpy.data.objects.remove(thing)

    pieces, lights = world.layout()
    for mesh, x, y, z, yaw, scale in pieces:
        thing = bpy.data.objects.new(mesh, meshes[mesh])
        thing.location, thing.scale = (x, y, z), (scale, scale, scale)
        thing.rotation_euler.z = yaw * 3.14159265 / 180
        bpy.context.collection.objects.link(thing)
    save_blend("Level")

    # Unreal's Y axis points the other way, which also flips every yaw.
    (EXPORT / "layout.json").write_text(json.dumps({
        "pieces": [[mesh, round(x, 1), round(-y, 1), z, round(-yaw, 1), round(scale, 3)] for mesh, x, y, z, yaw, scale in pieces],
        "lights": [{**light, "at": [light["at"][0], -light["at"][1], light["at"][2]]} for light in lights],
        "sun": world.SUN,
        "start": [world.START[0], -world.START[1], 110],
        "nav_size": world.NAV_SIZE,
    }, indent=1))


if __name__ == "__main__":
    build_character(characters.HERO, True)
    build_character(characters.ENEMY, False)
    build_world()
    print("Done:", EXPORT)
