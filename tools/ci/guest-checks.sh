#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Makes the guest layout lock again: code/game/include/PORT/GUEST_CHECKS.H and the block at the end of each file that
# declares a game record. It reads the records of an i386 build and of an x86_64 build of the same head.
# Run it from the root of the checkout with JOBS set (it compiles every game unit again with debug info).
# usage: sh tools/ci/guest-checks.sh [BUILD_I386 BUILD_X86_64]   (default build/ci-build-i386/game build/ci-build-x86_64/game)
set -eu
cd "$(dirname "$0")/../.."
b32=${1:-build/ci-build-i386/game}
b64=${2:-build/ci-build-x86_64/game}
work=${GUEST_GATE_WORK:-build/guest-gate-work}
mkdir -p "$work"
sh tools/ci/record_layouts.sh dump "$b32" "$work/i386.tsv"
sh tools/ci/record_layouts.sh dump "$b64" "$work/x86_64.tsv"
sh tools/ci/gen_guest_checks.sh "$work/i386.tsv"
