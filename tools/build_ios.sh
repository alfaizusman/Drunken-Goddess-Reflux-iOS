#!/bin/bash
# Builds what Reflux iOS needs to make the pack in the app itself (the public app; Player/Tools/package_ios.sh puts them in its Frameworks):
# the importer as a native library (libRefluxImporter.dylib, .NET NativeAOT for ios-arm64, from .NET's iOS runtime pack: no iOS workload)
# and the picture encoder (libreflux_astc.dylib). Films are made with Apple's own encoder, in the app (Player/Source/DrunkenGoddess/IOS/DGImportIOS.mm).
#   tools/build_ios.sh <out folder>
set -e; cd "$(dirname "$0")/.."; OUT="$(mkdir -p "${1:?out folder}" && cd "$1" && pwd)"
native/build.sh ios "$OUT"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
dotnet publish Importer -c Release -r ios-arm64 -p:PublishAot=true -p:PublishAotUsingRuntimePack=true -p:NativeLib=Shared -p:TrimMode=partial -p:StripSymbols=true -o "$W" > "$W.log" 2>&1 || { grep -E "error" "$W.log" | head -20; exit 1; }
cp "$W/RefluxImporter.dylib" "$OUT/libRefluxImporter.dylib"
install_name_tool -id @rpath/libRefluxImporter.dylib "$OUT/libRefluxImporter.dylib" 2>/dev/null
ls -la "$OUT"
