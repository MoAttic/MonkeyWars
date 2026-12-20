#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the Android game APK with the SDK/NDK only: cmake + ninja for the native libraries, then Shimmy's packaging
# (packaging/android/apk.cmake over cmake/ShimmyAndroidApk.cmake) for the single game APK with first-run setup.
# MonkeyWars carries no Java and no manifest: Shimmy owns the launcher, first-run setup, crash report and SDL game
# Activities. libmwinstaller.so holds the N64 ROM callbacks (code/sys/android/android_installer_jni.c) and libmain.so
# the game.
#
#   ANDROID_HOME   SDK root (platforms;android-35, build-tools, ndk;29.0.14206865)   required
#   The native libraries are built by Clang 23 and lld 23 (tools/ci/install-llvm.sh, first on PATH) against the NDK r29
#   sysroot (cmake/toolchains/android-ndk.cmake). The NDK's bundled Clang and the host GCC are never used.
#   RAGE_DEPS_DIR  shared dependency sources (optional). When set the configure is offline against it.
#   --out DIR      output directory                                                default <repo>/build/android
#   NATIVE_BASE    native build trees are <NATIVE_BASE>-<abi>                       default $OUT/native
#   --abis LIST    the native builds the APK carries, default "arm64-v8a x86_64"
#   RAGE_PROFILE   ON builds a Tracy capture library (OFF by default)
#   --sign MODE    debug (default, a throwaway key) or release
#   --version V    the package version, required for release
#   --native-only  build libmain.so, libSDL3.so, libmwinstaller.so, monkeywars_glow_icon.png, fast3d-shaders.o2r and
#                  native-shadow-licenses for the requested ABIs, copy SDL's Java sources into <native>-<abi>/sdl3-java
#                  and the pinned Shimmy cmake/ and android/ folders into <native>-<abi>/shimmy, and exit
#   --package-only skip cmake and ninja: package the APK from the native-<abi> directories --native-only runs left
#   RAGE_ANDROID_KEY_DIR  release only: a directory holding keystore.jks, alias, storepass and keypass
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=$root/build/android
abis="arm64-v8a x86_64"
sign=debug
version=
mode=full
usage="usage: packaging/android/build.sh [--out DIR] [--abis LIST] [--sign debug|release] [--version V] [--native-only|--package-only]"
while [ "$#" -gt 0 ]; do
    case "$1" in
        --native-only|--package-only)
            [ "$mode" = full ] || { echo "$usage" >&2; exit 2; }
            mode=${1#--}
            mode=${mode%-only}
            shift
            continue
            ;;
    esac
    [ "$#" -ge 2 ] || { echo "$usage" >&2; exit 2; }
    case "$1" in
        --out) out=$2 ;;
        --abis) abis=$2 ;;
        --sign) sign=$2 ;;
        --version) version=$2 ;;
        *) echo "$usage" >&2; exit 2 ;;
    esac
    shift 2
done
case "$sign" in
    debug) ;;
    release)
        [ -n "$version" ] || { echo "--sign release needs --version" >&2; exit 2; }
        ;;
    *) echo "$usage" >&2; exit 2 ;;
esac
case "$version" in */*|*" "*) echo "--version must be a plain version string" >&2; exit 2 ;; esac
key_dir=
if [ "$sign" = release ]; then
    key_dir=${RAGE_ANDROID_KEY_DIR:?--sign release needs RAGE_ANDROID_KEY_DIR (a directory fetched by tools/ci/android_signing.sh)}
    for f in keystore.jks alias storepass keypass; do
        [ -s "$key_dir/$f" ] || { echo "release key file missing or empty: $f" >&2; exit 2; }
    done
fi
sdk=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK root}
ndk_revision=29.0.14206865
llvm_major=23
ndk=${ANDROID_NDK_HOME:-$sdk/ndk/$ndk_revision}
export ANDROID_NDK_HOME=$ndk
grep -qx "Pkg.Revision = $ndk_revision" "$ndk/source.properties" 2>/dev/null ||
    { echo "Android builds need NDK $ndk_revision: $ndk is another revision or missing" >&2; exit 2; }
clang_bin=$(command -v clang || true)
[ -n "$clang_bin" ] || { echo "clang $llvm_major is not on PATH: run tools/ci/install-llvm.sh" >&2; exit 2; }
llvm_bin=$(dirname "$(readlink -f "$clang_bin")")
"$clang_bin" --version | grep -q "clang version $llvm_major\." ||
    { echo "Android builds need clang $llvm_major: $clang_bin is another release" >&2; exit 2; }
read -r -a abi_list <<< "$abis"
[ "${#abi_list[@]}" -gt 0 ] || { echo "ABIS must name at least one Android ABI" >&2; exit 2; }
seen=" "
for abi in "${abi_list[@]}"; do
    case "$abi" in x86|armeabi-v7a|x86_64|arm64-v8a) ;; *) echo "Unsupported Android ABI: $abi" >&2; exit 2 ;; esac
    case "$seen" in *" $abi "*) echo "Duplicate Android ABI: $abi" >&2; exit 2 ;; esac
    seen="$seen$abi "
done
jobs=
[ "$mode" = package ] || jobs=${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}
profile=${RAGE_PROFILE:-OFF}
case "$profile" in ON|OFF) ;; *) echo "RAGE_PROFILE must be ON or OFF" >&2; exit 2 ;; esac
native=${NATIVE_BASE:-$out/native}
mkdir -p "$out"

if [ "$mode" != package ]; then
    for abi in "${abi_list[@]}"; do
        case $abi in
            x86|armeabi-v7a)
                game=(-DRAGE_N64COMPAT_M32=ON -DRAGE_DECOMP_SRC=ON -DRAGE_DECOMP_TRACE=OFF
                    -DRAGE_INSTALL_TEST=OFF -DRAGE_DECOMP_ROM=) ;;
            *)
                game=(-DRAGE_N64COMPAT_M32=OFF -DRAGE_DECOMP_SRC=ON -DRAGE_NO_SDK_AUDIO=ON
                    -DRAGE_NATIVE_RELEASE_AUDIO=ON -DRAGE_DEBUG_SWITCHES=OFF -DRAGE_DECOMP_TRACE=OFF -DRAGE_INSTALL_TEST=OFF
                    -DRAGE_DECOMP_ROM=) ;;
        esac
        configure=(cmake -S "$root" -B "$native-$abi" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
            -DRAGE_ANDROID=ON -DRAGE_LINKER=lld -DRAGE_THIN_LTO=ON -DRAGE_PROFILE="$profile" -DCMAKE_TOOLCHAIN_FILE="$root/cmake/toolchains/android-ndk.cmake"
            -DANDROID_NDK="$ndk" -DRAGE_LLVM_BIN_DIR="$llvm_bin" -DANDROID_ABI="$abi" "-DRAGE_DEPS_DIR=${RAGE_DEPS_DIR:-}" "${game[@]}")
        if [ -n "${RAGE_DEPS_DIR:-}" ]; then
            case "${RAGE_DEPS_OFFLINE:-1}" in
                0|OFF|off|false|FALSE) configure+=(-DRAGE_DEPS_OFFLINE=OFF) ;;
                *) configure+=(-DRAGE_DEPS_OFFLINE=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON) ;;
            esac
        fi
        "${configure[@]}"
        nice cmake --build "$native-$abi" -j"$jobs" --target main mwinstaller
        # What --package-only needs on another machine travels in the native tree.
        sdl_src=$(cat "$native-$abi/sdl3-source-dir.txt")
        shimmy_src=$(cat "$native-$abi/shimmy-source-dir.txt")
        [ -d "$sdl_src/android-project/app/src/main/java" ] || { echo "SDL3 sources not found ($sdl_src)" >&2; exit 1; }
        [ -f "$shimmy_src/cmake/ShimmyAndroidApk.cmake" ] || { echo "Shimmy not found ($shimmy_src)" >&2; exit 1; }
        rm -rf "$native-$abi/sdl3-java" "$native-$abi/shimmy"
        mkdir -p "$native-$abi/sdl3-java" "$native-$abi/shimmy"
        cp -R "$sdl_src/android-project/app/src/main/java/." "$native-$abi/sdl3-java/"
        cp -R "$shimmy_src/cmake" "$shimmy_src/android" "$native-$abi/shimmy/"
        [ ! -d "$shimmy_src/assets" ] || cp -R "$shimmy_src/assets" "$native-$abi/shimmy/"
        cp "$(find "$native-$abi" -name libSDL3.so -not -path "$native-$abi/libSDL3.so" | head -1)" "$native-$abi/libSDL3.so"
    done
fi
[ "$mode" != native ] || exit 0

case $sign in
    release) apk=$out/MonkeyWars-$version-android-universal.apk ;;
    debug) apk=$out/MonkeyWars-debug.apk ;;
esac
abi_arg=$(IFS=';'; printf '%s' "${abi_list[*]}")
cmake -DNATIVE_BASE="$native" -DABIS="$abi_arg" -DOUT="$apk" \
    -DVERSION="${version:-$(sed -n 's/^project([A-Za-z]* VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")}" \
    -DSIGN="$sign" -DKEY_DIR="$key_dir" \
    -DSTRIP="$llvm_bin/llvm-strip" \
    -P "$root/packaging/android/apk.cmake"
ls -l "$apk"
