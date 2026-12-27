# Movement Speed

With [Dynamic Locomotion](https://www.patreon.com/c/MrRealistic), CJ runs and sprints as fast as in the default game.

An add-on for GTA San Andreas. It is part of [my custom GTA San Andreas mod set](https://github.com/Jorl17/gtasa-mods), the way in which I play the game. That repository lists all the parts.

## What you need

- GTA San Andreas **1.0 US** (`gta_sa.exe`). Other versions have other addresses, and Steam and Rockstar copies must be downgraded first.
- [Mod Loader](https://github.com/thelink2012/modloader) and an [ASI loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [Dynamic Locomotion](https://www.patreon.com/c/MrRealistic), the build of 4 December 2026.

## Install

1. Install everything under "What you need".
2. Build the add-on, see "Build". There are no ready builds here yet.
3. Close the game and put the `.asi` file and the `.ini` file into a new folder in `modloader`, for example `modloader/Movement Speed/`.
4. Start the game. The `.log` file next to the add-on says whether it works. To remove the add-on, delete the files again.

I install my own setup with [App Recipes](https://github.com/Jorl17/app-recipes), my personal tool that puts a whole modded game together from a recipe. You do not need it for this add-on.

## How it works

AppRecipes.MovementSpeed.asi 1.1.0: with Dynamic Locomotion, CJ runs and sprints as fast as in the default game, in GTA San
Andreas 1.0 US.

Dynamic Locomotion moves CJ exactly as far as its recorded animations do, and those are slower than the ones of the game.
We play them faster while he runs or sprints. Walking, starting, stopping, turning and the choice of the animation keep the
time of the game.

In a sprint, faster legs alone look like a machine. There we play the animation only a little faster and make his steps longer
(stride.h). We move the bones just before the game draws him.

The settings are in AppRecipes.MovementSpeed.ini. Call AppRecipes_ReadSettings after changing it while the game runs.
AppRecipes.MovementSpeed.log contains the speeds that CJ reached.

## Addresses

What we read, call or change in `gta_sa.exe` 1.0 US, with the names from the source:

| Address | Name | |
|---|---|---|
| `0x53E981` | `GAME_PROCESS_CALL` | in Idle: call CGame::Process |
| `0x60A820` | `SPRINT_FACTOR` | float __thiscall CPlayerPed::(int type): above 1 while the player taps the sprint button |
| `0x734A40` | `ANIM_HIERARCHY` | void *__cdecl GetAnimHierarchyFromSkinClump(void *clump) |
| `0x7C5120` | `BONE_MATRICES` | Mat *__cdecl RpHAnimHierarchyGetMatrixArray(void *hierarchy) |
| `0x7C51A0` | `BONE_INDEX` | int __cdecl RpHAnimIDGetIndex(void *hierarchy, int bone) |
| `0x86D1B0` | `PLAYER_RENDER` | CPlayerPed::Render in the virtual table |

## Settings

`AppRecipes.MovementSpeed.ini` has the settings, each with an explanation.

## Build

`sh build.sh`, with the `bin` folder of [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (i686) in `PATH`.

Tests: `test_movement_speed.c`. The comment at the top of each one says how to run it.

## Licence

GNU General Public License, version 3, see [LICENSE](LICENSE). GTA San Andreas belongs to Rockstar Games, and the other mods to their authors. This project has no connection to them.
