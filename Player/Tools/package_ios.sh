#!/bin/zsh
# Tools/package_ios.sh [Shipping|Development] -> Build/IOS/RefluxIOS-<version>-ios.ipa (Reflux iOS, for iPhone and iPad)
# Needs Unreal 5.8 with its iOS option (Epic Games Launcher: Options -> Target platforms -> iOS) and Xcode.
# Signing: Unreal's automatic signing with your Apple ID's team (Xcode -> Settings -> Accounts). Set IOS_TEAM=<team ID>,
# which is kept in Config/UserEngine.ini (not committed) for later builds.
# The pack: GAME=<the game's folder> [PACK=sharp|small] puts it inside the app (one .ipa, e.g. for LiveContainer; private, never share it);
# Private/art/icon.* and background.* (the game's own art, not in the repo) then become the icon, the launch screen and the launcher's picture;
# otherwise (the public app) the player makes the pack in the app from their own copy (the importer is in its Frameworks; NO_IMPORTER=1 leaves it out),
# or with Reflux Importer --ios (--small for older devices, --sharp for strong ones) on a Mac, copied in with Finder.
set -e
P="$(cd "$(dirname "$0")/.." && pwd)"; C="${1:-Shipping}"; E="${UE:-/Users/Shared/Epic Games/UE_5.8}/Engine"; OUT="$P/Build/IOS"; LOG="$P/Saved/package_ios.log"; T="$P/Saved/IpaCheck"; rm -rf "$OUT" "$T"
[[ -d "$E/Binaries/IOS" || -d "$E/Platforms/IOS" || -d "$E/Source/Programs/UnrealBuildTool/Platform/IOS" ]] || echo "warning: no iOS files found in $E; install Unreal's iOS option if the build fails"
mkdir -p "$P/Saved"; python3 "$P/Tools/check_clean.py"; python3 "$P/Tools/set_version.py"
# the team goes in Config/UserEngine.ini (read by every Unreal tool, Xcode's signing step too; never committed)
U="$P/Config/UserEngine.ini"; if [[ -n "$IOS_TEAM" ]]; then printf '[/Script/MacTargetPlatform.XcodeProjectSettings]\nCodeSigningTeam=%s\nbUseAutomaticCodeSigning=True\n\n[/Script/IOSRuntimeSettings.IOSRuntimeSettings]\nIOSTeamID=%s\nbAutomaticSigning=True\n' "$IOS_TEAM" "$IOS_TEAM" > "$U"; fi
# The game's own art (private builds only, with GAME): Private/art/icon.* becomes the app icon, background.* the launch screen and the launcher's picture.
# Private/ is ignored by git; Unreal takes a project's icons from Build/IOS/Resources (made again on each build, as Build/IOS is emptied above).
A="$P/Private/art"; ICON=$(ls "$A"/icon.* 2>/dev/null | head -1 || true); BG=$(ls "$A"/background.* 2>/dev/null | head -1 || true)
if [[ -n "$GAME" && -f "$ICON" ]]; then
  R="$OUT/Resources"; mkdir -p "$R/Graphics"; ditto "$E/Build/IOS/Resources/Assets.xcassets" "$R/Assets.xcassets"; I="$R/Assets.xcassets/AppIcon.appiconset"
  for X in "IPhoneIcon60@2x.png 120" "IPadIcon76@2x.png 152" "IPadIcon83.5@2x.png 167" "Icon1024.png 1024"; do sips -s format png -z ${X##* } ${X##* } "$ICON" --out "$I/${X% *}" > /dev/null; done
  [[ -f "$BG" ]] && sips -s format png "$BG" --out "$R/Graphics/LaunchScreenIOS.png" > /dev/null
  echo "the game's icon and launch picture are in this build (private)"
fi
# Signs the app again after files were added, with the same certificate and entitlements (LiveContainer and other installers sign it again themselves)
Resign() {
  local W H; W=$(codesign -dvv "$1" 2>&1 | sed -n 's/^Authority=\(Apple Development.*\)$/\1/p' | head -1); H=$(security find-identity -v -p codesigning | grep -F "\"$W\"" | grep -v REVOKED | head -1 | awk '{print $2}')
  for D in "$1"/Frameworks/*.dylib(N); do codesign -f -s "${H:-$W}" "$D" > /dev/null 2>&1 || { echo "signing $D failed"; exit 1; }; done
  codesign -d --entitlements - --xml "$1" > "$T.ent" 2>/dev/null; codesign -f -s "${H:-$W}" --entitlements "$T.ent" --generate-entitlement-der "$1" > /dev/null 2>&1 || { echo "signing again failed"; exit 1; }; rm -f "$T.ent"
  codesign --verify --deep --strict "$1" || { echo "the signature does not hold"; exit 1; }
}
SIGN=()
"$E/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$P/RefluxPlayer.uproject" -target=RefluxPlayer -platform=IOS -clientconfig=$C \
 -build -cook -pak -stage -package -archive -archivedirectory="$OUT" -unattended -nop4 -utf8output -nodebuginfo "${SIGN[@]}" > "$LOG" 2>&1 || { grep -aE "rror:|ERROR" "$LOG" | sort -u | head; exit 1; }
F=$(grep -aoE "Failed to compile Material [^ ]+" "$LOG" | sort -u || true); [[ -z "$F" ]] || { echo "BROKEN MATERIALS: $F"; exit 1; }
IPA=$(find "$OUT" -name "*.ipa" | head -1)
if [[ ! -f "$IPA" ]]; then # Unreal 5.8 archives a signed .app: an .ipa is that app in a Payload folder, zipped
  APP=$(find "$OUT" -maxdepth 1 -name "*.app" | head -1); [[ -d "$APP" ]] || { echo "no app made (see $LOG)"; exit 1; }
  rm -rf "$T"; mkdir -p "$T/Payload"; ditto "$APP" "$T/Payload/$(basename "$APP")"; IPA="$OUT/RefluxPlayer.ipa"; (cd "$T" && ditto -c -k --norsrc --noextattr --noqtn --keepParent Payload "$IPA"); rm -rf "$T"
fi
# The public app (no GAME) makes the pack itself from the player's copy of the game: the importer and the picture encoder go in its
# Frameworks (../tools/build_ios.sh; NO_IMPORTER=1 leaves them out). Then the app is signed and zipped again.
APP=$(find "$OUT" -maxdepth 1 -name "*.app" | head -1)
if [[ -z "$GAME" && -z "$NO_IMPORTER" && -d "$APP" ]]; then
  L="$P/Saved/IosLibs"; "$P/../tools/build_ios.sh" "$L" > "$P/Saved/ios_libs.log" 2>&1 || { tail -5 "$P/Saved/ios_libs.log"; exit 1; }
  mkdir -p "$APP/Frameworks"; cp "$L/libRefluxImporter.dylib" "$L/libreflux_astc.dylib" "$APP/Frameworks/"; Resign "$APP"
  rm -f "$IPA"; rm -rf "$T"; mkdir -p "$T/Payload"; ditto "$APP" "$T/Payload/$(basename "$APP")"; (cd "$T" && ditto -c -k --norsrc --noextattr --noqtn --keepParent Payload "$IPA"); rm -rf "$T"
  echo "the importer is in the app: it makes the pack from the player's own copy of the game"
fi
# look inside the finished app: its pak
mkdir -p "$T/pak"; (cd "$T" && unzip -q "$IPA"); PAK=$(find "$T/Payload" -name "*.pak" | head -1)
if [[ -f "$PAK" ]]; then "$E/Binaries/Mac/UnrealPak" "$PAK" -Extract "$T/pak" > "$T/extract.log" 2>&1; fi
mkdir -p "$T/all"; K=$(find "$T/pak" -type d -ipath "*RefluxPlayer/Content" | head -1); [[ -d "$K" ]] && cp -R "$K/." "$T/all/"
K=$(find "$T/Payload" -type d -ipath "*RefluxPlayer/Content" | head -1); [[ -d "$K" ]] && cp -R "$K/." "$T/all/" && rm -rf "$T/all/Paks"
python3 "$P/Tools/check_clean.py" "$T/all"; echo "files in the app's content: $(find "$T/all" -type f | wc -l | tr -d ' ')"
N="$OUT/RefluxIOS-$(cat "$P/Tools/version.txt")-ios.ipa"; mv "$IPA" "$N"; rm -rf "$T"; echo "iOS app: $N ($(du -sh "$N" | cut -f1))"
# One app with the game's data inside, for LiveContainer or a plain install (no copying a pack afterwards): GAME=<the game's folder> [PACK=sharp|small].
# The result holds your own copy of the game: never upload it or share it. It is not checked by check_clean.py, on purpose, and git ignores Build/.
if [[ -n "$GAME" ]]; then
  IMP="$P/../Importer/bin/Release/net10.0/RefluxImporter.dll"; [[ -f "$IMP" ]] || (cd "$P/../Importer" && dotnet build -c Release > /dev/null)
  K="$P/Saved/IosPack"; rm -rf "$K"; F=(--ios); [[ "$PACK" == sharp ]] && F+=(--sharp); [[ "$PACK" == small ]] && F+=(--small)
  dotnet "$IMP" --game "$GAME" "${F[@]}" --out "$K/Pack" --no-update-check > "$P/Saved/import_ios.log" 2>&1 || { tail -5 "$P/Saved/import_ios.log"; exit 1; }
  APP=$(find "$OUT" -maxdepth 1 -name "*.app" | head -1); rm -rf "$APP/Pack"; ditto "$K/Pack" "$APP/Pack"; rm -rf "$K"
  rm -rf "$APP/Launcher"; if [[ -f "$BG" ]]; then mkdir -p "$APP/Launcher"; sips -s format jpeg -s formatOptions 90 "$BG" --out "$APP/Launcher/background.jpg" > /dev/null; fi # the launcher's picture (IOS/DGLauncher.mm)
  Resign "$APP"
  rm -rf "$T"; mkdir -p "$T/Payload"; ditto "$APP" "$T/Payload/$(basename "$APP")"; G="$OUT/RefluxIOS-$(cat "$P/Tools/version.txt")-ios-${PACK:-normal}-WITH-GAME-DATA-private.ipa"
  (cd "$T" && ditto -c -k --norsrc --noextattr --noqtn --keepParent Payload "$G"); rm -rf "$T"; [[ -f "$ICON" ]] && rm -f "$N" # that one has the game's icon too
  echo "iOS app with the game's data (private, never share it): $G ($(du -sh "$G" | cut -f1))"
fi
