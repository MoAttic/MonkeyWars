#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A phone over Wi-Fi adb (adb from the Android SDK). Evidence per run:
#   $RIG_ALPHA/android/phone/<stamp>/{abilist.txt, title.png, profile/}
# Usage: phone.sh pair IP:PAIRPORT CODE | connect IP:CONNECTPORT | check | install | shot | profile SECONDS
# Steps on the phone (Settings > Developer options > Wireless debugging; "Pair device with pairing code" shows IP:PORT and a
# code, the main Wireless debugging screen shows a different IP:PORT):
#   tools/android/phone.sh pair IP:PAIRPORT CODE && tools/android/phone.sh connect IP:CONNECTPORT && tools/android/phone.sh check
#   tools/android/phone.sh install    (then pick the ROM in the app; then) tools/android/phone.sh shot
#   tools/android/phone.sh profile 60    (an APK of android_build --profile: go into a match first, then read the calls)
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

# profile: records the game for some seconds with the switch of MoTech's profiler, while it runs on. It starts the game when it is
# not running, so a match is recorded alone by going into it first. The switch writes the totals once it is turned off, which
# takes a while on a phone, and tells the log when they are there. Every function is timed, so the frames are slower than those
# of a release: read where the time goes here, and judge the frame times of a release APK with frame_budget.awk.
app=org.monkeywars.game
runs=/storage/emulated/0/Android/data/$app/files/profile
switch=debug.motech.profile
ended() { adb_run logcat -d -s MoTechProfile:I | grep -c ' is in ' || true; }
do_profile() {
  case $1 in '' | *[!0-9]*) die "usage: phone.sh profile SECONDS" 2 ;; esac
  mkdir -p "$OUT/profile"
  adb_run shell setprop "$switch" off
  adb_run shell rm -rf "$runs"
  adb_run shell mkdir -p "${runs%/*}" # the switch makes the last folder alone
  [ -n "$(adb_line pidof "$app" || true)" ] || adb_run shell monkey -p "$app" -c android.intent.category.LAUNCHER 1 > /dev/null 2>&1
  before=$(ended)
  adb_run shell setprop "$switch" "$runs"
  sleep "$1"
  [ -n "$(adb_line pidof "$app" || true)" ] || die "profile: $app is not running any more, see its crash report" 3
  adb_run shell setprop "$switch" off
  waited=0
  while [ "$(ended)" -le "$before" ]; do
    [ "$waited" -lt 120 ] || die "profile: the run did not write its totals in $waited seconds" 3
    sleep 2
    waited=$((waited + 2))
  done
  adb_run pull "$runs/." "$OUT/profile"
  run=$(ls -d "$OUT"/profile/*/ | tail -n 1)
  adb_line getprop ro.product.model
  sed -n 1,60p "$run/calls.txt"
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
