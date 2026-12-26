#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/unit-duration-gate.sh with a faked ctest: no real test runs.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
GATE="$HERE/unit-duration-gate.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
unset LIMIT_MS WALL_LIMIT_MS DURATION_BASELINE REGRESSION_MARGIN_MS

# The fake ctest copies $FAKE/first.xml for a whole run and $FAKE/again.xml for a run of one test (-R). A listing (-N)
# does nothing. With $FAKE/burn present a run of one test also costs well over 125 ms of CPU, as a busy test would. With
# $FAKE/silent present a run of one test writes no report.
cat > "$tmp/ctest" <<'EOF'
#!/bin/sh
out=""
once=0
while [ $# -gt 0 ]; do
    case $1 in
        --output-junit) out=$2; shift ;;
        -R) once=1 ;;
        -N) exit 0 ;;
    esac
    shift
done
if [ "$once" = 1 ]; then
    [ ! -e "$FAKE/silent" ] || exit 0
    cp -- "$FAKE/again.xml" "$out"
    if [ -e "$FAKE/burn" ]; then
        i=0
        while [ "$i" -lt 1000000 ]; do i=$((i + 1)); done
    fi
else
    cp -- "$FAKE/first.xml" "$out"
fi
EOF
chmod +x "$tmp/ctest"
junit() { printf '<testsuite>\n<testcase name="%s" classname="%s" time="%s" status="run"></testcase>\n</testsuite>\n' "$1" "$1" "$2"; }
FAKE="$tmp"
export FAKE
CTEST="$tmp/ctest"
export CTEST

# gate [NAME=value]...: runs the gate with those variables, leaving its output in $tmp/out.
gate() { env "$@" sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1; }
die() { cat "$tmp/out"; echo "FAIL: $1" >&2; exit 1; }
says() { grep -q -- "$1" "$tmp/out" || die "$2"; }
# times_are <name> <seconds in the parallel run> <seconds alone>
times_are() { junit "$1" "$2" > "$tmp/first.xml"; junit "$1" "$3" > "$tmp/again.xml"; }
# against <line> [NAME=value]...: runs the gate against a baseline of that one line.
against() {
    echo "$1" > "$tmp/baseline"
    shift
    gate DURATION_BASELINE="$tmp/baseline" "$@"
}

# 1. Every test within 100 ms passes.
times_are fast 0.0421 0.0421
gate || die "a fast test failed the gate"

# 2. A test at 100.4 ms in a run alone, busy for over 100 ms of CPU, is reported as SLOW and does not fail the gate.
times_are slow 0.1004 0.1004
: > "$tmp/burn"
gate || die "an over-bar test failed the gate"
says '^duration: SLOW slow took 100.4 ms alone with [0-9]* ms of CPU (advisory bar 100 ms, 100.4 ms in the parallel run)$' \
    "the slow test is not reported"

# 3. A spike under load that is fast alone passes.
times_are spike 0.25 0.03
gate || die "a load spike failed the gate"
says 'within 100 ms alone' "the spike is not reported"

# 4. LIMIT_MS moves the bar.
times_are mid 0.06 0.06
gate LIMIT_MS=50 || die "LIMIT_MS=50 failed the gate on 60 ms"
says 'SLOW mid .*advisory bar 50 ms' "LIMIT_MS=50 did not report 60 ms"

# 5. A busy test over its baseline plus the margin fails.
times_are slow 0.15 0.15
if against 'slow 100'; then die "a regression passed"; fi
says 'FAIL slow regressed: .*baseline bar 125 ms' "the regression is not named"

# 6. The same test within its baseline passes, and REGRESSION_MARGIN_MS moves the margin.
against 'slow 150' || die "a test matching its baseline failed"
says 'SLOW slow ' "the test matching its baseline is not reported"
against 'slow 100' REGRESSION_MARGIN_MS=60 || die "REGRESSION_MARGIN_MS=60 failed 150 ms over a 100 ms baseline"

# 7. A test the baseline does not name is reported, not failed.
against 'other 10' || die "a test without a baseline failed"
says 'slow is not in ' "the missing baseline entry is not reported"

# 8. A missing or malformed baseline fails.
if gate DURATION_BASELINE="$tmp/absent"; then die "a missing baseline passed"; fi
says 'is not a readable file' "the missing baseline file is not named"
if against 'slow fast'; then die "a malformed baseline passed"; fi
says 'baseline:1: ' "the malformed line is not named"

# 9. A run alone that reports no result fails.
: > "$tmp/silent"
if gate; then die "a run without a report passed"; fi
says 'FAIL slow: its run alone reported no result' "the silent test is not named"
rm -f -- "$tmp/silent" "$tmp/burn"

# 10. A test over the bar that waited rather than worked passes, over its baseline too.
times_are waiting 0.25 0.25
against 'waiting 10' || die "a waiting test failed the gate"
says 'waiting .* waited: ' "the wait is not reported"

# 11. A test that waits past the wall limit, as a sleep or a hang does, fails.
times_are asleep 2.1 2.1
if gate; then die "a 2100 ms wait passed"; fi
says 'FAIL asleep hung or slept' "the sleeping test is not named"
echo "unit-duration-gate: ok"
