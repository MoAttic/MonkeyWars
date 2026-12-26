#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The hard duration gate of the fast layers. Usage: sh tools/ci/unit-duration-gate.sh <build dir> <jobs>
# It runs every unit and install test (ctest -L '^(unit|install)$') with JUnit output. A test that took more than LIMIT_MS
# (default 100) milliseconds of wall time runs again alone, up to three times, and passes when one of those runs is within
# LIMIT_MS of wall time, or used at most LIMIT_MS of CPU time and at most WALL_LIMIT_MS (default 2000) of wall time. A shared
# runner makes a test wait on its disk and cores for longer than the whole bar, so CPU time judges the work of the test
# and the wall limit catches one that sleeps or hangs. A test that needs longer leaves the fast layers for the slice or
# audit layer in cmake/test_layers.cmake. CTEST names the ctest program.
set -eu
[ "$#" -eq 2 ] || { echo "usage: unit-duration-gate.sh <build dir> <jobs>" >&2; exit 2; }
build=$1
jobs=$2
limit=${LIMIT_MS:-100}
wall_limit=${WALL_LIMIT_MS:-2000}
ctest=${CTEST:-ctest}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

# times_of <junit file>: the "name milliseconds" wall time lines of its tests.
times_of() {
    sed -n 's/.*<testcase name="\([^"]*\)".* time="\([0-9.]*\)".*/\1 \2/p' "$1" |
        awk '{ printf "%s %.1f\n", $1, $2 * 1000 }'
}

# cpu <command>...: the user plus system milliseconds of the command and of every child it waited for.
cpu() {
    ("$@" < /dev/null > /dev/null 2>&1 || true; times) |
        awk 'NR == 2 { for (i = 1; i <= 2; i++) { split($i, t, /[ms]/); ms += t[1] * 60000 + t[2] * 1000 } printf "%.0f\n", ms }'
}

# within <value> <limit>
within() { awk -v value="$1" -v bound="$2" 'BEGIN { exit !(value <= bound) }'; }

"$ctest" --test-dir "$build" -L '^(unit|install)$' --no-tests=error --output-on-failure -j "$jobs" \
    --output-junit "$work/first.xml"
times_of "$work/first.xml" | awk -v limit="$limit" '$2 > limit' > "$work/suspects"

fail=0
while read -r name ms; do
    passed=""
    try=0
    while [ -z "$passed" ] && [ "$try" -lt 3 ]; do
        rm -f -- "$work/again.xml"
        run=$(cpu "$ctest" --test-dir "$build" -R "^$name\$" --no-tests=error --output-junit "$work/again.xml")
        # No report is no measurement: it must not count as within the limit.
        grep -q '<testcase ' "$work/again.xml" 2>/dev/null ||
            { echo "duration: FAIL $name: its run alone reported no result" >&2; exit 1; }
        wall=$(times_of "$work/again.xml" | awk 'NR == 1 { print $2 }')
        if within "$wall" "$limit"; then
            passed="is within $limit ms alone"
        else
            # ctest itself costs CPU: a listing of the same test costs what the run did without the test.
            own=$((run - $(cpu "$ctest" --test-dir "$build" -N -R "^$name\$")))
            if within "$own" "$limit" && within "$wall" "$wall_limit"; then
                passed="waited: $wall ms alone with $own ms of CPU"
            fi
        fi
        try=$((try + 1))
    done
    if [ -z "$passed" ]; then
        echo "duration: FAIL $name took $wall ms alone with $own ms of CPU (limit $limit ms, or $limit ms of CPU within $wall_limit ms; $ms ms in the parallel run)" >&2
        fail=1
    else
        echo "duration: $name was $ms ms under load and $passed"
    fi
done < "$work/suspects"
if [ "$fail" -ne 0 ]; then
    echo "duration: move the test to the slice or audit layer in cmake/test_layers.cmake, or mock what makes it slow" >&2
    exit 1
fi
echo "duration: every unit and install test is within the $limit ms bar"
