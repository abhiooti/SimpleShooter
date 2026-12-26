# Art

`import_art.py` runs inside Unreal and builds everything that the game loads: materials, props, sounds and the level `/Game/Maps/Outpost`. It also copies Epic's mannequin and rifle from your own copy of the engine.

| Here | What it is |
| --- | --- |
| `Source/world.py`, `artkit.py`, `build.py` | The props and where each one stands, modelled with Blender 5.3 |
| `Source/smoke.py` | A small smoke simulation, used by the next two |
| `Source/flipbooks.py`, `blood.py`, `chips.py` | The smoke, dust, fire, blood and stone pictures, simulated and then drawn as film strips |
| `Source/sounds.py`, `audiokit.py` | Mixes the sounds from the recordings in `Source/Recordings` ([credits](Source/Recordings/CREDITS.md)) |
| `Source/materials.json` | Colours and surfaces, read by both Blender and Unreal |
| `Photos/` | Photographed concrete and steel from [Poly Haven](https://polyhaven.com), CC0. Colours, bumps, and one picture with shadow, roughness and metal in its three channels |
| `surface_materials.py`, `effect_materials.py` | Build the Unreal materials, shader code included |
| `Blend/Level.blend` | The finished level, to open in Blender |
| `Export/` | What Unreal imports: props, pictures, sounds and `layout.json` |

To change something, edit the scripts, then:

1. `blender --background --python Source/build.py` for the props, `python Source/sounds.py` for the sounds, or `python Source/flipbooks.py` for the effects.
2. In Unreal, **Tools > Execute Python Script** and choose `import_art.py`.
