#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The duration gate of the fast layers. Usage: sh tools/ci/unit-duration-gate.sh <build dir> <jobs>
# It runs every unit and install test (ctest -L '^(unit|install)$') with JUnit output. A test that took more than LIMIT_MS
# (default 100) milliseconds of wall time runs again alone, up to three times. One of those runs within LIMIT_MS of wall
# time, or within LIMIT_MS of CPU time and WALL_LIMIT_MS (default 2000) of wall time, clears it. A shared runner makes a
# test wait on its disk and cores for longer than the whole bar, so a test that no run clears is reported as SLOW and
# does not fail the gate. These fail it: a run alone that reports no result, a test over WALL_LIMIT_MS in all three runs
# as a sleep or a hang is, and, with DURATION_BASELINE=<file> of "name ms" lines from main, a test whose CPU and wall time
# are both over LIMIT_MS and over its baseline plus REGRESSION_MARGIN_MS (default 25) in all three runs. A test the
# baseline does not name has no regression bar. CTEST names the ctest program.
set -eu
[ "$#" -eq 2 ] || { echo "usage: unit-duration-gate.sh <build dir> <jobs>" >&2; exit 2; }
build=$1
jobs=$2
limit=${LIMIT_MS:-100}
wall_limit=${WALL_LIMIT_MS:-2000}
ctest=${CTEST:-ctest}
baseline=${DURATION_BASELINE:-}
margin=${REGRESSION_MARGIN_MS:-25}
if [ -n "$baseline" ]; then
    [ -f "$baseline" ] && [ -r "$baseline" ] ||
        { echo "duration: FAIL DURATION_BASELINE $baseline is not a readable file" >&2; exit 2; }
    awk 'NF != 2 || $2 !~ /^[0-9]+([.][0-9]+)?$/ || seen[$1]++ { print "duration: FAIL " FILENAME ":" FNR ": not one \"name ms\" line per test: " $0; bad = 1 }
        END { exit bad }' "$baseline" >&2 || exit 2
fi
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
slow=0
while read -r name ms; do
    # The regression bar of this test, empty when no baseline names it.
    bar=""
    if [ -n "$baseline" ]; then
        bar=$(awk -v name="$name" -v margin="$margin" -v limit="$limit" \
            '$1 == name { bar = $2 + margin; print (bar > limit ? bar : limit) }' "$baseline")
    fi
    # hung and regressed hold until one run alone disproves them.
    hung=1
    regressed=${bar:+1}
    cleared=""
    own=""
    try=0
    while [ -z "$cleared" ] && [ "$try" -lt 3 ]; do
        rm -f -- "$work/again.xml"
        run=$(cpu "$ctest" --test-dir "$build" -R "^$name\$" --no-tests=error --output-junit "$work/again.xml")
        # No report is no measurement: it must not count as within the limit.
        grep -q '<testcase ' "$work/again.xml" 2>/dev/null ||
            { echo "duration: FAIL $name: its run alone reported no result" >&2; exit 1; }
        wall=$(times_of "$work/again.xml" | awk 'NR == 1 { print $2 }')
        if within "$wall" "$limit"; then
            cleared="is within $limit ms alone"
            hung=""
            regressed=""
        else
            # ctest itself costs CPU: a listing of the same test costs what the run did without the test.
            own=$((run - $(cpu "$ctest" --test-dir "$build" -N -R "^$name\$")))
            if within "$wall" "$wall_limit"; then
                hung=""
                if within "$own" "$limit"; then cleared="waited: $wall ms alone with $own ms of CPU"; fi
            fi
            if [ -n "$bar" ] && { within "$own" "$bar" || within "$wall" "$bar"; }; then regressed=""; fi
        fi
        try=$((try + 1))
    done
    if [ -n "$hung" ]; then
        echo "duration: FAIL $name hung or slept: $wall ms alone with $own ms of CPU (wall limit $wall_limit ms, $ms ms in the parallel run)" >&2
        fail=1
    elif [ -n "$regressed" ]; then
        echo "duration: FAIL $name regressed: $wall ms alone with $own ms of CPU (baseline bar $bar ms, $ms ms in the parallel run)" >&2
        fail=1
    elif [ -n "$cleared" ]; then
        echo "duration: $name was $ms ms under load and $cleared"
    else
        echo "duration: SLOW $name took $wall ms alone with $own ms of CPU (advisory bar $limit ms, $ms ms in the parallel run)"
        slow=$((slow + 1))
        if [ -n "$baseline" ] && [ -z "$bar" ]; then
            echo "duration: $name is not in $baseline, so no regression bar judged it"
        fi
    fi
done < "$work/suspects"
if [ "$fail" -ne 0 ]; then
    echo "duration: fix the hang or the regression, move the test to the slice or audit layer in cmake/test_layers.cmake, or mock what makes it slow" >&2
    exit 1
fi
echo "duration: no unit or install test hung or regressed, $slow over the advisory $limit ms bar"
