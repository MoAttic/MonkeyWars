#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Android packaging tests. MonkeyWars holds no Java: Shimmy's Activities, APK builder and signer are tested in Shimmy,
# and packaging/android/build.sh hands the APK to Shimmy's shimmy_android_apk.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
sh "$HERE/test_build.sh"
