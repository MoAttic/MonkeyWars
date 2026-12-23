#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run MonkeyWars runner scenarios in parallel with a content-hashed warm pack cache.
# Usage: ci/runner/run_parallel_scenarios.sh --runner BIN --rom ROM --work DIR [--cache-dir DIR] [--source-dir DIR]
#            [--floors FILE | --no-floors] [--rebuild-cache] [--jobs N] [--timeout SECONDS]
#            [--scenarios NAME...] [--extra ARG...]
# The ROM packs are extracted once into <cache-dir>/<key> and hardlinked into one isolated user dir per scenario.
# The key hashes the ROM plus packaging/native sources of --source-dir, or the runner binary without that folder.
# Writes <work>/parallel-summary.json and exits 1 when any scenario fails.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
DEFAULT_SCENARIOS="4bot-demo-hopeless 1p-hopeless 2p-splitscreen-hopeless 4p-splitscreen-hopeless menus"

die() { echo "run_parallel_scenarios: $*" >&2; exit 2; }
need_value() { [ "$1" -ge 2 ] || die "$2 needs a value"; }

runner=""; rom=""; work=""; cache_dir=""; source_dir=$ROOT
floors=""; [ ! -f "$ROOT/tests/e2e/runner/fps-floors.txt" ] || floors="$ROOT/tests/e2e/runner/fps-floors.txt"
no_floors=0; rebuild=0; jobs=0; timeout_s=180; scenarios=""; extra=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --runner) need_value "$#" "$1"; runner=$2; shift 2 ;;
        --rom) need_value "$#" "$1"; rom=$2; shift 2 ;;
        --work) need_value "$#" "$1"; work=$2; shift 2 ;;
        --cache-dir) need_value "$#" "$1"; cache_dir=$2; shift 2 ;;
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
[ -n "$scenarios" ] || scenarios=$DEFAULT_SCENARIOS
[ "$no_floors" = 0 ] || floors=""
[ -x "$runner" ] || die "runner is not executable: $runner"
[ -f "$rom" ] || die "no ROM at $rom"

now() { date +%s.%N; }
elapsed() { awk -v a="$1" -v b="$2" 'BEGIN { printf "%.2f", b - a }'; }

mkdir -p "$work"
work=$(CDPATH= cd -- "$work" && pwd -P)
[ -n "$cache_dir" ] || cache_dir=$work/pack-cache
mkdir -p "$cache_dir"
t_total=$(now)

# A short content hash from the ROM and either the packaging/native sources or the runner binary.
cache_key() {
    pkg=$source_dir/packaging/native
    {
        sha256sum -- "$rom"
        if [ -d "$pkg" ]; then
            (cd "$pkg" && find . -type f \( -name '*.c' -o -name '*.h' -o -name '*.H' \) | LC_ALL=C sort |
                while IFS= read -r f; do printf '%s\n' "$f"; sha256sum -- "$f"; done)
        else
            sha256sum -- "$runner"
        fi
    } | sha256sum | cut -c1-16
}

pk3_count() {
    if [ -d "$1" ]; then find "$1" -type f -name '*.pk3' | grep -c . || true; else echo 0; fi
}

key=$(cache_key)
entry=$cache_dir/$key
games_dir=$entry/games
extracted=false
extract_s=0.00
if [ "$rebuild" = 0 ] && [ -f "$entry/.ready" ] && [ "$(pk3_count "$games_dir")" -gt 0 ]; then
    echo "pack cache $key: cache hit (0.00s) ($games_dir)"
else
    staging=$entry.tmp.$$
    rm -rf -- "$staging"
    mkdir -p "$staging/roms"
    cp -- "$rom" "$staging/roms/"
    t0=$(now)
    rc=0
    # The roms inbox extracts the packs at startup. The short menus scenario then ends the run.
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$timeout_s" "$runner" --runner menus \
        --runner-report "$staging.json" --user-dir "$staging" > "$staging.log" 2>&1 || rc=$?
    extract_s=$(elapsed "$t0" "$(now)")
    if [ "$rc" -ne 0 ]; then
        echo "pack extraction failed (rc=$rc):" >&2
        cat -- "$staging.log" >&2
        rm -rf -- "$staging" "$staging.log" "$staging.json"
        exit 1
    fi
    rm -f -- "$staging.log" "$staging.json"
    if [ "$(pk3_count "$staging/games")" -eq 0 ]; then
        rm -rf -- "$staging"
        echo "pack extraction succeeded but produced no .pk3 packs under $staging/games" >&2
        exit 1
    fi
    printf '%s\n' "$key" > "$staging/.ready"
    rm -rf -- "$entry"
    mv -- "$staging" "$entry"
    extracted=true
    echo "pack cache $key: extracted in ${extract_s}s ($games_dir)"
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

# One scenario against the shared warm packs, with its own user dir of hardlinked packs.
run_one() {
    sc=$1
    user_dir=$work/user-$sc
    report=$work/reports/$sc.json
    log=$res_dir/$sc.log
    rm -rf -- "$user_dir"
    mkdir -p "$user_dir"
    (cd "$games_dir" && find . -type f -name '*.pk3' | LC_ALL=C sort) | while IFS= read -r rel; do
        mkdir -p "$user_dir/games/$(dirname -- "$rel")"
        ln -- "$games_dir/$rel" "$user_dir/games/$rel" 2>/dev/null || cp -p -- "$games_dir/$rel" "$user_dir/games/$rel"
    done
    set -- --runner "$sc" --runner-report "$report" --user-dir "$user_dir"
    [ -z "$floors" ] || set -- "$@" --runner-floors "$floors"
    # shellcheck disable=SC2086
    set -- "$@" $extra
    t0=$(now)
    rc=0
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$timeout_s" "$runner" "$@" > "$log" 2>&1 || rc=$?
    secs=$(elapsed "$t0" "$(now)")
    summary=$(grep 'runner:' "$log" | tail -n 1 | sed 's/^[[:space:]]*//;s/[[:space:]]*$//' || true)
    tail_text=""
    [ "$rc" -eq 0 ] || tail_text=$(tail -n 20 "$log")
    jq -n --arg scenario "$sc" --argjson rc "$rc" --argjson seconds "$secs" --arg report "$report" \
        --arg summary "$summary" --arg tail "$tail_text" \
        '{scenario: $scenario, rc: $rc, seconds: $seconds, report: $report, summary: $summary, tail: $tail}' \
        > "$res_dir/$sc.json"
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
    [ "$rc" -eq 0 ] || jq -r .tail "$res_dir/$sc.json" >&2
done

total_s=$(elapsed "$t_total" "$(now)")
passed=$((count - failed))
# shellcheck disable=SC2046
jq -s --arg key "$key" --argjson extracted "$extracted" --argjson extract_s "$extract_s" --argjson jobs "$jobs" \
    --argjson wall "$total_s" --argjson passed "$passed" --argjson failed "$failed" \
    '{cache_key: $key, cache_extracted: $extracted, extract_seconds: $extract_s, jobs: $jobs, wall_seconds: $wall,
      passed: $passed, failed: $failed, scenarios: .}' \
    $(for sc in $scenarios; do printf '%s ' "$res_dir/$sc.json"; done) > "$work/parallel-summary.json"
echo "parallel runner: $passed/$count passed in ${total_s}s (jobs=$jobs)"
[ "$failed" -eq 0 ]
