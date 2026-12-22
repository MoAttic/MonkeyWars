#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# android job: SDK/NDK r29 sysroot (installed into ANDROID_HOME when missing) with the Clang 23 and lld 23 of tools/ci/install-llvm.sh, the APK from packaging/android/build.sh
# (android/build.sh until the format move), 16 KiB zipalign check, and the signed copy in $CI_OUT/android.
# CI_ANDROID_ABIS: ABIs to build. Default carries both 64-bit and 32-bit Android (arm64-v8a, armeabi-v7a, x86_64, x86).
#
# A release tag build (RAGE_PACKAGE_VERSION set) is signed with the permanent release key, read from Secrets by
# tools/ci/android_signing.sh into a 0700 directory that a trap wipes and deletes on every exit. It writes
# the hosted installer MonkeyWars-$RAGE_PACKAGE_VERSION-android-universal.apk and SHA256SUMS, after zipalign -c -P 16
# and apksigner verify. When Secrets explicitly holds no release key (exit 3 of android_signing.sh) the build is
# MonkeyWars-VERSION-android-universal-testkey.apk instead: signed with a throwaway key, never named like a release
# asset and never in SHA256SUMS, so no release step attaches it. Any other Secrets failure stops the build.
# Without RAGE_PACKAGE_VERSION the build is the throwaway-key development APK named with the commit.
# $CI_OUT/android/stages.tsv records the wall seconds of each stage of this script.
set -eu
. "$(dirname "$0")/common.sh"
out=$CI_OUT/android
mkdir -p "$out"
printf 'stage\twall_s\n' > "$out/stages.tsv"

# stage NAME COMMAND...: run COMMAND, append its wall seconds to stages.tsv (also when it fails), keep its status.
stage() {
    stage_name=$1
    shift
    stage_start=$(date +%s.%N)
    if "$@"; then stage_status=0; else stage_status=$?; fi
    awk -v n="$stage_name" -v a="$stage_start" -v b="$(date +%s.%N)" 'BEGIN { printf "%s\t%.3f\n", n, b - a }' >> "$out/stages.tsv"
    return "$stage_status"
}

keydir=
cleanup() {
    status=$?
    trap - EXIT
    if [ -n "$keydir" ]; then
        sh tools/ci/android_signing.sh wipe "$keydir" || status=1
    fi
    exit "$status"
}
trap cleanup EXIT
trap 'exit 143' HUP INT TERM

export ANDROID_HOME=${ANDROID_HOME:-$HOME/android-sdk}
abis=${CI_ANDROID_ABIS:-arm64-v8a armeabi-v7a x86_64 x86}

install_sdk() {
    if [ ! -x "$ANDROID_HOME/build-tools/35.0.0/apksigner" ] || [ ! -d "$ANDROID_HOME/ndk/29.0.14206865" ]; then
        sm=$(ls "$ANDROID_HOME"/cmdline-tools/*/bin/sdkmanager 2>/dev/null | head -1 || true)
        [ -n "$sm" ] || sm=$(command -v sdkmanager || true)
        if [ -z "$sm" ]; then
            mkdir -p "$ANDROID_HOME/cmdline-tools"
            curl -fsSL -o "$CI_OUT/cmdline-tools.zip" https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip
            unzip -q "$CI_OUT/cmdline-tools.zip" -d "$ANDROID_HOME/cmdline-tools"
            mv "$ANDROID_HOME/cmdline-tools/cmdline-tools" "$ANDROID_HOME/cmdline-tools/latest"
            sm=$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager
        fi
        yes | "$sm" --sdk_root="$ANDROID_HOME" --licenses >/dev/null || true
        "$sm" --sdk_root="$ANDROID_HOME" "platforms;android-35" "build-tools;35.0.0" "ndk;29.0.14206865" >/dev/null
    fi
}
stage sdk install_sdk
# The same Clang 23, lld 23 and llvm-ar 23 as Linux and Windows build Android against the NDK r29 sysroot.
. tools/ci/require-llvm.sh
stage apk-tests sh packaging/android/tests/run_tests.sh
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/29.0.14206865
bt=$ANDROID_HOME/build-tools/35.0.0

build=packaging/android/build.sh
[ -f "$build" ] || build=android/build.sh

sign=debug
version=
if [ -n "${RAGE_PACKAGE_VERSION:-}" ]; then
    version=$RAGE_PACKAGE_VERSION
    if [ -n "${RAGE_ANDROID_KEY_DIR:-}" ]; then
        for f in keystore.jks alias storepass keypass; do
            [ -s "$RAGE_ANDROID_KEY_DIR/$f" ] || {
                echo "android: release key file missing or empty in RAGE_ANDROID_KEY_DIR: $f" >&2
                exit 1
            }
        done
        sign=release
    else
        keydir=$(mktemp -d -p "$CI_OUT" android-key.XXXXXX)
        chmod 700 "$keydir"
        key_status=0
        stage key-fetch sh tools/ci/android_signing.sh fetch "$keydir" || key_status=$?
        case $key_status in
            0) sign=release ;;
            3)
                sign=testkey
                echo "android: Secrets holds no Android release key: building a throwaway-key apk that no release will attach" >&2
                ;;
            *) echo "android: the release key could not be read from Secrets (status $key_status), stopping" >&2; exit 1 ;;
        esac
    fi
else
    version=$(sed -n 's/^project([A-Za-z]* VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)+g$(git rev-parse --short=7 HEAD)
fi

if [ "$sign" = release ]; then
    [ -z "$keydir" ] || export RAGE_ANDROID_KEY_DIR=$keydir
    stage build "$build" --out "$out/build" --abis "$abis" --sign release --version "$version"
    final=$out/MonkeyWars-$version-android-universal.apk
    cp "$out/build/${final##*/}" "$final"
else
    stage build "$build" --out "$out/build" --abis "$abis" --version "$version"
    final=$out/MonkeyWars-$version-android-universal.apk
    [ "$sign" = debug ] || final=$out/MonkeyWars-$version-android-universal-testkey.apk
    cp "$out/build/MonkeyWars-debug.apk" "$final"
fi
stage zipalign "$bt/zipalign" -c -P 16 4 "$final"
if [ "$sign" = release ]; then
    stage apksigner-verify sh tools/ci/android_apk.sh verify "$final"
else
    stage apksigner-verify "$bt/apksigner" verify --verbose --print-certs "$final"
fi

if [ "$sign" = testkey ]; then
    echo "android: $final carries a throwaway key and has no SHA256SUMS entry" >&2
else
    (cd "$out" && sha256sum "${final##*/}" > SHA256SUMS && cat SHA256SUMS)
fi
cat "$out/stages.tsv"
