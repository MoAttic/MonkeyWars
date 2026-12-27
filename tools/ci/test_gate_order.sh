#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The cheap checks of tools/ci/ci.sh come before the full build. This reads the script and runs nothing of it.
set -eu
exec awk '
    function once(name) { if (!(name in at)) at[name] = NR }
    $0 == "set -eu" { once("stop") }
    $0 == "sh tools/ci/format-check.sh --strict" { once("lint") }
    index($0, "-R '\''^motech_guard$'\''") && /^ctest / { once("guard") }
    index($0, "sh tools/ci/tidy-gate.sh ") == 1 { once("tidy") }
    $0 == "cmake --build \"$build\" --parallel \"$JOBS\"" { once("build") }
    END {
        if (at["stop"] && at["lint"] > at["stop"] && at["guard"] > at["lint"] && at["tidy"] > at["guard"] &&
            at["build"] > at["tidy"]) {
            print "gate-order: ok"
            exit 0
        }
        print "FAIL: ci.sh must stop on a failure and run lint, guard and clang-tidy before the full build"
        exit 1
    }
' "$(dirname -- "$0")/ci.sh"
