#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Shared adb steps for tools/android/{emu,phone}.sh. The caller runs `set -eu`, defines two transport functions:
#   adb_run <adb args...>    run adb (locally or on the emulator host)
#   adb_shot <out.png>       screencap to a local file
# and sets OUT (evidence dir). APK_SRC is the local APK; APK_ARG what `adb install` is given.
ALPHA=${RIG_ALPHA:?set RIG_ALPHA to the alpha evidence root}
repo=$(cd "$(dirname "$0")/../.." && pwd)
APK_SRC=${APK:-$repo/build/android/MonkeyWars-debug.apk}

say() { printf '%s\n' "$*"; }
die() { printf '%s\n' "$1" >&2; exit "${2:-1}"; }
# One line of adb shell output without carriage returns; fails when adb fails.
adb_line() { line=$(adb_run shell "$@") || return; printf '%s\n' "$line" | tr -d '\r'; }

# check: the device facts; writes $OUT/abilist.txt
do_check() {
  mkdir -p "$OUT"
  abi=$(adb_line getprop ro.product.cpu.abilist)
  ver=$(adb_line getprop ro.build.version.release); sdk=$(adb_line getprop ro.build.version.sdk)
  size=$(adb_line wm size); size=$(say "$size" | tail -n 1)
  { say "ro.product.cpu.abilist=$abi"
    say "android=$ver (sdk $sdk)"; say "screen=${size#Physical size: }"; } | tee "$OUT/abilist.txt"
}

do_install() {
  [ -f "$APK_SRC" ] || die "install: no APK at $APK_SRC (build it with packaging/android/android_build.c)" 2
  adb_run install -r "${APK_ARG:-$APK_SRC}"
}

# shot: screencap to $OUT/title.png (the user picks the ROM on the device; we never push one)
do_shot() {
  mkdir -p "$OUT"
  adb_shot "$OUT/title.png"; say "$OUT/title.png"
}
