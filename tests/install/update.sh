#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Update-install test on a shipped package with a real us-rev1 dump: the first start unpacks the base pack, then the same
# package is installed again over the first (the update path) and the user folder must come through untouched: base pack
# still verified without the ROM, saves and settings byte-identical, nothing rewritten.
# usage: update.sh deb PKGDIR WORK ROM      (needs root)
set -eu
kind=$1
pkgs=$(cd "$2" && pwd)
mkdir -p "$3"
work=$(cd "$3" && pwd)
rom=$4
rm -rf "$work/app" "$work/home"
mkdir -p "$work/app" "$work/home"

case $kind in
deb)
    install() { DEBIAN_FRONTEND=noninteractive apt-get install -y -q --reinstall "$pkgs"/monkeywars_*_i386.deb >/dev/null; }
    install
    bin=/usr/games/monkeywars
    user=$work/home/monkeywars
    run() { XDG_DATA_HOME=$work/home "$bin" "$@"; }
    ;;
*) echo "usage: update.sh deb PKGDIR WORK ROM" >&2; exit 2 ;;
esac

export SDL_VIDEODRIVER=offscreen
run --rom "$rom" --no-dialog --extract-only
for d in base saves config logs; do [ -d "$user/$d" ] || { echo "FAIL: first start left no $user/$d" >&2; exit 1; }; done
printf 'slot 1: 42%% complete\n' > "$user/saves/slot1.sav"
printf 'volume=7\nfullscreen=0\n' > "$user/config/settings.cfg"
before=$(cd "$user" && find base saves config -type f -exec sha256sum {} + | sort)
base_mtime=$(stat -c %Y "$user/base" "$user/base/rom.z64")

install
run --verify-assets
after=$(cd "$user" && find base saves config -type f -exec sha256sum {} + | sort)
[ "$before" = "$after" ] || { echo "FAIL: the update changed the user folder" >&2; exit 1; }
[ "$base_mtime" = "$(stat -c %Y "$user/base" "$user/base/rom.z64")" ] || { echo "FAIL: the update rewrote the base pack" >&2; exit 1; }
echo "update-smoke $kind: ok (base pack, saves and settings survived the update install)"
