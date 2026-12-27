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
need tools/ci/requirements.txt '^llvm toolchain llvm=23$' 'llvm toolchain llvm=23'
need tools/ci/ci.sh 'require-llvm\.sh' 'the require-llvm.sh check'
need tools/ci/android.sh 'require-llvm\.sh' 'the require-llvm.sh check'
need packaging/android/android_build.c '^#define LLVM_MAJOR "23"$' 'LLVM_MAJOR 23'
need cmake/toolchains/android-ndk.cmake 'set\(RAGE_ANDROID_LLVM_MAJOR 23\)' 'RAGE_ANDROID_LLVM_MAJOR 23'

# One NDK revision.
ndk=29.0.14206865
need packaging/android/android_build.c "^#define NDK_REVISION \"$ndk\"\$" "NDK_REVISION $ndk"
need cmake/toolchains/android-ndk.cmake "set\(RAGE_ANDROID_NDK_REVISION $ndk\)" "RAGE_ANDROID_NDK_REVISION $ndk"
need tools/ci/requirements.txt "^android toolchain android-ndk=$ndk\$" "android toolchain android-ndk=$ndk"
for f in tools/ci/android.sh .github/workflows/release.yml; do
    other=$(grep -Eo 'ndk[;/][0-9]+\.[0-9]+\.[0-9]+' "$f" | grep -v "$ndk" || true)
    [ -z "$other" ] || bad "$f: another NDK revision: $other"
done
refuse cmake/toolchains/android-ndk.cmake 'toolchains/llvm/prebuilt/[^"]*/bin/clang' 'the NDK bundled clang'
refuse packaging/android/android_build.c 'prebuilt/linux-x86_64/bin' 'a tool taken from the NDK'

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
for f in .github/workflows/ci.yml .github/workflows/release.yml tools/ci/requirements.txt tools/ci/install-smoke.sh; do
    refuse "$f" '(^|[ ])(gcc|g\+\+|gcc-multilib|g\+\+-multilib|build-essential)([ \\]|$)' 'a GCC compiler install'
    refuse "$f" 'need="\$need g(cc|\+\+)"' 'a GCC compiler install'
done
# Only the mingw-w64 runtime packages (64-bit and 32-bit) may carry a gcc name.
mingw=$(grep -Eo '(gcc|g\+\+)-mingw-w64[a-z0-9-]*' tools/ci/requirements.txt | sort -u | tr '\n' ' ')
[ "$mingw" = 'g++-mingw-w64-i686 g++-mingw-w64-x86-64 gcc-mingw-w64-i686 gcc-mingw-w64-x86-64 ' ] || bad "tools/ci/requirements.txt: mingw-w64 packages are: $mingw"

# Every job that builds installs LLVM 23 through the one script, before it builds.
need .github/workflows/ci.yml 'sh tools/ci/install-llvm\.sh$' 'install-llvm.sh in ci.yml'
for job in build-linux build-linux-i386 build-windows build-windows-x86 build-android-abi package-android; do
    block=$(awk -v j="  $job:" '$0 == j { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit } on { print }' .github/workflows/release.yml)
    [ -n "$block" ] || { bad "release.yml: no job $job"; continue; }
    printf '%s\n' "$block" | grep -q 'sh tools/ci/install-llvm\.sh$' || bad "release.yml: job $job does not run tools/ci/install-llvm.sh"
done
refuse .github/workflows/release.yml 'LLVM_VERSION|install-llvm\.sh +[0-9]' 'an LLVM version other than the pin'

# The unit tests of the 64-bit Linux job run clang-tidy.
awk '/^  build-linux:$/ { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit } on' .github/workflows/release.yml |
    grep -q 'requirements\.sh llvm ci' || bad "release.yml: job build-linux does not install clang-tidy"

# A newer push waits behind the running release and never cancels it or one already waiting.
need .github/workflows/release.yml '^  cancel-in-progress: false$' 'cancel-in-progress: false'
need .github/workflows/release.yml '^  queue: max$' 'the queue of every waiting release'

# Releases run on GitHub. Another server has no runner for these jobs and must skip them, not leave them waiting.
awk '/^  prepare:$/ { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit } on' .github/workflows/release.yml |
    grep -q "^    if: github\.server_url == 'https://github\.com'\$" || bad "release.yml: job prepare is not limited to github.com"

# Only the pinned, checksummed GitHub CLI verifies and publishes: the gh of Debian trixie cannot verify attestations.
release_job=$(awk '/^  release:$/ { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit } on' .github/workflows/release.yml)
for line in 'GH_CLI_SHA256: [0-9a-f]{64}$' 'sha256sum --strict -c -$' 'gh attestation verify --help'; do
    printf '%s\n' "$release_job" | grep -Eq -- "$line" || bad "release.yml: job release lacks $line"
done
refuse tools/ci/requirements.txt '^publish apt gh( |$)' 'the Debian gh in the publish role'

# A push to main publishes the rolling nightly as a prerelease, and only nightly tags are prereleases.
need .github/workflows/release.yml '^    branches: \[main\]$' 'the main push trigger'
need .github/workflows/release.yml 'release_tag="nightly"' 'the nightly tag of a main push'
need .github/workflows/release.yml 'git rev-list --count HEAD' 'the commit count of the nightly version'
need .github/workflows/release.yml '^  GIT_CONFIG_KEY_0: safe\.directory$' 'the safe.directory setting of the job containers'
need .github/workflows/release.yml 'kind=\(--prerelease --latest=false\)' 'the prerelease publish flags'
need .github/workflows/release.yml 'gh release delete nightly --yes --cleanup-tag' 'the replacement of the last nightly'
for pair in nightly:true nightly-20260101:true v1.2.3:false v1.2.3-beta.1:false; do
    tag=${pair%:*}
    got=$(sh tools/ci/release_names.sh prerelease "$tag") || got=refused
    [ "$got" = "${pair#*:}" ] || bad "release_names.sh: prerelease $tag is $got, not ${pair#*:}"
done

# Debian trixie only: every job of ci.yml, release.yml and wiki.yml runs in a debian:trixie container, with no Ubuntu
# container image and no sudo.
for wf in .github/workflows/ci.yml .github/workflows/release.yml .github/workflows/wiki.yml; do
    jobs=$(awk '/^jobs:$/ { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { sub(/^  /, ""); sub(/:$/, ""); print }' "$wf")
    [ -n "$jobs" ] || { bad "$wf: no jobs"; continue; }
    for job in $jobs; do
        image=$(awk -v j="  $job:" '$0 == j { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit }
            on && /^    container:$/ { c = 1; next } on && c && /^      image:/ { print $2; exit }
            on && c && !/^      / { c = 0 }' "$wf")
        [ "$image" = debian:trixie ] || bad "$wf: job $job container image is '${image:-none}', not debian:trixie"
    done
    count=$(printf '%s\n' "$jobs" | grep -c .)
    containers=$(grep -c '^      image: debian:trixie$' "$wf" || true)
    [ "$count" = "$containers" ] || bad "$wf: $count jobs but $containers debian:trixie containers"
    refuse "$wf" '(image|container):[[:space:]]*ubuntu|ubuntu:[0-9]' 'an Ubuntu container'
    refuse "$wf" '(^|[^a-z-])sudo ' 'sudo (the jobs run as root in the container)'
done
for f in tools/ci/install-llvm.sh tools/ci/install-smoke.sh tools/ci/windows-i686.sh tools/ci/windows-x64.sh \
    tools/ci/android-sdk.sh tools/ci/requirements.txt tools/ci/requirements.sh docs/Building.md; do
    refuse "$f" '[Uu]buntu' 'an Ubuntu reference'
done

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
