#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/unit-duration-gate.sh with a faked ctest: no real test runs.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
GATE="$HERE/unit-duration-gate.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# The fake ctest copies $FAKE/first.xml for a whole run and $FAKE/again.xml for a run of one test (-R). A listing (-N)
# does nothing. With $FAKE/burn present a run of one test also costs well over 100 ms of CPU, as a busy test would.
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
    cp -- "$FAKE/again.xml" "$out"
    if [ -e "$FAKE/burn" ]; then
        i=0
        while [ "$i" -lt 600000 ]; do i=$((i + 1)); done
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

# 1. Every test within 100 ms passes.
junit fast 0.0421 > "$tmp/first.xml"
sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1 || { cat "$tmp/out"; echo "FAIL: a fast test failed the gate" >&2; exit 1; }

# 2. A test at 100.4 ms in a run alone, busy for over 100 ms of CPU, fails.
junit slow 0.1004 > "$tmp/first.xml"
junit slow 0.1004 > "$tmp/again.xml"
: > "$tmp/burn"
if sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1; then echo "FAIL: a 100.4 ms test passed" >&2; exit 1; fi
grep -q 'FAIL slow' "$tmp/out" || { cat "$tmp/out"; echo "FAIL: the slow test is not named" >&2; exit 1; }

# 3. A spike under load that is fast alone passes.
junit spike 0.25 > "$tmp/first.xml"
junit spike 0.03 > "$tmp/again.xml"
sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1 || { cat "$tmp/out"; echo "FAIL: a load spike failed the gate" >&2; exit 1; }
grep -q 'within 100 ms alone' "$tmp/out" || { cat "$tmp/out"; echo "FAIL: the spike is not reported" >&2; exit 1; }

# 4. LIMIT_MS moves the bar.
junit mid 0.06 > "$tmp/first.xml"
junit mid 0.06 > "$tmp/again.xml"
if LIMIT_MS=50 sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1; then echo "FAIL: LIMIT_MS=50 passed 60 ms" >&2; exit 1; fi

# 5. A test over the wall bar that waited rather than worked passes.
rm -f -- "$tmp/burn"
junit waiting 0.25 > "$tmp/first.xml"
junit waiting 0.25 > "$tmp/again.xml"
sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1 || { cat "$tmp/out"; echo "FAIL: a waiting test failed the gate" >&2; exit 1; }
grep -q 'waiting .* waited: ' "$tmp/out" || { cat "$tmp/out"; echo "FAIL: the wait is not reported" >&2; exit 1; }

# 6. A test that waits past the wall limit, as a sleep or a hang does, fails.
junit asleep 2.1 > "$tmp/first.xml"
junit asleep 2.1 > "$tmp/again.xml"
if sh "$GATE" "$tmp/build" 2 > "$tmp/out" 2>&1; then echo "FAIL: a 2100 ms wait passed" >&2; exit 1; fi
grep -q 'FAIL asleep' "$tmp/out" || { cat "$tmp/out"; echo "FAIL: the sleeping test is not named" >&2; exit 1; }
echo "unit-duration-gate: ok"
