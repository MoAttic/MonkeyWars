#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Execute the production ModelMetadata graph on the poll-999 binding record through PI.
set -eu

DRIVER=""
WORK=""
BUILDER=""
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)
MANIFEST="$ROOT/code/sys/n64/manifest.json"

while [ "$#" -gt 0 ]; do
    case "$1" in
        --driver) DRIVER=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        --builder) BUILDER=$2; shift 2 ;;
        --manifest) MANIFEST=$2; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -n "$DRIVER" ] && [ -n "$WORK" ] && [ -n "$BUILDER" ] || {
    echo "usage: test_model_bindings.sh --driver BIN --builder BIN --work DIR" >&2
    exit 2
}

mkdir -p "$WORK"
tmp=$(mktemp -d "$WORK/model.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT

# Generate bindings.c from a copy of manifest.json with ModelBundle root switched to ModelMetadata.
jq '.blob_layouts |= map(if .root == "ModelBundle" then .root = "ModelMetadata" else . end)' \
    "$MANIFEST" > "$tmp/manifest.json"
N64C_PORT_DIR="$ROOT/shim/boot" "$BUILDER" bindings --shim "$ROOT/shim" \
    --source "$ROOT/code/game" --manifest "$tmp/manifest.json" --output "$tmp/out"

program=$(awk '/N64C_RES_GRAPH,/ && /"model\./ {
    s = $0
    sub(/^.*N64C_RES_GRAPH, "/, "", s)
    sub(/",.*$/, "", s)
    print s
    exit
}' "$tmp/out/bindings.c")
[ -n "$program" ] || { echo "FAIL: could not extract ModelMetadata graph program" >&2; exit 1; }

# 10 big-endian u32 words: 2, 16, 24, 40, 0, 0, 4, 1, 24000 (0x5DC0), 0.
printf '\000\000\000\002\000\000\000\020\000\000\000\030\000\000\000\050\000\000\000\000\000\000\000\000\000\000\000\004\000\000\000\001\000\000\135\300\000\000\000\000' \
    > "$tmp/model-metadata.bin"

"$DRIVER" "$tmp/model-metadata.bin" "$program"
