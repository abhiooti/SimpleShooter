# Art

Every model, rig and animation is made by Python scripts in Blender 5.3. Nothing is downloaded.

- `Source/artkit.py`: the shared skeleton, shape helpers, inverse kinematics for posing, and FBX export.
- `Source/characters.py`: both characters and their animations. They share one skeleton, so they share the animations too.
- `Source/world.py`: the props and where each one stands in the level.
- `Source/materials.json`: colours and surfaces, read by both Blender and Unreal.
- `Blend/`: the finished `.blend` files, to open and edit in Blender.
- `Export/`: the FBX files and `layout.json` that Unreal imports.
- `import_art.py`: imports it all and builds the level `/Game/Maps/Outpost`.

To change something, edit the scripts, then:

1. `blender --background --python Source/build.py`
2. In Unreal, **Tools > Execute Python Script** and choose `import_art.py`.
