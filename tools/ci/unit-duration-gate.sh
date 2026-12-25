#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The hard duration gate of the fast layers. Usage: sh tools/ci/unit-duration-gate.sh <build dir> <jobs>
# It runs every unit and install test (ctest -L '^(unit|install)$') with JUnit output and FAILS when any test took more
# than LIMIT_MS (default 100) milliseconds. A parallel run on a busy host can inflate one test, so each offender runs again
# alone, up to three times: the gate fails only when every one of those runs is over the limit. A test that needs longer leaves the fast layers for
# the slice or audit layer in cmake/test_layers.cmake. CTEST names the ctest program.
set -eu
[ "$#" -eq 2 ] || { echo "usage: unit-duration-gate.sh <build dir> <jobs>" >&2; exit 2; }
build=$1
jobs=$2
limit=${LIMIT_MS:-100}
ctest=${CTEST:-ctest}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

# over <junit file>: the "name milliseconds" lines of the tests above the limit.
over() {
    sed -n 's/.*<testcase name="\([^"]*\)".* time="\([0-9.]*\)".*/\1 \2/p' "$1" |
        awk -v limit="$limit" '{ ms = $2 * 1000; if (ms > limit) printf "%s %.1f\n", $1, ms }'
}

"$ctest" --test-dir "$build" -L '^(unit|install)$' --no-tests=error --output-on-failure -j "$jobs" \
    --output-junit "$work/first.xml"
over "$work/first.xml" > "$work/suspects"
if [ ! -s "$work/suspects" ]; then
    echo "duration: every unit and install test finished within $limit ms"
    exit 0
fi

fail=0
while read -r name ms; do
    # The fastest of three runs alone: a shared host adds noise, never speed.
    again=x
    try=0
    while [ -n "$again" ] && [ "$try" -lt 3 ]; do
        rm -f -- "$work/again.xml"
        "$ctest" --test-dir "$build" -R "^$name\$" --no-tests=error --output-junit "$work/again.xml" > /dev/null 2>&1 || true
        # No report is no measurement: it must not count as within the limit.
        grep -q '<testcase ' "$work/again.xml" 2>/dev/null ||
            { echo "duration: FAIL $name: its run alone reported no result" >&2; exit 1; }
        again=$(over "$work/again.xml" | sed -n 1p)
        try=$((try + 1))
    done
    if [ -n "$again" ]; then
        echo "duration: FAIL $name took ${again#* } ms alone (limit $limit ms, $ms ms in the parallel run)" >&2
        fail=1
    else
        echo "duration: $name was $ms ms under load and is within $limit ms alone"
    fi
done < "$work/suspects"
if [ "$fail" -ne 0 ]; then
    echo "duration: move the test to the slice or audit layer in cmake/test_layers.cmake, or mock what makes it slow" >&2
    exit 1
fi
echo "duration: every unit and install test finished within $limit ms"
