# Movement Speed

With [Dynamic Locomotion](https://www.patreon.com/c/MrRealistic), CJ runs and sprints more slowly than in the original game. This add-on gives him the original speed back, with longer steps in a sprint so that it still looks natural.

This is one part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). If you have the Steam or the Rockstar version, downgrade it to 1.0 US first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Dynamic Locomotion](https://www.patreon.com/c/MrRealistic), the build of 4 December 2026.
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), to build the add-on. There is no finished file to download yet.

## Install

1. Install everything under "What you need".
2. Download this repository and build the add-on, see [Build and tests](#build-and-tests). You get the file `AppRecipes.MovementSpeed.asi`.
3. Close the game. Make a new folder in `modloader`, for example `modloader/Movement Speed`, and copy `AppRecipes.MovementSpeed.asi` and `AppRecipes.MovementSpeed.ini` into it.
4. Start the game and load a save. Then open `AppRecipes.MovementSpeed.log`, which is in the same folder. A line that starts with `1.1.0 on` means that the add-on works.

To remove the add-on, delete that folder.

I normally install my whole game with [App Recipes](https://github.com/Jorl17/app-recipes), my personal installer. You do not need it here.

## Settings

The settings are in `AppRecipes.MovementSpeed.ini`:

- `RunAndSprint`: 1 is the speed of the original game. You can use values from 0.6 to 1.6.
- `LongerSteps`: how much of the extra speed in a sprint comes from longer steps. 0 is none, and 1 is most of it.

With [Settings Menu](https://github.com/Jorl17/gtasa-settings-menu) you can change both while you play.

## How it works

**The problem.** [Dynamic Locomotion](https://www.patreon.com/c/MrRealistic) moves CJ exactly as far as its recorded animations do, and those are slower than the animations of the original game.

**Speed.** We play the animations faster while he runs or sprints. The target is the speed of the original game for his build and for what he carries, for example 5.7 m/s for running and 9.6 m/s for sprinting. Tapping the sprint button makes him faster than holding it, as in the original game. Walking, starting, stopping, turning, crouching and aiming stay as they are.

**Longer steps.** In a sprint, it looks unnatural when only the legs move faster. There we play the animation only a little faster and make his steps longer. We move the bones just before he is drawn. The calculation is in `stride.h`.

The log contains the speeds that CJ reached. A plugin that changes our settings while the game runs, such as [Settings Menu](https://github.com/Jorl17/gtasa-settings-menu), can call the exported function `AppRecipes_ReadSettings` afterwards.

### Addresses in gta_sa.exe 1.0 US

We read, call or change these addresses:

| Address | Name in the source | What it is |
|---|---|---|
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x60A820` | `SPRINT_FACTOR` | a function of CPlayerPed that returns more than 1 while the player taps the sprint button |
| `0x734A40` | `ANIM_HIERARCHY` | void *__cdecl GetAnimHierarchyFromSkinClump(void *clump) |
| `0x7C5120` | `BONE_MATRICES` | Mat *__cdecl RpHAnimHierarchyGetMatrixArray(void *hierarchy) |
| `0x7C51A0` | `BONE_INDEX` | int __cdecl RpHAnimIDGetIndex(void *hierarchy, int bone) |
| `0x86D1B0` | `PLAYER_RENDER` | CPlayerPed::Render in the virtual table |

### Offsets in DynamicLocomotion.asi of 4 December 2026

The offsets count from the start of the loaded file:

| Address | Name in the source | What it is |
|---|---|---|
| `0x928B` | `UPDATE_CALL` | in OnPlayerAnimUpdated: call Locomotion::Update |
| `0x1A1D0` | `PLAY` | Locomotion::Play |
| `0x1D9D0` | `UPDATE` | Locomotion::Update |
| `0x1DF0A` | `PLAY_CALL` | in Locomotion::Update: call Locomotion::Play |

## Build and tests

Put the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in `PATH` and run this in a shell such as [Git Bash](https://git-scm.com/downloads):

    sh build.sh

The test uses your own `DynamicLocomotion.asi`, which is loaded without running it:

    test_movement_speed.exe <DynamicLocomotion.asi>

`view_stride.py`, `make_page.py`, `dl_clip.py` and `stride_core.c` are the tools with which I looked at the steps outside the game. They do not run from this repository alone. They need `viewer.py` from [Weapon Reach](https://github.com/Jorl17/gtasa-weapon-reach) in a folder `weapon-reach` next to this one, and `make_page.py` also needs a file `page.html` that is not here.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods belong to their authors. This project has no connection to them.
