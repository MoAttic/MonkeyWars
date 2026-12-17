#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# T8, the owner's phone over Wi-Fi adb, run on the rig (adb from the Android SDK). Evidence per run:
#   $RIG_ALPHA/android/phone/<stamp>/{abilist.txt, iface.log, title.png}
# Usage: phone.sh [--dry-run | --check] pair IP:PAIRPORT CODE | connect IP:CONNECTPORT | check | install [--shell-only] | iface | shot
# Owner steps (Settings > Developer options > Wireless debugging; "Pair device with pairing code" shows IP:PORT and a code,
# the main Wireless debugging screen shows a different IP:PORT):
#   tools/android/phone.sh pair IP:PAIRPORT CODE && tools/android/phone.sh connect IP:CONNECTPORT && tools/android/phone.sh check
#   tools/android/phone.sh install && tools/android/phone.sh iface    (then pick the ROM in the app; then) tools/android/phone.sh shot
# The ROM is never pushed: the app's system file picker is how it gets on the phone.
. "$(dirname "$0")/lib.sh"
ADB=${ADB:-${ANDROID_HOME:?set ANDROID_HOME to the Android SDK root, or ADB}/platform-tools/adb}
root=$ALPHA/android/phone
DRY=0
[ "$1" = --dry-run ] && { DRY=1; shift; }
[ "$1" = --check ] && { DRY=1; shift; set -- check "$@"; }
cmd=$1; [ $# -gt 0 ] && shift

serial_file=$root/serial
if [ -z "$ANDROID_SERIAL" ] && [ -f "$serial_file" ]; then ANDROID_SERIAL=$(cat "$serial_file"); fi
export ANDROID_SERIAL
adb_run() { "$ADB" "$@"; }
adb_put() { "$ADB" push "$1/." "$2" > /dev/null; }
adb_shot() { "$ADB" exec-out screencap -p > "$1"; }

# a "check" starts a new evidence dir; the other steps append to the latest one
stamp=$(date +%Y%m%d-%H%M%S)
if [ "$cmd" = check ] || [ ! -f "$root/latest" ]; then OUT=$root/$stamp; else OUT=$(cat "$root/latest"); fi
[ "$DRY" = 1 ] && OUT=$root/dry-run
note_latest() { [ "$DRY" = 1 ] || { mkdir -p "$root"; echo "$OUT" > "$root/latest"; }; }

case "$cmd" in
  pair)    [ $# -eq 2 ] || die "usage: phone.sh pair IP:PAIRPORT CODE" 2; A pair "$1" "$2" ;;
  connect) [ $# -eq 1 ] || die "usage: phone.sh connect IP:CONNECTPORT" 2
           A connect "$1"; [ "$DRY" = 1 ] || { mkdir -p "$root"; echo "$1" > "$serial_file"; } ;;
  check)   note_latest; do_check ;;
  install) do_install "$@" ;;
  iface)   note_latest; do_iface ;;
  shot)    note_latest; do_shot ;;
  *) die "usage: phone.sh [--dry-run] pair IP:PORT CODE | connect IP:PORT | check | install [--shell-only] | iface | shot" 2 ;;
esac
