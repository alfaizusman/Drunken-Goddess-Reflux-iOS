# Reflux Player

An **unofficial** player for *Drunken Goddess Reflux* on **Mac** and **Android**.

**Discord:** [discord.gg/gVyUCrePz7](https://discord.gg/gVyUCrePz7) for help, news and testing.

> [!IMPORTANT]
> **Unofficial fan project.** Reflux Player is not made, endorsed or supported by the makers of *Drunken Goddess Reflux*.
>
> **The game is theirs.** All of the game's assets (pictures, sounds, music, models, films, text and data) are copyrighted by
> their respective owners. This repository and its releases contain none of them.
>
> **Don't share your pack.** The data pack the app makes is built from your own copy of the game and contains the game's
> assets. It is for your own use only: do not upload, share or redistribute it, in whole or in part.

Reflux Player contains nothing from the game: no pictures, sounds, models, films, text or data.
It plays **your own copy**. The first time you open it, you choose your game files and the app turns them into a data pack,
which it then reads. (It uses **Reflux Importer**, in this repository, built into the app; the importer also runs on its own
on a computer.) Your game folder is only read, never changed, and nothing is sent anywhere.

## What you need
- Your own copy of *Drunken Goddess Reflux* (the Windows version): its installed folder, or the zip it came in.
  Game versions **1.0.1 and 1.0.2** work (1.0.2 needs Reflux Player 0.2.4 or newer). A newer version of the game may not work
  until Reflux Player is updated for it. To check your version on Windows, right-click `PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe` (in
  `PUKEY_GODDESS_SHOT_TRICK/Binaries/Win64`) and open **Properties → Details → Product version**.
  Steam updated your game and it stopped working here? [Get an older version back](#steam-updated-the-game-get-an-older-version-back).

  **Already made a pack from 1.0.2 with 0.2.3 or older?** Then the intro is skipped and objects don't
  react. Update to 0.2.4: it notices this and asks you to choose your game again. Your saves are kept.
- A Mac with Apple silicon (macOS 12 or later), or an Android phone or tablet (64-bit, Android 10 or later).

That's all. The app makes its data pack itself from your game files, so you only need the app. A computer is not needed for
Android, not even to get the game ([see below](#no-computer-get-the-game-with-steam-for-windows-on-the-phone)).

## Getting started
### Mac
1. Download `RefluxPlayer-<version>-mac.zip` from the [Releases](../../releases) page, unzip it and open **Reflux Player**.
2. Press **Choose game** and pick the folder your game is installed in (or the game's zip).
3. Wait about a minute while the pack is made. The game starts by itself when it's ready.

The pack goes to `~/Library/Application Support/Reflux Player/Pack`.

### Android phone or tablet
1. Copy your game to the phone: the game's folder (for example into Download), or the zip you downloaded.
2. Download `RefluxPlayer-<version>-android.apk` from the [Releases](../../releases) page on the phone and install it like any APK.
3. Open it, press **Choose game folder** or **Choose game zip**, and pick your game.
4. Wait a few minutes while the pack is made. Keep the app open; the screen stays on. Afterwards you can delete the game's
   files from the phone.

The pack is about 1.7 GB (Mac) or 1.3 GB (phone). Making it needs about 2 GB free (3 GB from a zip, which is unpacked for a
while). Your game files are only read, never changed, and nothing is sent anywhere. If making the pack fails, the reason is
shown on screen and every step is written to `import.log` next to the pack; please attach it to an
[issue](https://github.com/Hector6729/reflux-player/issues).

The Mac app is not signed by Apple, so macOS stops it the first time: open it once, then go to
**System Settings → Privacy & Security** and click **Open Anyway**.

### No computer? Get the game with Steam for Windows on the phone
The game is sold on Steam only, and Steam's Android app can buy games but can't download Windows games to the phone. You
can get the files anyway by running the real **Steam for Windows** on the phone in [Winlator](https://github.com/brunodev85/winlator),
a free app that runs Windows programs on Android. You buy and download the game from Steam itself; Reflux never sees your
Steam account.

> [!NOTE]
> This route depends on Winlator, not on Reflux, and it changes between Winlator versions. It is not tested by this
> project, needs a recent phone (Snapdragon works best) and about 6 GB free while you do it. Follow Winlator's own guides
> if a step looks different.

1. Install Winlator from its [releases page](https://github.com/brunodev85/winlator/releases) and create a container. In
   its settings, keep drive **D:** pointed at the phone's **Download** folder (the default).
2. Download `SteamSetup.exe` from [store.steampowered.com/about](https://store.steampowered.com/about/) on the phone. It
   lands in Download, so it shows up as drive D: in Winlator.
3. Start the container, open drive D: and run `SteamSetup.exe`. Untick **Run Steam** at the end, then start Steam from
   the desktop. If Steam shows empty boxes instead of letters, install the core fonts in Winlator's settings.
4. Log in, and buy *Drunken Goddess Reflux* in Steam (or in the Steam app on your phone; it's the same account).
5. In Steam, open **Settings → Storage**, add a new library on drive **D:**, and install the game there. The game's
   files now sit in the phone's Download folder, under `SteamLibrary/steamapps/common/`.
6. Open Reflux Player, press **Choose game folder** and pick the game's folder in `Download/SteamLibrary/steamapps/common`.

Once the pack is made you can uninstall the game in Steam and remove Winlator.

### Steam updated the game? Get an older version back
Steam only installs the newest version, but its built-in console can download an older one of a game you own. Your
installed game and your saves aren't touched. You need Steam on a computer, logged in to the account that owns the game,
and about 1.2 GB of free space.

1. Find the ID of version 1.0.1: open the game's [list of versions on SteamDB](https://steamdb.info/depot/4150721/manifests/)
   (it may ask you to sign in with Steam) and copy the **Manifest ID** of the entry from **11 December 2026**, the day
   1.0.1 came out. The entries from after that are newer versions.
2. Open Steam's console: type `steam://nav/console` into your browser's address bar, press Enter and allow it to open
   Steam. Steam now has a **Console** tab.
3. Type this into the box at the bottom, with the ID you copied at the end, and press Enter:
   ```
   download_depot 4150720 4150721 <Manifest ID>
   ```
   `4150720` is the game and `4150721` its files.
4. Wait. Steam may show no progress until it prints **Depot download complete** and the folder it saved the game in. On Windows
   that's usually `C:\Program Files (x86)\Steam\steamapps\content\app_4150720\depot_4150721`.
5. Check the version as described in [What you need](#what-you-need). If it isn't 1.0.1, try the entry next to it in the list.
6. Copy the folder somewhere safe, then choose it in Reflux Player (or copy it to your phone first).

If Steam says **Manifest not available**, check the ID for typos. If it still says so, Steam no longer offers that version.
Don't download the game from other sites: those copies can contain malware.

### The other way: Reflux Importer on a computer
You can still make the pack on a computer with **Reflux Importer** (`RefluxImporter-<version>.zip` on the Releases page,
for Mac or Windows, needs the [.NET 10 runtime](https://dotnet.microsoft.com/download/dotnet/10.0)), then press
**Check again** in the app:
- **Mac:** double-click `RefluxImporter.command` and drag your game folder into the window when it asks. The pack goes where
  the Mac app finds it.
- **Windows:** double-click `RefluxImporter.bat` (for a phone, run `RefluxImporter.bat --phone` from a command prompt or `./RefluxImporter.bat --phone` if the other gives an error).
- **Phone or tablet:** run it with `--phone`. With the device connected by USB and USB debugging on, it copies the pack onto
  the device with [`adb`](https://developer.android.com/tools/releases/platform-tools); without `adb`, it prints the command to
  copy it yourself.

The importer is not signed either: on a Mac, allow it once the same way as the app.

## Checking your download
Each release lists the SHA-256 checksum of every file, in its notes and in `SHA256SUMS.txt`. Check a file with
`shasum -a 256 <file>` (Mac) or `certutil -hashfile <file> SHA256` (Windows).

## Updates
Reflux Player and the importer check this repository's latest release when they start and show a link if there is a newer
one. Nothing is downloaded by itself. When an update needs a new pack, the app says so: choose your game again in the app
(or run the new importer).

## Scripts
The test menu (the **T** button, or **M** on a Mac) has a **Scripts** tab that runs Lua 5.4 scripts inside the game: type
one there, or put `.lua` files into the `Scripts` folder, which the app makes with a short guide and two examples when you
first open the tab. On a phone it's `Android/data/com.refluxplayer.app/files/Scripts`, reachable over USB. Scripts can
change anything in the running game, your saves too: only run scripts you trust.

## Options of the importer
```
RefluxImporter [--game <folder>] [--phone] [--out <folder>] [--no-copy] [--no-update-check]
```

## What's in this repository
- `Importer/`: the source of Reflux Importer (C#, .NET 10). It contains no game content: it reads your copy at import time.
- `native/`: the picture encoder for phone packs (ARM's astc-encoder plus a small C wrapper) and the Android film library
  (Android's own video codecs).
- `tools/release_importer.sh`: builds the importer's release zip.
- `tools/build_mac.sh`, `tools/build_android.sh`: build the importer as a native library for the apps (.NET NativeAOT).

- `Player/`: the Unreal 5.8 project of the Reflux Player app for Mac and Android: code, materials and build scripts. Where the app
  shows the game's pictures and models, the project only has blank stand-ins; they are filled from your own pack when the app starts.
  How to build it: [Player/README.md](Player/README.md).

Ready-made builds of the app are on the Releases page.

Want to help? Open an issue or a pull request. Please never include anything taken from the game, not even a screenshot of its files
or a part of a pack: `Player/Tools/check_clean.py` must pass.

## Building the importer
```
cd Importer
dotnet build -c Release
dotnet bin/Release/net10.0/RefluxImporter.dll --game <your game folder>
```
Phone packs use ARM's astc-encoder (in `native/`, Apache-2.0) to compress pictures. The release zip includes it for Mac and
Windows; to build it yourself: `native/build.sh mac <folder>` (Windows: the `native-libs` workflow in `.github/workflows`).
Put the library next to `RefluxImporter.dll`. Without it, a Mac pack stores about 150 pictures uncompressed (1.9 GB instead of 1.7 GB).

The apps carry the importer as a native library: `tools/build_mac.sh <folder>` and `tools/build_android.sh <folder>` (needs
the Android NDK) build it with .NET NativeAOT.

## If the app crashes on Android
From 0.2.6 on, open the app once more after a crash: it saves `RefluxPlayer-crash-report.txt` in your Downloads folder. Attach it to an
[issue](https://github.com/Hector6729/reflux-player/issues). It holds your phone's model, Android version, memory and graphics driver, how far the
app got, and the app's lines in Android's log. Nothing is sent by itself.

On phones with about 4 GB of memory the app turns on a **low-memory mode** by itself. You can change it in the test menu (**T**) under
**Picture**; restart the app afterwards.

## Dev Implementations

The macOS build provides a test / mod menu, which allows you to skip levels, teleport to areas, and acquire items. It also contains a save manager. This is for testing purposes, and can be activated by pressing 'm' key on your keyboard. On Android, tap the **T** button on the right edge of the screen to open or close it.

## Issues

This tool is incredibly new, and is mainly coded using Claude Code. Any bugs, issues, or glitches can be posted in the [issues](https://github.com/Hector6729/reflux-player/issues) section of the repository. Doing this for any bug / issue would enormously help the tool's development. 

## Not affiliated
Reflux Player is an unofficial fan project. It is not made, endorsed or supported by the makers of *Drunken Goddess Reflux*,
and their names and the game's title are used only to say which game it plays.

All of the game's assets (pictures, sounds, music, models, films, text and data) are copyrighted by their respective owners,
and all rights to them stay with those owners. Nothing in this project grants any right to them.

The data pack that Reflux Player or Reflux Importer makes is a copy of those assets, made from your own copy of the game for
your own use. Do not redistribute it: don't upload it, share it, or include it in other projects, in whole or in part. Issues
and pull requests that contain game assets or packs will be removed.

## Licence
The code in this repository is under the Apache License 2.0 (see [LICENSE](LICENSE)). It covers this project's own code only,
not the game, its assets, or any pack made from them. Third-party software and its licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
