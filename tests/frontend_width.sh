#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Guest heap sizes must agree across host widths. Only the enhanced edition
# skips the Controller Pak idle panel for a seat without a device.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
preprocess() {
    src=$1
    version=$2
    shift 2
    if [ "$native" = 1 ]; then set -- -DRAGE_NATIVE_SETTINGS=1 -Ishim -Icode; fi
    gcc "-m$width" -E -P -DNON_MATCHING "-D$version" -D_LANGUAGE_C -DF3DEX_GBI_2 \
        -include shim/boot/native.h -Ishim/boot -Icode/game/include "$@" "code/game/src/$src" >"$tmp/unit"
}
heap() {
    for width in 32 64; do
        preprocess "UI/TSMOS/TSMOS/$1" "$2"
        value=$(sed -n 's/.*ESmem_InitializeFrameHeaps([[:space:]]*\([0-9a-fA-FxX]*\)[[:space:]]*)[[:space:]]*;.*/\1/p' "$tmp/unit")
        test -n "$value"
        printf '%d\n' "$value" >"$tmp/$width"
    done
    cmp "$tmp/32" "$tmp/64"
}
for native in 0 1; do
    case "$1" in
        heap)
            heap TSMOS.c VERSION_US_REV1
            heap TSMOS_INITIALIZEEUROPEANFRONTEND.c VERSION_EU ;;
        widget)
            for width in 32 64; do
                preprocess FRONTEND/WIDGET/WIDGET_DRAWTEXTWIDGET.c VERSION_US_REV1
                awk -v native="$native" '
                    /void Widget_DrawWidget\(DraftWidget \*widget, sm_dldc args\) \{/ { inside=1; found=1 }
                    inside && /pakIdlePanelOfUnpluggedSeat\(widget\)/ { skip=1 }
                    /^}/ { inside=0 }
                    END { exit (!found || skip+0 != native) }
                ' "$tmp/unit"
            done ;;
        *) exit 2 ;;
    esac
done
