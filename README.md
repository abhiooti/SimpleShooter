# Simple Shooter

A small third-person shooter in Unreal Engine 5 and C++. Move, aim, shoot, and survive five waves of AI enemies.

> **This is a rebuild.** I lost the source of my original Simple Shooter, so I rebuilt its core loop in December 2026 with help from Claude, an AI assistant. The code is new and is not the original project.

**Status:** the rules tests pass. Built in Unreal Engine 5.8, and a whole match was played there, from the intro through all five waves to the end film. On a laptop with an RTX 5070 Ti it runs at 70 to 107 frames per second in 1080p, with up to eleven enemies on the screen.

## What is in it

- **Shooting.** Automatic hitscan rifle with damage falloff, spread that grows while you fire, magazines and reloading. Each new wave fills the bag back up to 90 bullets.
- **Third-person aiming.** Bullets leave the gun but land where the crosshair points.
- **Cover.** Crouch behind crates and barriers to hide, rise just over the edge to shoot, or peek around the left and right side. Only what sticks out can be seen and hit.
- **AI enemies.** They patrol, spot you by sight, chase, shoot in bursts while sidestepping, and search the area when they lose you.
- **Full loop.** Five growing waves, score, win and lose screens, restart.
- **Animation in C++.** Epic's motion-captured rifle clips, mixed without an Animation Blueprint: walking and running in eight directions with the feet in step, feet that stay put until the body turns too far, aiming with the whole back, recoil, flinching, a left hand that holds on to the rifle, crouching and leaning with the feet kept on the ground, and falls that end as a ragdoll.
- **Effects in C++.** Muzzle fire, gun smoke, cartridges that bounce, tracers, sparks off steel, dust and stone chips off concrete, blood and bullet holes. The smoke, dust, fire and blood pictures come from small physics simulations in [Art/Source](Art/Source).
- **Sound from real recordings.** Real rifle shots, reloads, footsteps and impacts, with several takes of each so that nothing repeats.
- **Films.** Acted scenes for the start and the end of a match: a dropship drops the soldier off, an enemy squad marches in, and the ship comes back when the yard is clear. Space or a click skips the intro.

## Run it

You need Unreal Engine 5.8, with its **Templates and Feature Packs** option, and Visual Studio 2022 with the C++ game development workload.

1. Right-click `SimpleShooter.uproject`, choose **Generate Visual Studio project files**, then open the project and let it build.
2. Build the materials and the level: **Tools > Execute Python Script**, choose `Art/import_art.py`, and wait for "Art import finished" in the Output Log. It also copies Epic's mannequin and rifle from your own engine, because they may not be shared here.
3. Open `/Game/Maps/Outpost` and press **Play**. Press **P** in the editor to see the area where enemies can walk.

| Key | Action |
| --- | --- |
| W A S D | Move |
| Mouse | Look |
| Left mouse | Fire |
| Right mouse | Aim |
| Left Shift | Sprint |
| C, or hold Left Ctrl | Crouch. Behind low cover you are hidden, and aiming or firing lifts you just over its edge |
| Hold Q or E | Peek around the left or right side of cover |
| Space | Jump |
| R | Reload |
| Space, left mouse or Enter | Skip the intro |
| Enter | Play again after the match ends |

## How the code is laid out

Everything is in `Source/SimpleShooter`.

| File | Job |
| --- | --- |
| `ShooterRules.h` | Damage falloff, ammo, spread, stance, enemy decisions and wave sizes, with no Unreal types |
| `HealthComponent` | Health, damage and death for any actor |
| `WeaponComponent` | The gun, shared by the player and the enemies |
| `ShooterCharacter` | Player movement, cover, camera and input |
| `ClipAnimInstance` | Blends animation clips, keeps the feet in step, crouches, leans and holds the rifle |
| `ShooterAnimInstance` | Chooses which clips to play |
| `CharacterArt` | Dresses a character as the mannequin, and lets it flinch or fall |
| `CinematicDirector` | Plays film shots with a cinema camera, black bars and titles |
| `Dropship` | The ship in the films |
| `GameSounds` | Plays a sound by name, with a different take each time |
| `SpriteLayerComponent` | Draws thousands of flying pictures as one mesh: smoke, sparks, blood |
| `BattleEffects` | What each shot and each hit looks like |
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
- Every hit does the same damage, with no headshots.

## Credits

- The mannequin, the rifle and their animations are Epic Games' own and come with Unreal Engine. They are not in this repository.
- The sounds are mixed from CC0 recordings. [Every recording and its author](Art/Source/Recordings/CREDITS.md) is listed.
- The concrete and steel photographs are CC0 textures from [Poly Haven](https://polyhaven.com).
