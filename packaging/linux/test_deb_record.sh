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
    echo "Verified $deb desktop launcher and 600x900 cover"
done
