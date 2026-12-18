#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fetch the pinned appimagetool once and check its SHA-256 before it is used.
#
# Usage:
#   appimagetool.sh DESTINATION_FILE
set -eu

VERSION=1.9.0
SHA256=46fdd785094c7f6e545b61afcfb0f3d98d8eab243f644b4b17698c01d06083d1
URL="https://github.com/AppImage/appimagetool/releases/download/$VERSION/appimagetool-x86_64.AppImage"

[ "$#" -eq 1 ] || { echo "usage: appimagetool.sh DESTINATION_FILE" >&2; exit 2; }
dest=$1

if [ ! -f "$dest" ]; then
    mkdir -p "$(dirname -- "$dest")"
    curl -fsSL --retry 3 -o "$dest.tmp" "$URL"
    mv -- "$dest.tmp" "$dest"
fi
printf '%s  %s\n' "$SHA256" "$dest" | sha256sum --strict -c - >/dev/null || {
    echo "appimagetool: $dest does not match the pinned SHA-256 for $VERSION" >&2
    rm -f -- "$dest"
    exit 1
}
chmod 0755 "$dest"
