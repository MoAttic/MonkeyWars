#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Package the portable Linux program tree as an AppImage beside the tarball.
# The AppDir holds the same tree as the tarball (monkeywars and recomplauncher.json at its root) plus AppRun, a desktop
# file and the icon. AppRun starts monkeywars from the folder it sits in, so an unpacked AppImage runs the same way.
#
# Usage:
#   APPIMAGETOOL=/path/to/appimagetool-x86_64.AppImage pack-appimage.sh PROGRAM_DIR OUTPUT_APPIMAGE
# APPIMAGETOOL is the pinned appimagetool that tools/ci/appimagetool.sh fetches and checks.
set -eu

[ "$#" -eq 2 ] || { echo "usage: pack-appimage.sh PROGRAM_DIR OUTPUT_APPIMAGE" >&2; exit 2; }
src=$1
out=$2

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
MANIFEST="$ROOT/recomplauncher.json"
ICON="$ROOT/packaging/linux/monkeywars.png"

[ -n "${APPIMAGETOOL:-}" ] || { echo "pack-appimage: APPIMAGETOOL is not set" >&2; exit 2; }
[ -x "$APPIMAGETOOL" ] || { echo "pack-appimage: $APPIMAGETOOL is not executable" >&2; exit 1; }
[ -f "$MANIFEST" ] || { echo "pack-appimage: missing $MANIFEST" >&2; exit 1; }
[ -f "$ICON" ] || { echo "pack-appimage: missing $ICON" >&2; exit 1; }
[ -x "$src/monkeywars" ] || { echo "pack-appimage: missing executable $src/monkeywars" >&2; exit 1; }
[ -x "$src/monkeywars_server" ] || { echo "pack-appimage: missing executable $src/monkeywars_server" >&2; exit 1; }
[ -f "$src/default.cfg" ] || { echo "pack-appimage: missing $src/default.cfg" >&2; exit 1; }
[ -f "$src/VERSION" ] || { echo "pack-appimage: missing $src/VERSION" >&2; exit 1; }
[ -f "$src/licenses/sdl3/LICENSE" ] || { echo "pack-appimage: missing $src/licenses/sdl3/LICENSE" >&2; exit 1; }

out_dir=$(dirname -- "$out")
mkdir -p "$out_dir"
out_abs=$(CDPATH= cd -- "$out_dir" && pwd -P)/$(basename -- "$out")

stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
appdir="$stage/MonkeyWars.AppDir"
mkdir -p "$appdir"

cp -R -- "$src/." "$appdir/"
rm -f -- "$appdir/launch" "$appdir/LINUX-INSTALL.md"
cp -- "$MANIFEST" "$appdir/recomplauncher.json"
cp -- "$ICON" "$appdir/monkeywars.png"
chmod 0755 "$appdir/monkeywars" "$appdir/monkeywars_server"

cat > "$appdir/AppRun" <<'EOF'
#!/bin/sh
HERE=$(dirname -- "$(readlink -f -- "$0")")
exec "$HERE/monkeywars" "$@"
EOF
chmod 0755 "$appdir/AppRun"

cat > "$appdir/monkeywars.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=MonkeyWars
GenericName=Game
Comment=Native PC port of Turok: Rage Wars from its original code (bring your own ROM)
Exec=monkeywars
Icon=monkeywars
Terminal=false
Categories=Game;ActionGame;
EOF
if command -v desktop-file-validate >/dev/null 2>&1; then
    desktop-file-validate "$appdir/monkeywars.desktop"
fi

rm -f -- "$out_abs"
set -- --no-appstream
if [ -f "$APPIMAGETOOL.runtime" ]; then
    set -- "$@" --runtime-file "$APPIMAGETOOL.runtime"
fi
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGETOOL" "$@" "$appdir" "$out_abs"
[ -x "$out_abs" ] || { echo "pack-appimage: appimagetool wrote no executable $out_abs" >&2; exit 1; }
magic=$(head -c 4 "$out_abs" | od -An -c | tr -d ' ')
[ "$magic" = '177ELF' ] || { echo "pack-appimage: $out_abs is not an ELF AppImage" >&2; exit 1; }
