#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The record gate in a kept checkout: builds the proof build (tools/ci/proof_build.sh, the debug flavour the lockstep proof
# reads too) for x86_64 and i386 in build/ci-proof-x86_64/game and build/ci-proof-i386/game, runs the unit tests of both, then
# holds every game record of the 64 bit build to its 32 bit layout (tools/ci/record_layouts.sh). Run it from the root
# of the checkout with JOBS set to the build width. A build or a test that fails stops it.
# A record that differs fails it.
# usage: sh tools/ci/guest-gate.sh [--gate-only [--builds I386_DIR X86_64_DIR]]   (--gate-only reads builds that exist and
# runs no build)
set -eu
cd "$(dirname "$0")/../.."
: "${JOBS:?JOBS is unset: set JOBS to the build width}"
# The pinned dependency sources are where the caller says: no default names one machine's folder.
: "${RAGE_DEPS_DIR:?RAGE_DEPS_DIR is unset: set it to the absolute folder of the pinned dependency sources}"
. tools/ci/proof_build.sh
B64=$(proof_dir x86_64)
B32=$(proof_dir i386)
only=0
if [ "${1:-}" = "--gate-only" ]; then
    only=1
    shift
    if [ "${1:-}" = "--builds" ]; then # caller names the two build dirs it made
        B32=$2
        B64=$3
    fi
fi

if [ "$only" = 0 ]; then
    for arch in x86_64 i386; do
        proof_build "$arch" "$JOBS"
        case $arch in x86_64) dir=$B64 ;; i386) dir=$B32 ;; esac
        ctest --test-dir "$dir" -L '^(unit|audit|slice)$' --parallel "$JOBS" --output-on-failure
    done
fi

work=${GUEST_GATE_WORK:-build/guest-gate-work}
mkdir -p "$work"
sh tools/ci/record_layouts.sh compare --i386 "$B32" --x86_64 "$B64" --save "$work/dumps"
# The tracked lock is made from the 32 bit layout: a record that changed or appeared there needs it made again.
sh tools/ci/gen_guest_checks.sh "$work/dumps/i386.tsv" --check
echo "guest-gate: zero records differ and the lock is current"
