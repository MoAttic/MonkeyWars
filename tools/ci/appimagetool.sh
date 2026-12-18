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

RUNTIME_SHA256=617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46
RUNTIME_URL="https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64"

[ "$#" -eq 1 ] || { echo "usage: appimagetool.sh DESTINATION_FILE" >&2; exit 2; }
dest=$1

# fetch URL FILE SHA256 LABEL: download once, then check the digest and drop the file when it differs.
fetch() {
    if [ ! -f "$2" ]; then
        mkdir -p "$(dirname -- "$2")"
        curl -fsSL --retry 3 -o "$2.tmp" "$1"
        mv -- "$2.tmp" "$2"
    fi
    printf '%s  %s\n' "$3" "$2" | sha256sum --strict -c - >/dev/null || {
        echo "appimagetool: $2 does not match the pinned SHA-256 for $4" >&2
        rm -f -- "$2"
        exit 1
    }
}

fetch "$URL" "$dest" "$SHA256" "appimagetool $VERSION"
# The runtime sits beside the tool, so pack-appimage.sh embeds this file and appimagetool downloads nothing itself.
fetch "$RUNTIME_URL" "$dest.runtime" "$RUNTIME_SHA256" "the type2 runtime"
chmod 0755 "$dest"
