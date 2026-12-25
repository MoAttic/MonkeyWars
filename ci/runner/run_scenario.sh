#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run one runner scenario against the shared read only packs (run_folder.sh).
# Usage: ci/runner/run_scenario.sh --run-root DIR --runner BIN --rom ROM --name NAME --timeout SECONDS -- RUNNER_ARG...
# The run folder is removed when the run passed and kept when it failed. The exit code is the run's own.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
. "$HERE/run_folder.sh"

root=""; runner=""; rom=""; name=""; timeout_s=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --) shift; break ;;
        --run-root | --runner | --rom | --name | --timeout) [ "$#" -ge 2 ] || run_die "$1 needs a value" ;;
        *) run_die "unknown option: $1" ;;
    esac
    case "$1" in
        --run-root) root=$2 ;;
        --runner) runner=$2 ;;
        --rom) rom=$2 ;;
        --name) name=$2 ;;
        --timeout) timeout_s=$2 ;;
    esac
    shift 2
done
[ -n "$root" ] || run_die "--run-root is required"
[ -n "$name" ] || run_die "--name is required"
[ -n "$timeout_s" ] || run_die "--timeout is required"
[ -x "$runner" ] || run_die "--runner names no program: $runner"
[ -f "$rom" ] || run_die "--rom names no file: $rom"

root=$(run_root "$root")
run_pack "$root" "$runner" "$rom" "$HERE/../.." "$timeout_s" 0
dir=$(run_new "$root" "$name")
echo "run folder: $dir"
rc=0
run_scenario "$dir" "$runner" "$timeout_s" "$@" || rc=$?
cat -- "$dir/out"
cat -- "$dir/err" >&2
if [ "$rc" -eq 0 ]; then
    rm -rf -- "$dir"
else
    echo "run failed (rc=$rc), folder kept: $dir" >&2
fi
exit "$rc"
