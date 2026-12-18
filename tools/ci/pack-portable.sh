#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Package a portable MonkeyWars release archive with recomplauncher.json at its root.
#
# Usage:
#   pack-portable.sh linux PROGRAM_DIR OUTPUT_TAR_GZ
#   pack-portable.sh windows BUILD_DIR OUTPUT_ZIP
set -eu

[ "$#" -eq 3 ] || { echo "usage: pack-portable.sh linux|windows SOURCE_DIR OUTPUT_ARCHIVE" >&2; exit 2; }
platform=$1
src=$2
out=$3

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
MANIFEST="$ROOT/recomplauncher.json"

[ -f "$MANIFEST" ] || { echo "pack-portable: missing $MANIFEST" >&2; exit 1; }
[ -d "$src" ] || { echo "pack-portable: missing source directory $src" >&2; exit 1; }

out_dir=$(dirname -- "$out")
mkdir -p "$out_dir"
out_abs=$(CDPATH= cd -- "$out_dir" && pwd -P)/$(basename -- "$out")

stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT

case "$platform" in
    linux)
        [ -x "$src/monkeywars" ] || { echo "pack-portable: missing executable $src/monkeywars" >&2; exit 1; }
        [ -f "$src/fast3d-shaders.o2r" ] || { echo "pack-portable: missing $src/fast3d-shaders.o2r" >&2; exit 1; }
        [ -f "$src/default.cfg" ] || { echo "pack-portable: missing $src/default.cfg" >&2; exit 1; }
        cp -R -- "$src/." "$stage/"
        rm -f -- "$stage/launch" "$stage/LINUX-INSTALL.md"
        cp -- "$MANIFEST" "$stage/recomplauncher.json"
        chmod 0755 "$stage/monkeywars"
        rm -f -- "$out_abs"
        (cd "$stage" && tar -czf "$out_abs" -- *)
        list=$(tar -tzf "$out_abs")
        printf '%s\n' "$list" | grep -Eq '^(\./)?monkeywars$' || { echo "pack-portable: monkeywars missing at archive root" >&2; exit 1; }
        printf '%s\n' "$list" | grep -Eq '^(\./)?recomplauncher\.json$' || { echo "pack-portable: recomplauncher.json missing at archive root" >&2; exit 1; }
        ;;
    windows)
        [ -f "$src/ragewars.exe" ] || { echo "pack-portable: missing $src/ragewars.exe" >&2; exit 1; }
        [ -f "$src/fast3d-shaders.o2r" ] || { echo "pack-portable: missing $src/fast3d-shaders.o2r" >&2; exit 1; }
        [ -f "$src/software/opengl32.dll" ] || { echo "pack-portable: missing $src/software/opengl32.dll" >&2; exit 1; }
        [ -f "$src/software/libgallium_wgl.dll" ] || { echo "pack-portable: missing $src/software/libgallium_wgl.dll" >&2; exit 1; }
        mkdir -p "$stage/software"
        cp -- "$src/ragewars.exe" "$stage/monkeywars.exe"
        cp -- "$src/fast3d-shaders.o2r" "$stage/fast3d-shaders.o2r"
        cp -- "$ROOT/packaging/linux/default.cfg" "$stage/default.cfg"
        cp -- "$src/software/opengl32.dll" "$src/software/libgallium_wgl.dll" "$stage/software/"
        cp -- "$MANIFEST" "$stage/recomplauncher.json"
        cp -- "$ROOT/LICENSE" "$ROOT/SOURCES.md" "$ROOT/README.md" "$stage/"
        if [ -f "$ROOT/PROVENANCE.md" ]; then
            cp -- "$ROOT/PROVENANCE.md" "$stage/"
        fi
        # The same VERSION and license texts the Linux tree carries, plus the Windows third party list.
        [ -f "$src/generated/install/VERSION" ] || { echo "pack-portable: missing $src/generated/install/VERSION" >&2; exit 1; }
        [ -d "$ROOT/packaging/linux/licenses" ] || { echo "pack-portable: missing $ROOT/packaging/linux/licenses" >&2; exit 1; }
        cp -- "$src/generated/install/VERSION" "$stage/VERSION"
        mkdir -p "$stage/licenses"
        cp -R -- "$ROOT/packaging/linux/licenses/." "$stage/licenses/"
        cp -- "$ROOT/packaging/windows/THIRD-PARTY.txt" "$stage/licenses/THIRD-PARTY.txt"
        if [ -d "$ROOT/examples/mods/Arcade" ]; then
            mkdir -p "$stage/examples/mods"
            cp -R -- "$ROOT/examples/mods/Arcade" "$stage/examples/mods/"
        fi
        rm -f -- "$out_abs"
        (cd "$stage" && cmake -E tar cf "$out_abs" --format=zip -- *)
        list=$(cmake -E tar tf "$out_abs")
        printf '%s\n' "$list" | grep -Eq '^(\./)?monkeywars\.exe$' || { echo "pack-portable: monkeywars.exe missing at archive root" >&2; exit 1; }
        printf '%s\n' "$list" | grep -Eq '^(\./)?recomplauncher\.json$' || { echo "pack-portable: recomplauncher.json missing at archive root" >&2; exit 1; }
        printf '%s\n' "$list" | grep -Eq '^(\./)?VERSION$' || { echo "pack-portable: VERSION missing at archive root" >&2; exit 1; }
        printf '%s\n' "$list" | grep -Eq '^(\./)?licenses/sdl3/LICENSE$' || { echo "pack-portable: licenses missing from archive" >&2; exit 1; }
        ;;
    *)
        echo "pack-portable: unknown platform '$platform' (expected linux or windows)" >&2
        exit 2
        ;;
esac
