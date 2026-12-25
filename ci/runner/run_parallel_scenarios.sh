#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run MonkeyWars runner scenarios in parallel against one shared read only pack cache (run_folder.sh).
# Usage: ci/runner/run_parallel_scenarios.sh --runner BIN --rom ROM --work DIR --run-root DIR [--source-dir DIR]
#            [--floors FILE | --no-floors] [--rebuild-cache] [--jobs N] [--timeout SECONDS]
#            [--scenarios NAME...] [--extra ARG...]
# Each scenario runs in its own folder under <run root>/runs, removed when it passed and kept when it failed.
# Writes <work>/parallel-summary.json, the reports and the logs, and exits 1 when any scenario fails.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
. "$HERE/run_folder.sh"
DEFAULT_SCENARIOS="4bot-demo-hopeless 1p-hopeless 2p-splitscreen-hopeless 4p-splitscreen-hopeless menus"

die() { echo "run_parallel_scenarios: $*" >&2; exit 2; }
need_value() { [ "$1" -ge 2 ] || die "$2 needs a value"; }

runner=""; rom=""; work=""; root=""; source_dir=$ROOT
floors=""; [ ! -f "$ROOT/tests/e2e/runner/fps-floors.txt" ] || floors="$ROOT/tests/e2e/runner/fps-floors.txt"
no_floors=0; rebuild=0; jobs=0; timeout_s=180; scenarios=""; extra=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --runner) need_value "$#" "$1"; runner=$2; shift 2 ;;
        --rom) need_value "$#" "$1"; rom=$2; shift 2 ;;
        --work) need_value "$#" "$1"; work=$2; shift 2 ;;
        --run-root) need_value "$#" "$1"; root=$2; shift 2 ;;
        --source-dir) need_value "$#" "$1"; source_dir=$2; shift 2 ;;
        --floors) need_value "$#" "$1"; floors=$2; shift 2 ;;
        --no-floors) no_floors=1; shift ;;
        --rebuild-cache) rebuild=1; shift ;;
        --jobs) need_value "$#" "$1"; jobs=$2; shift 2 ;;
        --timeout) need_value "$#" "$1"; timeout_s=$2; shift 2 ;;
        --scenarios)
            shift
            while [ "$#" -gt 0 ]; do
                case "$1" in --*) break ;; esac
                scenarios="$scenarios $1"; shift
            done ;;
        --extra) shift; extra=$*; set -- ;;
        *) die "unknown option: $1" ;;
    esac
done
[ -n "$runner" ] || die "--runner is required"
[ -n "$rom" ] || die "--rom is required"
[ -n "$work" ] || die "--work is required"
[ -n "$root" ] || die "--run-root is required"
[ -n "$scenarios" ] || scenarios=$DEFAULT_SCENARIOS
[ "$no_floors" = 0 ] || floors=""
[ -x "$runner" ] || die "runner is not executable: $runner"
[ -f "$rom" ] || die "no ROM at $rom"
for arg in $extra; do
    case $arg in --rom | --rom=* | --user-dir | --user-dir=*) die "--extra takes no $arg: runs read the shared packs" ;; esac
done

now() { date +%s.%N; }
elapsed() { awk -v a="$1" -v b="$2" 'BEGIN { printf "%.2f", b - a }'; }

mkdir -p "$work"
work=$(CDPATH= cd -- "$work" && pwd -P)
root=$(run_root "$root")
t_total=$(now)

run_pack "$root" "$runner" "$rom" "$source_dir" "$timeout_s" "$rebuild"
if [ "$PACK_EXTRACTED" = true ]; then
    echo "pack cache $PACK_KEY: extracted in ${PACK_SECONDS}s ($PACK_GAMES)"
else
    echo "pack cache $PACK_KEY: cache hit (0.00s) ($PACK_GAMES)"
fi

# Count the scenarios, then the worker count: min(scenarios, max(JOBS, 4)) unless --jobs is given.
count=0
for _s in $scenarios; do count=$((count + 1)); done
if [ "$jobs" -le 0 ]; then
    env_jobs=${JOBS:-4}
    [ "$env_jobs" -ge 4 ] || env_jobs=4
    jobs=$count
    [ "$jobs" -le "$env_jobs" ] || jobs=$env_jobs
fi
[ "$jobs" -ge 1 ] || jobs=1

res_dir=$work/results
rm -rf -- "$res_dir"
mkdir -p "$res_dir" "$work/reports"

# One scenario in its own run folder against the shared packs.
run_one() {
    sc=$1
    report=$work/reports/$sc.json
    log=$res_dir/$sc.log
    dir=$(run_new "$root" "$sc")
    set -- --runner "$sc" --runner-report "$report"
    [ -z "$floors" ] || set -- "$@" --runner-floors "$floors"
    # shellcheck disable=SC2086
    set -- "$@" $extra
    t0=$(now)
    rc=0
    run_scenario "$dir" "$runner" "$timeout_s" "$@" || rc=$?
    secs=$(elapsed "$t0" "$(now)")
    cat -- "$dir/out" "$dir/err" > "$log"
    summary=$(grep 'runner:' "$log" | tail -n 1 | sed 's/^[[:space:]]*//;s/[[:space:]]*$//' || true)
    tail_text=""
    kept=""
    if [ "$rc" -eq 0 ]; then
        rm -rf -- "$dir"
    else
        tail_text=$(tail -n 20 "$log")
        kept=$dir
    fi
    jq -n --arg scenario "$sc" --argjson rc "$rc" --argjson seconds "$secs" --arg report "$report" \
        --arg summary "$summary" --arg tail "$tail_text" --arg folder "$kept" \
        '{scenario: $scenario, rc: $rc, seconds: $seconds, report: $report, summary: $summary, tail: $tail,
          run_folder: $folder}' > "$res_dir/$sc.json"
}

pids=""
running=0
for sc in $scenarios; do
    if [ "$running" -ge "$jobs" ]; then
        oldest=${pids%% *}
        pids=${pids#"$oldest"}
        pids=${pids# }
        wait "$oldest" || true
        running=$((running - 1))
    fi
    run_one "$sc" &
    pids="${pids:+$pids }$!"
    running=$((running + 1))
done
for p in $pids; do wait "$p" || true; done

failed=0
for sc in $scenarios; do
    [ -s "$res_dir/$sc.json" ] || die "scenario $sc left no result"
    rc=$(jq -r .rc "$res_dir/$sc.json")
    if [ "$rc" -eq 0 ]; then status=PASS; else status="FAIL(rc=$rc)"; failed=$((failed + 1)); fi
    printf '  %-12s %-26s %6ss  %s\n' "$status" "$sc" "$(jq -r .seconds "$res_dir/$sc.json")" "$(jq -r .summary "$res_dir/$sc.json")"
    [ "$rc" -eq 0 ] || jq -r '.tail, "run folder kept: \(.run_folder)"' "$res_dir/$sc.json" >&2
done

total_s=$(elapsed "$t_total" "$(now)")
passed=$((count - failed))
# shellcheck disable=SC2046
jq -s --arg key "$PACK_KEY" --argjson extracted "$PACK_EXTRACTED" --argjson extract_s "$PACK_SECONDS" \
    --argjson jobs "$jobs" --argjson wall "$total_s" --argjson passed "$passed" --argjson failed "$failed" \
    '{cache_key: $key, cache_extracted: $extracted, extract_seconds: $extract_s, jobs: $jobs, wall_seconds: $wall,
      passed: $passed, failed: $failed, scenarios: .}' \
    $(for sc in $scenarios; do printf '%s ' "$res_dir/$sc.json"; done) > "$work/parallel-summary.json"
echo "parallel runner: $passed/$count passed in ${total_s}s (jobs=$jobs)"
[ "$failed" -eq 0 ]
