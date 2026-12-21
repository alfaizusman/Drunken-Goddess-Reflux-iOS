#!/bin/zsh
# Tools/package_mac.sh [Shipping|Development] -> Build/Mac/Reflux Player.app
set -e
P="$(cd "$(dirname "$0")/.." && pwd)"; C="${1:-Shipping}"; T="$P/Saved/PackageMac"; OUT="$P/Build/Mac"; LOG="$P/Saved/package_mac.log"; V=$(cat "$P/Tools/version.txt"); rm -rf "$T"
python3 "$P/Tools/check_clean.py"; python3 "$P/Tools/set_version.py"
"${UE:-/Users/Shared/Epic Games/UE_5.8}/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$P/RefluxPlayer.uproject" -target=RefluxPlayer -platform=Mac -specifiedarchitecture=arm64 -clientconfig=$C \
 -build -cook -stage -package -archive -archivedirectory="$T" -unattended -nop4 -utf8output -nodebuginfo > "$LOG" 2>&1 || { grep -aE "rror:|ERROR" "$LOG" | sort -u | head; exit 1; }
F=$(grep -aoE "Failed to compile Material [^ ]+" "$LOG" | sort -u || true); [[ -z "$F" ]] || { echo "BROKEN MATERIALS: $F"; exit 1; }
A=$(find "$T" -maxdepth 2 -name "*.app" | head -1); [[ -d "$A" ]] || { echo "no app made"; exit 1; }
K="$A/Contents/UE/RefluxPlayer/Content"; python3 "$P/Tools/check_clean.py" "$K"
cp "$P/Build/Icon/RefluxPlayer.icns" "$A/Contents/Resources/AppIcon.icns"; rm -f "$A/Contents/Resources/Assets.car"; PL="$A/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Delete :CFBundleIconName" "$PL" 2>/dev/null || true
for kv in "CFBundleName:Reflux Player" "CFBundleDisplayName:Reflux Player" "CFBundleIdentifier:com.refluxplayer.app" "CFBundleShortVersionString:$V" "CFBundleVersion:$V"; do
  k=${kv%%:*}; v=${kv#*:}; /usr/libexec/PlistBuddy -c "Set :$k $v" "$PL" 2>/dev/null || /usr/libexec/PlistBuddy -c "Add :$k string $v" "$PL"; done
# the importer inside the app (reflux-player/tools/build_mac.sh -> Build/RefluxLibsMac)
L="$P/Build/RefluxLibsMac"; [[ -f "$L/libRefluxImporter.dylib" && -f "$L/libreflux_astc.dylib" ]] || { echo "missing $L"; exit 1; }
mkdir -p "$A/Contents/Frameworks"; cp "$L/libRefluxImporter.dylib" "$L/libreflux_astc.dylib" "$A/Contents/Frameworks/"
codesign --force -s - "$A"/Contents/Frameworks/*.dylib; codesign --force --deep -s - "$A" 2>&1 | grep -v "replacing existing signature" || true; codesign --verify --deep "$A"
rm -rf "$OUT"; mkdir -p "$OUT"; mv "$A" "$OUT/Reflux Player.app"; rm -rf "$T"; echo "Mac app: $OUT/Reflux Player.app ($(du -sh "$OUT/Reflux Player.app" | cut -f1))"
