#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The fuzz gate. Usage: sh tools/ci/fuzz-gate.sh <build dir> <jobs> [cmake arguments]
# It configures the preset linux-x86_64-fuzz, builds the programs of tests/fuzz and runs the two targets that MoTech brings
# (docs/Fuzzing.md there): each program for MOTECH_FUZZ_SECONDS under AddressSanitizer and UndefinedBehaviorSanitizer, then the
# list of the functions that no input reached whole, <build dir>/fuzz/cold.txt. One finding fails the gate. Its input lies in
# <build dir>/fuzz/work/<program>/findings, and the inputs worth keeping in <build dir>/fuzz/work/<program>/corpus, from which
# the next run goes on. The table of the files follows, tools/ci/coverage-report.sh.
set -eu
[ "$#" -ge 2 ] || { echo "usage: fuzz-gate.sh <build dir> <jobs> [cmake arguments]" >&2; exit 2; }
build=$1
jobs=$2
shift 2
cd "$(dirname "$0")/../.."
. tools/ci/require-llvm.sh
cmake --preset linux-x86_64-fuzz -B "$build" "$@"
cmake --build "$build" --parallel "$jobs" --target motech_fuzz_cold
sh tools/ci/coverage-report.sh "$build"
