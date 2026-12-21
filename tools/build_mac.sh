#!/bin/bash
# Builds what Reflux Player for the Mac needs to make the pack itself: the importer as a native library
# (libRefluxImporter.dylib, .NET NativeAOT for osx-arm64) and the picture encoder (libreflux_astc.dylib).
#   tools/build_mac.sh <out folder>
set -e; cd "$(dirname "$0")/.."; OUT="$(mkdir -p "${1:?out folder}" && cd "$1" && pwd)"
native/build.sh mac "$OUT"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
dotnet publish Importer -c Release -r osx-arm64 -p:PublishAot=true -p:NativeLib=Shared -p:TrimMode=partial -p:StripSymbols=true -o "$W" > "$W.log" 2>&1 || { grep -E "error" "$W.log" | head -20; exit 1; }
cp "$W/RefluxImporter.dylib" "$OUT/libRefluxImporter.dylib"
install_name_tool -id @rpath/libRefluxImporter.dylib "$OUT/libRefluxImporter.dylib"
ls -la "$OUT"
