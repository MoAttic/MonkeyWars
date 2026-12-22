#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Checks that one LLVM major (23) and one Android NDK revision are named the same way everywhere, that no GCC or MSVC
# preset or install is left, and that every workflow job that builds installs LLVM 23 first.
# Usage: sh tools/ci/test_release_workflow.sh
set -eu
cd "$(dirname "$0")/../.."
fail=0
bad() { echo "release-workflow: $*" >&2; fail=1; }
need() { grep -Eq -- "$2" "$1" || bad "$1: missing $3"; }
refuse() { if grep -Eq -- "$2" "$1"; then bad "$1: $3"; fi; }

# The pinned LLVM major.
need CMakeLists.txt 'set\(RAGE_REQUIRED_CLANG_MAJOR 23\)' 'RAGE_REQUIRED_CLANG_MAJOR 23'
need CMakeLists.txt 'FATAL_ERROR "MonkeyWars builds only with Clang' 'the fatal error for another compiler'
need CMakeLists.txt 'rage_compiler_id STREQUAL "Clang"' 'the Clang identity check'
need CMakeLists.txt 'rage_compiler_major STREQUAL RAGE_REQUIRED_CLANG_MAJOR' 'the major version check'
need tools/ci/install-llvm.sh '^version=23$' 'version=23'
need tools/ci/require-llvm.sh '^RAGE_LLVM_MAJOR=23$' 'RAGE_LLVM_MAJOR=23'
need tools/ci/ci.sh 'require-llvm\.sh' 'the require-llvm.sh check'
need tools/ci/android.sh 'require-llvm\.sh' 'the require-llvm.sh check'
need packaging/android/build.sh '^llvm_major=23$' 'llvm_major=23'
need cmake/toolchains/android-ndk.cmake 'set\(RAGE_ANDROID_LLVM_MAJOR 23\)' 'RAGE_ANDROID_LLVM_MAJOR 23'

# One NDK revision.
ndk=29.0.14206865
need packaging/android/build.sh "^ndk_revision=$ndk\$" "ndk_revision=$ndk"
need cmake/toolchains/android-ndk.cmake "set\(RAGE_ANDROID_NDK_REVISION $ndk\)" "RAGE_ANDROID_NDK_REVISION $ndk"
for f in tools/ci/android.sh .github/workflows/release.yml; do
    other=$(grep -Eo 'ndk[;/][0-9]+\.[0-9]+\.[0-9]+' "$f" | grep -v "$ndk" || true)
    [ -z "$other" ] || bad "$f: another NDK revision: $other"
done
refuse cmake/toolchains/android-ndk.cmake 'toolchains/llvm/prebuilt/[^"]*/bin/clang' 'the NDK bundled clang'
refuse packaging/android/build.sh 'prebuilt/linux-x86_64/bin' 'a tool taken from the NDK'

# No GCC or MSVC compiler anywhere.
refuse CMakePresets.json 'gcc|msvc|"cl"|macos' 'a GCC, MSVC or macOS preset'
if ! command -v jq > /dev/null 2>&1; then
    bad "jq is needed to read CMakePresets.json"
else
    compilers=$(jq -r '.configurePresets[].cacheVariables.CMAKE_C_COMPILER // empty' CMakePresets.json | sort -u)
    [ "$compilers" = clang ] || bad "CMakePresets.json: C compilers other than clang: $compilers"
    for preset in linux-x86_64-release linux-i386-release android-arm64-release android-armv7-release \
        android-x86_64-release android-x86-release windows-x86_64-release windows-i686-release; do
        jq -e --arg p "$preset" '.configurePresets[] | select(.name == $p)' CMakePresets.json > /dev/null ||
            bad "CMakePresets.json: no preset $preset"
    done
fi
refuse cmake/game.cmake 'RAGE_ANDROID_UNIT_GCC|RAGE_HOST_GCC' 'a host GCC variable'
refuse cmake/game.cmake 'find_program\([A-Za-z_]+ gcc' 'a find_program for gcc'
refuse cmake/host_tool.cmake 'NAMES[^)]*(^| )(cc|gcc)( |$)' 'a cc or gcc host tool compiler'
refuse cmake/tools/release_audit.c '"--defined-only", "--"' 'a "--" before the path (llvm-nm 23 rejects it)'
need cmake/toolchains/android-ndk.cmake '-Qunused-arguments' 'the unused argument guard'
for f in .github/workflows/ci.yml .github/workflows/release.yml; do
    refuse "$f" '(^|[ ])(gcc|g\+\+|gcc-multilib|g\+\+-multilib|build-essential)([ \\]|$)' 'a GCC compiler install'
    refuse "$f" 'need="\$need g(cc|\+\+)"' 'a GCC compiler install'
done
# Only the mingw-w64 runtime packages (64-bit and 32-bit) may carry a gcc name.
mingw=$(grep -Eo '(gcc|g\+\+)-mingw-w64[a-z0-9-]*' .github/workflows/release.yml | sort -u | tr '\n' ' ')
[ "$mingw" = 'g++-mingw-w64-i686 g++-mingw-w64-x86-64 gcc-mingw-w64-i686 gcc-mingw-w64-x86-64 ' ] || bad "release.yml: mingw-w64 packages are: $mingw"

# Every job that builds installs LLVM 23 through the one script, before it builds.
need .github/workflows/ci.yml 'sh tools/ci/install-llvm\.sh$' 'install-llvm.sh in ci.yml'
for job in build-linux build-linux-i386 build-windows build-windows-x86 build-android-abi package-android; do
    block=$(awk -v j="  $job:" '$0 == j { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit } on { print }' .github/workflows/release.yml)
    [ -n "$block" ] || { bad "release.yml: no job $job"; continue; }
    printf '%s\n' "$block" | grep -q 'sh tools/ci/install-llvm\.sh$' || bad "release.yml: job $job does not run tools/ci/install-llvm.sh"
done
refuse .github/workflows/release.yml 'LLVM_VERSION|install-llvm\.sh +[0-9]' 'an LLVM version other than the pin'

# The configure refuses another compiler (needs a non-Clang compiler on the box).
if command -v gcc > /dev/null 2>&1; then
    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
    if cmake -S . -B "$tmp/b" -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ > "$tmp/out" 2>&1; then
        bad "configure accepted gcc"
    else
        grep -q 'MonkeyWars builds only with Clang 23' "$tmp/out" || bad "configure with gcc failed for another reason"
    fi
fi
[ "$fail" = 0 ] || exit 1
echo "release-workflow: ok"
