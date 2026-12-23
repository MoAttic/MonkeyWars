#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Install the pinned Android command line tools, then the platform, build tools and NDK the release build uses, into
# SDK_DIR on a clean Debian trixie container. Needs curl, unzip and a JDK (default-jdk-headless).
# Usage: sh tools/ci/android-sdk.sh SDK_DIR
set -eu
[ "$#" -eq 1 ] || { echo "usage: android-sdk.sh SDK_DIR" >&2; exit 2; }
sdk=$1
tools_zip=commandlinetools-linux-11076708_latest.zip
tools_sha256=2d2d50857e4eb553af5a6dc3ad507a17adf43d115264b1afc116f95c92e5e258
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
sdkm=$sdk/cmdline-tools/latest/bin/sdkmanager
if [ ! -x "$sdkm" ]; then
    curl -fsSL --retry 3 -o "$tmp/$tools_zip" "https://dl.google.com/android/repository/$tools_zip"
    echo "$tools_sha256  $tmp/$tools_zip" | sha256sum -c -
    mkdir -p "$sdk/cmdline-tools"
    unzip -q "$tmp/$tools_zip" -d "$tmp/unpacked"
    rm -rf -- "$sdk/cmdline-tools/latest"
    mv -- "$tmp/unpacked/cmdline-tools" "$sdk/cmdline-tools/latest"
fi
(yes || true) | "$sdkm" --sdk_root="$sdk" --licenses > /dev/null
"$sdkm" --sdk_root="$sdk" "platforms;android-35" "build-tools;35.0.0" "ndk;29.0.14206865"
