#!/bin/bash
# Builds what Reflux Player for Android needs to make the pack on the phone: the importer as a native library
# (libRefluxImporter.so, .NET NativeAOT for linux-bionic-arm64), the picture encoder and the film library.
#   tools/build_android.sh <out folder>
# Needs the Android NDK (ANDROID_NDK_HOME, or the newest in ~/Library/Android/sdk/ndk) and the .NET 10 SDK.
set -e; cd "$(dirname "$0")/.."; OUT="$(mkdir -p "${1:?out folder}" && cd "$1" && pwd)"
NDK="${ANDROID_NDK_HOME:-$(ls -d "$HOME"/Library/Android/sdk/ndk/* | tail -1)}"; TC="$NDK/toolchains/llvm/prebuilt/darwin-x86_64"
native/build.sh android "$OUT"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
PATH="$TC/bin:$PATH" dotnet publish Importer -c Release -r linux-bionic-arm64 -p:PublishAot=true -p:NativeLib=Shared \
  -p:DisableUnsupportedError=true -p:PublishAotUsingRuntimePack=true -p:TrimMode=partial -p:SysRoot="$TC/sysroot" \
  -p:CppCompilerAndLinker="$TC/bin/aarch64-linux-android29-clang" -p:ObjCopyName="$TC/bin/llvm-objcopy" \
  -p:LinkerFlavor=lld -p:StripSymbols=true -o "$W" > "$W.log" 2>&1 || { grep -E "error" "$W.log" | head -20; exit 1; }
cp "$W/RefluxImporter.so" "$OUT/libRefluxImporter.so"
ls -la "$OUT"
