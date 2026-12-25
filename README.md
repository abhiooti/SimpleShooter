# Simple Shooter

A small third-person shooter in Unreal Engine 5 and C++. Move, aim, shoot, and survive five waves of AI enemies.

> **This is a rebuild.** I lost the source of my original Simple Shooter, so I rebuilt its core loop in December 2026 with help from Claude, an AI assistant. The code is new and is not the original project.

**Status:** the rules tests pass and the core game has been built and played in Unreal Engine 5.8. The characters, animations and level are new and have not been checked in the engine yet.

## What is in it

- **Shooting.** Automatic hitscan rifle with damage falloff, spread that grows while you fire, magazines and reloading.
- **Third-person aiming.** Bullets leave the gun but land where the crosshair points.
- **AI enemies.** They patrol, spot you by sight, chase, shoot in bursts while sidestepping, and search the area when they lose you.
- **Full loop.** Five growing waves, score, win and lose screens, restart.
- **Own art.** An armoured soldier, enemy robots and an outpost level, modelled, rigged and animated in Blender with Python scripts. See [Art](Art/README.md).

## Run it

You need Unreal Engine 5.8 and Visual Studio 2022 with the C++ game development workload.

1. Right-click `SimpleShooter.uproject`, choose **Generate Visual Studio project files**, then open the project and let it build.
2. Build the art and the level: **Tools > Execute Python Script**, choose `Art/import_art.py`, and wait for "Art import finished" in the Output Log. Restart the editor once so the characters pick up their models.
3. Open `/Game/Maps/Outpost` and press **Play**. Press **P** in the editor to see the area where enemies can walk.

| Key | Action |
| --- | --- |
| W A S D | Move |
| Mouse | Look |
| Left mouse | Fire |
| Right mouse | Aim |
| Left Shift | Sprint |
| Space | Jump |
| R | Reload |
| Enter | Play again after the match ends |

## How the code is laid out

Everything is in `Source/SimpleShooter`.

| File | Job |
| --- | --- |
| `ShooterRules.h` | Damage falloff, ammo, spread, enemy decisions and wave sizes, with no Unreal types |
| `HealthComponent` | Health, damage and death for any actor |
| `WeaponComponent` | The gun, shared by the player and the enemies |
| `ShooterCharacter` | Player movement, camera and input |
| `ClipAnimInstance`, `ShooterAnimInstance` | Blends the animation clips and chooses which one to play |
| `ShotEffect` | Muzzle flash, tracer and spark |
| `ShooterEnemy` | The enemy's body |
| `ShooterEnemyController` | The enemy's brain |
| `ShooterGameMode` | Waves, score, win and lose |
| `ShooterHUD` | Crosshair, health, ammo and end screen |

## Tests

The rules can be tested without Unreal:

```
cmake -S Tests -B Tests/build
cmake --build Tests/build
ctest --test-dir Tests/build -C Debug
```

## Known limits

- Single player only. Nothing is replicated.
- There is no sound.
- Every hit does the same damage, with no headshots.
