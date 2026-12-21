#!/bin/zsh
# tools/release_importer.sh --astc-win <reflux_astc.dll> [--ispc <libispc_texcomp.dylib>] -> dist/RefluxImporter-<version>.zip
# One portable build for macOS and Windows: needs the .NET 10 runtime, runs with `dotnet RefluxImporter.dll`.
# The picture encoder for phone packs (ARM's astc-encoder, Apache-2.0) is always in: built here for the Mac (native/build.sh),
# and for Windows by the native-libs GitHub workflow (its reflux_astc.dll artifact). Intel's library only when given.
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"; I="$R/Importer"
V=$(sed -n 's:.*<Version>\(.*\)</Version>.*:\1:p' "$I/Importer.csproj"); O="$R/dist/RefluxImporter-$V"
rm -rf "$O" "$O.zip"; mkdir -p "$O"
dotnet publish "$I/Importer.csproj" -c Release -o "$O" -p:UseAppHost=false -p:DebugType=none > "$R/dist/publish.log" || { tail "$R/dist/publish.log"; exit 1; }
WIN=""
while (( $# )); do case $1 in --astc-win) WIN="$2"; shift 2;; --ispc) cp "$2" "$O/libispc_texcomp.dylib"; shift 2;; --ispc-win) cp "$2" "$O/ispc_texcomp.dll"; shift 2;; *) echo "unknown $1"; exit 1;; esac; done
[[ -f "$WIN" ]] || { echo "give --astc-win <reflux_astc.dll> (from the native-libs workflow)"; exit 1; }
cp "$WIN" "$O/reflux_astc.dll"
"$R/native/build.sh" mac "$O" > /dev/null
cp "$R/native/astcenc/LICENSE.txt" "$O/LICENSE-astc-encoder.txt"
cp "$R/README.md" "$R/THIRD_PARTY_NOTICES.md" "$O/"
printf '#!/bin/sh\ncd "$(dirname "$0")" && exec dotnet RefluxImporter.dll "$@"\n' > "$O/RefluxImporter.command"; chmod +x "$O/RefluxImporter.command"
printf '@echo off\r\ncd /d "%%~dp0"\r\ndotnet RefluxImporter.dll %%*\r\npause\r\n' > "$O/RefluxImporter.bat"
(cd "$R/dist" && zip -qr "RefluxImporter-$V.zip" "RefluxImporter-$V"); rm -rf "$O" "$R/dist/publish.log"
echo "$R/dist/RefluxImporter-$V.zip ($(du -h "$R/dist/RefluxImporter-$V.zip" | cut -f1))"
