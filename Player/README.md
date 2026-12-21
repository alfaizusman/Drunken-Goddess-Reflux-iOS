# Reflux Player (Unreal project)

The Mac and Android app "Reflux Player". It contains nothing of the original game: it plays a data pack that Reflux Importer makes from the player's own copy.
To play or test it you need a pack made from your own copy of the game. Never add anything taken from the game to this folder; `Tools/check_clean.py` looks for it.

## Build (Unreal 5.8, on a Mac)

If Unreal is not in `/Users/Shared/Epic Games/UE_5.8`, set `UE=<its folder>`. Android needs Unreal's Android option, the Android SDK and NDK 27.2 in `~/Library/Android/sdk`, and Java 21 in `~/Library/Android`. The Android build is signed with your own debug key, so it can't be installed over the released app.

| What | Command |
| --- | --- |
| Compile the code for the editor | `Tools/build.sh` |
| Mac app | `Tools/package_mac.sh` -> `Build/Mac` |
| Android app | `Tools/package_android.sh` -> `Build/AndroidApp` |
| Hidden test run | `DG_ARGS="-DGPack=<pack folder> -DGFlow=Play -DGAuto" Tools/shot.sh <name>` -> `Saved/Shots` |
| Check that nothing of the original is inside | `Tools/check_clean.py` (both package scripts run it on the project and on the finished app) |

The version is in `Tools/version.txt`. The importer's libraries are not in the repository; build them first, from its main folder: `tools/build_android.sh <folder>` -> `Build/RefluxLibs`, `tools/build_mac.sh <folder>` -> `Build/RefluxLibsMac`.

## What is in it

- `Source/DrunkenGoddess`: all the code. The module keeps its old name, because players' saved games and the bar map refer to its classes.
- `Content/DG/Materials`, `Content/Maps/Bar`: our materials and the bar, which the app fills from the pack at the start.
- `Content/Bacchus`, `Content/_Fab`, `Content/DG/Num`, `Content/DG/Knight`, `Content/DG/T_*`: **blank stand-ins** (grey 4 x 4 pictures, plain cubes) at the paths our materials and the map name. Made by `Tools/stand_ins.sh`; run it again when a material or the map names something new. Only `T_Glow` and `T_Beam` are real: our own, from `Art/`.
- `Content/Ours`: our own files that a pack can't contain. `Curl32.bin`, the swirl of the fireflies' trails, is made by `Tools/30_swirl.py`.
- `Content/Slate/Cursors` and the app icons: our own, drawn by `Tools/10_own_pictures.py` and `Tools/84_icon.py`.

Saved games: Unreal names their folder after the project, so on the Mac the first start copies the saves of versions up to 0.2.5 over (`DrunkenGoddess.cpp`). On Android those versions saved nothing on Android 11 and later: `bUseExternalFilesDir` was False (found 2026-12-20 on the Redmi 10 5G).
