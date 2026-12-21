#!/bin/bash
# Builds the picture encoder library (and, for Android, the film library reflux_video.c): build.sh mac|ios|android <out folder> (Windows: .github/workflows/native-libs.yml)
set -e; cd "$(dirname "$0")"; OUT="${2:?out folder}"; mkdir -p "$OUT"
SRC=(reflux_astc.cpp $(ls astcenc/Source/astcenc_*.cpp))
DEF=(-DASTCENC_NEON=1 -DASTCENC_SVE=0 -DASTCENC_SSE=0 -DASTCENC_AVX=0 -DASTCENC_POPCNT=0 -DASTCENC_F16C=0 -DNDEBUG)
FLAGS=(-O3 -std=c++17 -fPIC -shared -fvisibility=hidden "${DEF[@]}")
case "$1" in
  mac) clang++ -arch arm64 -mmacosx-version-min=12.0 "${FLAGS[@]}" "${SRC[@]}" -o "$OUT/libreflux_astc.dylib" ;;
  android)
    NDK="${ANDROID_NDK_HOME:-$(ls -d "$HOME"/Library/Android/sdk/ndk/* | tail -1)}"
    CXX="$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android29-clang++"
    "$CXX" "${FLAGS[@]}" -static-libstdc++ -Wl,-z,max-page-size=16384 "${SRC[@]}" -o "$OUT/libreflux_astc.so"
    "$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/llvm-strip" "$OUT/libreflux_astc.so"
    # films with Android's own codecs (Android 9+ for the NDK media functions used)
    "${CXX%++}" -O2 -fPIC -shared -fvisibility=hidden -Wall -Wl,-z,max-page-size=16384 reflux_video.c -lmediandk -llog -o "$OUT/libreflux_video.so"
    "$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/llvm-strip" "$OUT/libreflux_video.so" ;;
  ios) # for the iOS app's own importer (tools/build_ios.sh)
    clang++ -target arm64-apple-ios15.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" "${FLAGS[@]}" "${SRC[@]}" -install_name @rpath/libreflux_astc.dylib -o "$OUT/libreflux_astc.dylib"
    strip -x "$OUT/libreflux_astc.dylib" ;;
  *) echo "mac, ios or android"; exit 1 ;;
esac
