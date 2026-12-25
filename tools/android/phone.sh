#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A phone over Wi-Fi adb (adb from the Android SDK). Evidence per run:
#   $RIG_ALPHA/android/phone/<stamp>/{abilist.txt, title.png}
# Usage: phone.sh pair IP:PAIRPORT CODE | connect IP:CONNECTPORT | check | install | shot
# Steps on the phone (Settings > Developer options > Wireless debugging; "Pair device with pairing code" shows IP:PORT and a
# code, the main Wireless debugging screen shows a different IP:PORT):
#   tools/android/phone.sh pair IP:PAIRPORT CODE && tools/android/phone.sh connect IP:CONNECTPORT && tools/android/phone.sh check
#   tools/android/phone.sh install    (then pick the ROM in the app; then) tools/android/phone.sh shot
# The ROM is never pushed: the app's system file picker is how it gets on the phone.
set -eu
. "$(dirname "$0")/lib.sh"
ADB=${ADB:-${ANDROID_HOME:?set ANDROID_HOME to the Android SDK root, or ADB}/platform-tools/adb}
root=$ALPHA/android/phone
cmd=${1:-}; [ $# -gt 0 ] && shift

serial_file=$root/serial
if [ -z "${ANDROID_SERIAL:-}" ] && [ -f "$serial_file" ]; then ANDROID_SERIAL=$(cat "$serial_file"); fi
[ -z "${ANDROID_SERIAL:-}" ] || export ANDROID_SERIAL
adb_run() { "$ADB" "$@"; }
adb_shot() { "$ADB" exec-out screencap -p > "$1"; }

# a "check" starts a new evidence dir; the other steps append to the latest one
stamp=$(date +%Y%m%d-%H%M%S)
if [ "$cmd" = check ] || [ ! -f "$root/latest" ]; then OUT=$root/$stamp; else OUT=$(cat "$root/latest"); fi
note_latest() { mkdir -p "$root"; echo "$OUT" > "$root/latest"; }

# adb connect exits 0 when it could not connect, so its answer decides whether the serial is kept.
do_connect() {
  answer=$(adb_run connect "$1") || die "connect: adb failed" 2
  say "$answer"
  case $answer in "connected to "* | "already connected to "*) ;; *) die "connect: not connected to $1" 2 ;; esac
  mkdir -p "$root"; echo "$1" > "$serial_file"
}

case "$cmd" in
  pair)    [ $# -eq 2 ] || die "usage: phone.sh pair IP:PAIRPORT CODE" 2; adb_run pair "$1" "$2" ;;
  connect) [ $# -eq 1 ] || die "usage: phone.sh connect IP:CONNECTPORT" 2; do_connect "$1" ;;
  check)   note_latest; do_check ;;
  install) do_install ;;
  shot)    note_latest; do_shot ;;
  *) die "usage: phone.sh pair IP:PORT CODE | connect IP:PORT | check | install | shot" 2 ;;
esac
