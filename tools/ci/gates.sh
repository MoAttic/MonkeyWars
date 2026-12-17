#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# gates job: host-ABI gates against the owned game source (code/game) and the in-tree shim.
# Needs gcc-multilib, MIPS cross GCC, Clang and its matching libclang development headers.
set -eu
. "$(dirname "$0")/common.sh"
work=${CI_WORK:-$CI_OUT/gates-work}
mkdir -p "$work"
export N64C_PORT_DIR=shim/boot
sh tools/test_boot_pins.sh
sh tools/ci/test-abi.sh
sh tools/ci/abi.sh code/game "$work/out" "$JOBS"
