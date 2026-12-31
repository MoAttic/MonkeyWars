#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Plays the chicken scenarios of the runner catalog. The start line sets g_chickens too, so the levels that load behind the
# intro and the title are played with it, before a console line could set it.
#   smoke.sh RUN_SCENARIOS CHECKOUT RUNNER RUN_ROOT WORK [ROM]     RAGE_TEST_ROM goes before ROM
set -eu
rom=${RAGE_TEST_ROM:-${6:-}}
if [ -z "$rom" ]; then
    echo "chicken_smoke: no RAGE_TEST_ROM and no RAGE_DECOMP_ROM, skipped" >&2
    exit 77
fi
exec "$1" "$2" parallel --runner "$3" --run-root "$4" --work "$5" --rom "$rom" --no-floors --timeout 600 --scenarios \
    chickens-character-select chickens-crossroads chickens-cathedral chickens-hopeless --extra +set g_chickens 8
