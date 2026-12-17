#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify no boot tool, CI script, packaging script, or CMake file sizes itself from host CPUs instead of JOBS.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)

fail=0
for rel in $(git -C "$ROOT" ls-files shim/boot ci tools packaging cmake CMakeLists.txt); do
    case "$rel" in
        shim/boot/test_jobs.sh) continue ;;
        *.sh|*.cmake|*.txt|ci/*) ;;
        *) continue ;;
    esac
    f="$ROOT/$rel"
    [ -f "$f" ] || continue
    hits=$(grep -En 'cpu_count\(|process_cpu_count\(|sched_getaffinity\(|\bnproc\b|\$\{JOBS:[-=]' "$f" || true)
    if [ -n "$hits" ]; then
        printf 'FAIL: %s sizes width from host instead of admitted JOBS:\n%s\n' "$rel" "$hits" >&2
        fail=1
    fi
done

[ "$fail" -eq 0 ] || exit 1
echo "test_jobs: ok"
