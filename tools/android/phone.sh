#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A phone over Wi-Fi adb (adb from the Android SDK). Evidence per run:
#   $RIG_ALPHA/android/phone/<stamp>/{abilist.txt, title.png, profile/}
# Usage: phone.sh pair IP:PAIRPORT CODE | connect IP:CONNECTPORT | check | install | shot | profile SECONDS
# Steps on the phone (Settings > Developer options > Wireless debugging; "Pair device with pairing code" shows IP:PORT and a
# code, the main Wireless debugging screen shows a different IP:PORT):
#   tools/android/phone.sh pair IP:PAIRPORT CODE && tools/android/phone.sh connect IP:CONNECTPORT && tools/android/phone.sh check
#   tools/android/phone.sh install    (then pick the ROM in the app; then) tools/android/phone.sh shot
#   tools/android/phone.sh profile 60    (an APK of android_build --profile: play for that time, then read the verdict)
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

# profile: starts the game, lets it run, ends it so that it writes its totals, pulls the run and judges it. Android gives a
# closing game a second, less than a few slow frames take, so the game goes to the back first and has nothing left to draw. The line of name=value pairs is the point of the chart.
app=org.monkeywars.game
runs=/sdcard/Android/data/$app/files/profile
do_profile() {
  case $1 in '' | *[!0-9]*) die "usage: phone.sh profile SECONDS" 2 ;; esac
  mkdir -p "$OUT/profile"
  adb_run shell am force-stop "$app"
  adb_run shell rm -rf "$runs"
  adb_run shell monkey -p "$app" -c android.intent.category.LAUNCHER 1 > /dev/null
  sleep "$1"
  task=$(adb_run shell am stack list | tr -d '\r' | sed -n "s|.*taskId=\([0-9]*\): $app/.*|\1|p" | head -n 1)
  [ -n "$task" ] || die "profile: $app is not running any more, see its crash report" 3
  adb_run shell input keyevent KEYCODE_HOME
  sleep 2
  adb_run shell am stack remove "$task"
  sleep 3
  adb_run pull "$runs/." "$OUT/profile"
  run=$(ls -d "$OUT"/profile/*/ | tail -n 1)
  adb_line getprop ro.product.model
  sed -n 1,40p "$run/calls.txt"
  awk -f "$(dirname "$0")/profile_budget.awk" "$run/spans.jsonl" "$run/metrics.txt"
}

case "$cmd" in
  pair)    [ $# -eq 2 ] || die "usage: phone.sh pair IP:PAIRPORT CODE" 2; adb_run pair "$1" "$2" ;;
  connect) [ $# -eq 1 ] || die "usage: phone.sh connect IP:CONNECTPORT" 2; do_connect "$1" ;;
  check)   note_latest; do_check ;;
  install) do_install ;;
  shot)    note_latest; do_shot ;;
  profile) note_latest; do_profile "${1:-}" ;;
  *) die "usage: phone.sh pair IP:PORT CODE | connect IP:PORT | check | install | shot | profile SECONDS" 2 ;;
esac
