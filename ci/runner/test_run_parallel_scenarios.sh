#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for run_parallel_scenarios.sh and run_scenario.sh with a mock runner: the shared read only pack, a run that
# lays zero .pk3 copies, the removal of passing run folders and the keeping of failed ones.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SCRIPT="$HERE/run_parallel_scenarios.sh"
ONE="$HERE/run_scenario.sh"
tmp=$(mktemp -d)
tmp=$(CDPATH= cd -- "$tmp" && pwd -P)
trap 'chmod -R u+w -- "$tmp"; rm -rf -- "$tmp"' EXIT

fail() { echo "test_run_parallel_scenarios: $*" >&2; exit 1; }

printf 'ROMDATA-1234' > "$tmp/fake.z64"
mkdir -p "$tmp/src/packaging/native"
printf 'int version = 1;\n' > "$tmp/src/packaging/native/inst_export.c"

# The mock extracts a pack when its user folder has a ROM inbox. A scenario run must find a link to a read only pack, no
# .pk3 file of its own and no ROM.
runner="$tmp/mock_runner"
printf '%s\n' '#!/bin/sh' 'user_dir=""; scenario=""; report=""' \
    'while [ "$#" -gt 0 ]; do' \
    '    case "$1" in' \
    '        --user-dir) user_dir=$2; shift 2 ;;' \
    '        --runner) scenario=$2; shift 2 ;;' \
    '        --runner-report) report=$2; shift 2 ;;' \
    '        --rom) echo "a run got the ROM" >&2; exit 4 ;;' \
    '        *) shift ;;' \
    '    esac' \
    'done' \
    'if [ -d "$user_dir/roms" ]; then' \
    '    mkdir -p "$user_dir/games/ragewars"' \
    '    printf PK3MOCK > "$user_dir/games/ragewars/us-rev1.pk3"' \
    '    exit 0' \
    'fi' \
    'pk3="$user_dir/games/ragewars/us-rev1.pk3"' \
    '[ -L "$pk3" ] && [ "$(cat "$pk3")" = PK3MOCK ] || { echo "no link to the shared pack" >&2; exit 3; }' \
    '[ -z "$(find "$user_dir" -type f -name "*.pk3")" ] || { echo "the run holds a pack copy" >&2; exit 5; }' \
    '[ -z "$(find -L "$pk3" -perm /222)" ] || { echo "the shared pack is writable" >&2; exit 6; }' \
    'if [ "$scenario" = fail-me ]; then echo "runner: scenario fail-me failed" >&2; exit 1; fi' \
    'if [ "$scenario" = refuse-me ]; then echo "music refused" >&2; fi' \
    '[ -z "$report" ] || printf "{\"ok\": true}" > "$report"' \
    'echo "runner: scenario $scenario passed"' > "$runner"
chmod 0755 "$runner"

run() { # work-dir, then script arguments
    w=$1; shift
    sh "$SCRIPT" --runner "$runner" --rom "$tmp/fake.z64" --work "$w" --run-root "$tmp/root" \
        --source-dir "$tmp/src" --no-floors "$@"
}
run_folders() { find "$tmp/root/runs" -mindepth 1 -maxdepth 1 -name "$1.*"; }
pack_files() { find "$tmp" -type f -name '*.pk3' | grep -c . || true; }

# 1. The first run extracts the pack once, passes every scenario in parallel and leaves no run folder and no copy.
run "$tmp/work1" --jobs 3 --scenarios 4bot-demo-hopeless 1p-hopeless menus > "$tmp/out1"
grep -Fq 'extracted in' "$tmp/out1" || fail "first run did not extract"
[ "$(jq -r .cache_extracted "$tmp/work1/parallel-summary.json")" = true ] || fail "summary: cache_extracted"
[ "$(jq -r .passed "$tmp/work1/parallel-summary.json")" = 3 ] || fail "summary: passed"
[ "$(jq -r .failed "$tmp/work1/parallel-summary.json")" = 0 ] || fail "summary: failed"
[ "$(jq -r '.scenarios | length' "$tmp/work1/parallel-summary.json")" = 3 ] || fail "summary: scenarios"
grep -Fq 'runner: scenario menus passed' "$tmp/out1" || fail "scenario summary line missing"
[ -f "$tmp/work1/reports/menus.json" ] || fail "no report for menus"
[ -z "$(run_folders '*')" ] || fail "a passing run folder was kept"
[ "$(pack_files)" -eq 1 ] || fail "running scenarios laid a pack copy: $(pack_files) packs"

# 2. The second run hits the shared pack.
run "$tmp/work2" --jobs 3 --scenarios 4bot-demo-hopeless 1p-hopeless menus > "$tmp/out2"
grep -Fq 'cache hit' "$tmp/out2" || fail "second run did not hit the cache"
[ "$(jq -r .cache_extracted "$tmp/work2/parallel-summary.json")" = false ] || fail "summary: cache_extracted on a hit"
key1=$(jq -r .cache_key "$tmp/work1/parallel-summary.json")
[ "$key1" = "$(jq -r .cache_key "$tmp/work2/parallel-summary.json")" ] || fail "cache key changed with no input change"
[ "$(pack_files)" -eq 1 ] || fail "a cache hit laid a pack copy"

# 3. A packaging change invalidates the key.
printf 'int version = 2;\n' > "$tmp/src/packaging/native/inst_export.c"
run "$tmp/work3" --scenarios menus > "$tmp/out3"
[ "$key1" != "$(jq -r .cache_key "$tmp/work3/parallel-summary.json")" ] || fail "key did not change with a packaging change"
grep -Fq 'extracted in' "$tmp/out3" || fail "changed key did not extract"
run "$tmp/work3b" --rebuild-cache --scenarios menus > "$tmp/out3b"
grep -Fq 'extracted in' "$tmp/out3b" || fail "rebuild did not extract"
[ "$(pack_files)" -eq 2 ] || fail "wanted one pack a key"

# 4. A failing scenario exits nonzero and keeps its folder alone. The folder holds its output and a link, no copy.
rc=0
run "$tmp/work4" --jobs 2 --scenarios menus fail-me > "$tmp/out4" 2> "$tmp/err4" || rc=$?
[ "$rc" -eq 1 ] || fail "failing scenario exited $rc, wanted 1"
[ "$(jq -r .failed "$tmp/work4/parallel-summary.json")" = 1 ] || fail "summary: failed count"
grep -Fq 'FAIL(rc=1)' "$tmp/out4" || fail "FAIL line missing"
grep -Fq 'scenario fail-me failed' "$tmp/err4" || fail "failure tail missing"
kept=$(run_folders fail-me)
[ -d "$kept" ] || fail "the failed run folder is gone"
[ -z "$(run_folders menus)" ] || fail "the passing run folder was kept"
[ "$(jq -r '.scenarios[] | select(.scenario == "fail-me").run_folder' "$tmp/work4/parallel-summary.json")" = "$kept" ] ||
    fail "summary: run_folder"
grep -Fq 'scenario fail-me failed' "$kept/err" || fail "the kept folder lost its output"
[ -L "$kept/user/games/ragewars/us-rev1.pk3" ] || fail "the kept folder holds no link"
[ "$(pack_files)" -eq 2 ] || fail "a failed run laid a pack copy"

# 5. One scenario through run_scenario.sh: a pass removes the folder, a failure or a refusal keeps it.
one() { # name
    sh "$ONE" --run-root "$tmp/root" --runner "$runner" --rom "$tmp/fake.z64" --name "$1" --timeout 20 -- --runner "$1"
}
one solo > "$tmp/out5" 2>&1 || fail "run_scenario failed a passing run"
grep -Fq 'runner: scenario solo passed' "$tmp/out5" || fail "run_scenario lost the output"
[ -z "$(run_folders solo)" ] || fail "run_scenario kept a passing folder"
rc=0
one refuse-me > "$tmp/out5" 2>&1 || rc=$?
[ "$rc" -eq 1 ] || fail "a refused run exited $rc, wanted 1"
[ -d "$(run_folders refuse-me)" ] || fail "the refused run folder is gone"
[ "$(pack_files)" -eq 3 ] || fail "run_scenario laid a pack copy"

# 6. A missing or superseded option, or a ROM for a run, fails fast.
usage() { # wanted-message, then a command
    want=$1; shift
    rc=0
    "$@" > "$tmp/out6" 2>&1 || rc=$?
    [ "$rc" -eq 2 ] || fail "$want: exited $rc, wanted 2"
    grep -Fq -- "$want" "$tmp/out6" || fail "no message: $want"
}
usage '--runner is required' sh "$SCRIPT" --rom "$tmp/fake.z64" --work "$tmp/w6"
usage '--run-root is required' sh "$SCRIPT" --runner "$runner" --rom "$tmp/fake.z64" --work "$tmp/w6"
usage 'unknown option: --cache-dir' sh "$SCRIPT" --cache-dir "$tmp/cache"
usage '--extra takes no --rom' run "$tmp/w6" --extra --rom "$tmp/fake.z64"
usage '--run-root is required' sh "$ONE" --runner "$runner" --rom "$tmp/fake.z64" --name x --timeout 20
usage 'a run takes no --rom' sh "$ONE" --run-root "$tmp/root" --runner "$runner" --rom "$tmp/fake.z64" --name x \
    --timeout 20 -- --rom "$tmp/fake.z64"

# 6. A work folder with a space in its name, and the same ROM at another path hits the cache.
mv "$tmp/fake.z64" "$tmp/moved.z64"
sh "$SCRIPT" --runner "$runner" --rom "$tmp/moved.z64" --work "$tmp/work 6" --cache-dir "$tmp/cache" \
    --source-dir "$tmp/src" --no-floors --scenarios menus > "$tmp/out6"
grep -Fq 'cache hit' "$tmp/out6" || fail "a moved ROM missed the cache"
[ "$(jq -r .passed "$tmp/work 6/parallel-summary.json")" = 1 ] || fail "summary: work folder with a space"

echo "test_run_parallel_scenarios: ok"
