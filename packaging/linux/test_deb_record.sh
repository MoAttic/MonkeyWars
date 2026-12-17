#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Inspect the archive without installing the package or running its scripts.
set -eu
test "$#" -ge 2
validator=$1
shift
apps=$(printf '%s' "${RAGE_STREAMING_APPS_DIR:-}" | sed 's|^[[:space:]/]*||;s|[[:space:]/]*$||')
here=$(dirname "$0")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
launcher=/usr/lib/games/monkeywars/launch

check_file() {
    awk -v file=".$1" -v launch=".$launcher" '
        $6 == file {
            count++
            if (substr($1,1,1) != "-" || (file == launch && !index($1,"x"))) bad=1
        }
        END { if (count != 1 || bad) { print "Invalid package entry", file; exit 1 } }
    ' "$tmp/list"
    tar -xOf "$tmp/data.tar" ".$1" >"$tmp/$2"
    cmp "$tmp/$2" "$here/$2"
}

check_x11_binary() {
    tar -xOf "$tmp/data.tar" ".$1" >"$tmp/$2"
    if readelf -d "$tmp/$2" | grep -E '\(NEEDED\).*(lib(X11|X11-xcb|xcb|Xext|Xau|Xdmcp)[.-]|lib(GL|GLX)\.so)'; then
        echo "Direct X11 or legacy GL/GLX link dependency found in $1 ($3)" >&2
        exit 1
    fi
    if ! readelf -Ws "$tmp/$2" | grep -q ' shimmy_linux_x11_acquire$'; then
        echo "Missing Shimmy X11 backend symbol in $1 ($3)" >&2
        exit 1
    fi
}

for deb do
    dpkg-deb --fsys-tarfile "$deb" >"$tmp/data.tar"
    LC_ALL=C tar --numeric-owner -tvf "$tmp/data.tar" >"$tmp/list"
    if [ -n "$apps" ]; then
        awk -v old="./etc/$apps/monkey-wars.json" '$6 == old { print "Obsolete package entry", old; exit 1 }' "$tmp/list"
        check_file "/usr/share/$apps/monkeywars.json" monkeywars.json
        "$validator" <"$tmp/monkeywars.json"
    fi
    check_file /usr/share/applications/monkeywars.desktop monkeywars.desktop
    test "$(grep '^Exec=' "$tmp/monkeywars.desktop")" = "Exec=$launcher"
    check_file "$launcher" launch
    check_file /usr/share/pixmaps/monkeywars-cover.png monkeywars-cover.png
    header=$(od -An -tx1 -N24 "$tmp/monkeywars-cover.png" | tr -d ' \n')
    test "$header" = 89504e470d0a1a0a0000000d494844520000025800000384
    depends=$(dpkg-deb -f "$deb" Depends)
    for pkg in libopengl0 libegl1; do
        case ", $depends," in
            *", $pkg,"*|*", $pkg "*) ;;
            *) echo "Missing Depends entry $pkg in $deb: $depends" >&2; exit 1 ;;
        esac
    done
    recommends=$(dpkg-deb -f "$deb" Recommends)
    for pkg in libx11-6 libwayland-client0 xdg-desktop-portal; do
        case ", $recommends," in
            *", $pkg,"*|*", $pkg "*) ;;
            *) echo "Missing Recommends entry $pkg in $deb: $recommends" >&2; exit 1 ;;
        esac
    done
    check_x11_binary /usr/lib/games/monkeywars/monkeywars monkeywars.bin "$deb"
    if awk '$6 == "./usr/lib/monkeywars/MonkeyWarsInstaller" { found=1 } END { exit !found }' "$tmp/list"; then
        check_x11_binary /usr/lib/monkeywars/MonkeyWarsInstaller MonkeyWarsInstaller.bin "$deb"
    fi
    echo "Verified $deb desktop launcher, 600x900 cover, and X11 dialog support"
done
