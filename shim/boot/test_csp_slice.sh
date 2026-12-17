#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Regression check on fixtures/csp-audio-slice: every audio/pager/cartridge call lands on the exact same poll.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
FIXTURE="$HERE/fixtures/csp-audio-slice"

# 1. Verify the 6th and 7th Vhandler_HandleResourcePageRequest calls land on polls 2275 and 2276.
vhandler_oracle=$(jq -r 'select(.fn == "Vhandler_HandleResourcePageRequest") | .poll' "$FIXTURE/oracle.jsonl" | sort | uniq -c | awk '{print $2 ":" $1}' | tr '\n' ' ')
[ "$vhandler_oracle" = "2275:1 2276:1 " ] || { echo "FAIL: unexpected oracle Vhandler polls: $vhandler_oracle" >&2; exit 1; }

# 2. Verify every function's per-poll call counts match identically between oracle and port.
oracle_counts=$(jq -r '"\(.fn)\t\(.poll)"' "$FIXTURE/oracle.jsonl" | LC_ALL=C sort | uniq -c)
port_counts=$(jq -r '"\(.fn)\t\(.poll)"' "$FIXTURE/port.jsonl" | LC_ALL=C sort | uniq -c)
if [ "$oracle_counts" != "$port_counts" ]; then
    echo "FAIL: csp-audio-slice call counts differ between oracle and port" >&2
    exit 1
fi

echo "test_csp_slice: ok"
