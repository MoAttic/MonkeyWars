#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for run_parallel_scenarios.sh: the warm pack cache key, the cache hit and the parallel run with a mock runner.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SCRIPT="$HERE/run_parallel_scenarios.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

fail() { echo "test_run_parallel_scenarios: $*" >&2; exit 1; }

printf 'ROMDATA-1234' > "$tmp/fake.z64"
mkdir -p "$tmp/src/packaging/native"
printf 'int version = 1;\n' > "$tmp/src/packaging/native/inst_export.c"

runner="$tmp/mock_runner"
printf '%s\n' '#!/bin/sh' 'user_dir=""; scenario=""; report=""; extract=0' \
    'while [ "$#" -gt 0 ]; do' \
    '    case "$1" in' \
    '        --extract-only) extract=1; shift ;;' \
    '        --user-dir) user_dir=$2; shift 2 ;;' \
    '        --runner) scenario=$2; shift 2 ;;' \
    '        --runner-report) report=$2; shift 2 ;;' \
    '        *) shift ;;' \
    '    esac' \
    'done' \
    'if [ "$extract" = 1 ]; then' \
    '    mkdir -p "$user_dir/games/ragewars"' \
    '    printf PK3MOCK > "$user_dir/games/ragewars/us-rev1.pk3"' \
    '    exit 0' \
    'fi' \
    '[ -f "$user_dir/games/ragewars/us-rev1.pk3" ] || { echo "missing warm packs hardlink" >&2; exit 3; }' \
    'if [ "$scenario" = fail-me ]; then echo "runner: scenario fail-me failed" >&2; exit 1; fi' \
    'printf "{\"ok\": true}" > "$report"' \
    'echo "runner: scenario $scenario passed"' > "$runner"
chmod 0755 "$runner"

run() { # work-dir, then script arguments
    w=$1; shift
    sh "$SCRIPT" --runner "$runner" --rom "$tmp/fake.z64" --work "$w" --cache-dir "$tmp/cache" \
        --source-dir "$tmp/src" --no-floors "$@"
}

# 1. The first run extracts the packs and passes every scenario in parallel.
run "$tmp/work1" --jobs 3 --scenarios 4bot-demo-hopeless 1p-hopeless menus > "$tmp/out1"
grep -Fq 'extracted in' "$tmp/out1" || fail "first run did not extract"
[ "$(jq -r .cache_extracted "$tmp/work1/parallel-summary.json")" = true ] || fail "summary: cache_extracted"
[ "$(jq -r .passed "$tmp/work1/parallel-summary.json")" = 3 ] || fail "summary: passed"
[ "$(jq -r .failed "$tmp/work1/parallel-summary.json")" = 0 ] || fail "summary: failed"
[ "$(jq -r '.scenarios | length' "$tmp/work1/parallel-summary.json")" = 3 ] || fail "summary: scenarios"
grep -Fq 'runner: scenario menus passed' "$tmp/out1" || fail "scenario summary line missing"
[ -f "$tmp/work1/reports/menus.json" ] || fail "no report for menus"

# 2. The second run hits the warm cache.
run "$tmp/work2" --jobs 3 --scenarios 4bot-demo-hopeless 1p-hopeless menus > "$tmp/out2"
grep -Fq 'cache hit' "$tmp/out2" || fail "second run did not hit the cache"
[ "$(jq -r .cache_extracted "$tmp/work2/parallel-summary.json")" = false ] || fail "summary: cache_extracted on a hit"
key1=$(jq -r .cache_key "$tmp/work1/parallel-summary.json")
[ "$key1" = "$(jq -r .cache_key "$tmp/work2/parallel-summary.json")" ] || fail "cache key changed with no input change"

# 3. A packaging change invalidates the key.
printf 'int version = 2;\n' > "$tmp/src/packaging/native/inst_export.c"
run "$tmp/work3" --scenarios menus > "$tmp/out3"
[ "$key1" != "$(jq -r .cache_key "$tmp/work3/parallel-summary.json")" ] || fail "key did not change with a packaging change"
grep -Fq 'extracted in' "$tmp/out3" || fail "changed key did not extract"

# 4. A failing scenario makes the run exit nonzero and is counted.
rc=0
run "$tmp/work4" --jobs 2 --scenarios menus fail-me > "$tmp/out4" 2> "$tmp/err4" || rc=$?
[ "$rc" -eq 1 ] || fail "failing scenario exited $rc, wanted 1"
[ "$(jq -r .failed "$tmp/work4/parallel-summary.json")" = 1 ] || fail "summary: failed count"
grep -Fq 'FAIL(rc=1)' "$tmp/out4" || fail "FAIL line missing"
grep -Fq 'scenario fail-me failed' "$tmp/err4" || fail "failure tail missing"

# 5. A missing required option and an unknown option fail fast.
rc=0
sh "$SCRIPT" --rom "$tmp/fake.z64" --work "$tmp/w5" > /dev/null 2>&1 || rc=$?
[ "$rc" -eq 2 ] || fail "missing --runner exited $rc, wanted 2"
rc=0
sh "$SCRIPT" --bogus > /dev/null 2>&1 || rc=$?
[ "$rc" -eq 2 ] || fail "unknown option exited $rc, wanted 2"

echo "test_run_parallel_scenarios: ok"
