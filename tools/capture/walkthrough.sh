#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Starts the walkthrough scenario and nothing else: a bot match on one arena, one camera, that alternates Authentic and
# Dynamic light every second. It records nothing, the screen is recorded from outside.
#
# Usage: walkthrough.sh ARENA [GAME ARGUMENT...]
#
# Environment:
#   MW_EXE        the game
set -eu
[ "$#" -ge 1 ] || { echo "walkthrough: usage: walkthrough.sh ARENA [GAME ARGUMENT...]" >&2; exit 2; }
[ -x "${MW_EXE:-}" ] || { echo "walkthrough: MW_EXE is no program" >&2; exit 2; }
arena=$1; shift
exec "$MW_EXE" "$@" +set g_skipIntro 1 +set g_lightingCycle 1 +demo 2 1 "$arena"
