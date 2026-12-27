#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Ctrl+F n64 gate. Every tracked text file is searched for n64 in any case. A line is allowed when it names one of
# the genuine N64 options (Frag Tag Bug, Censored Models, Flyover Running, Controller Pak, Expansion Pak, N64 3 Point filter,
# the N64 Options tab with its Reset to N64 Experience and Screen Blur, a value marked "(N64)" and the lens of the cartridge)
# or a 64 bit name that holds those letters: Wine's Windows prefix or the C library's fopen64. A file is allowed when it is
# part of the ROM importer.
# Every other match is a leftover of the tearout.
# The tearout is done in waves, so the matches that are left are counted for each file in tools/ci/n64_gate_baseline.txt. The
# gate fails when a file has more matches than its row (a file without a row has none), and it asks for a lower row when a
# file has fewer, so the counts only go down.
# Usage: tools/ci/n64_gate.sh            check against the baseline
#        tools/ci/n64_gate.sh --list     print every match that is not allowed
#        tools/ci/n64_gate.sh --write    rewrite the baseline from the tree (a wave does this after it removed matches)
set -eu
cd "$(dirname "$0")/../.."
baseline=tools/ci/n64_gate_baseline.txt

allowed_lines='n64_gate|winearch=win64|fopen64|n64 3.?point|controller.?pak|expansion.?pak|frag.?tag.?bug|censored.?model|flyover.?run|n64[ _](options|experience|reset|preset|screen blur)|reset to n64|\(n64\)|sys_fov_n64|lens of the n64'
importer_files='packaging/native/(inst_rom|inst_portable|inst_manifest|inst_cart_plan|inst_paths|inst)\.[ch]|tools/ci/format_check\.c|tools/ci/(test_)?install_smoke\.c|packaging/native/tests/|tests/install/'

matches() {
    git grep -I -i -n n64 -- . ':!tools/ci/n64_gate.sh' ':!tools/ci/n64_gate_baseline.txt' |
        grep -v -i -E "^[^:]*:[0-9]+:.*($allowed_lines)" |
        grep -v -E "^($importer_files)[^:]*:" || true
}

counts() {
    matches | awk -F: '{ c[$1]++ } END { for (f in c) print c[f], f }' | LC_ALL=C sort -k2
}

case "${1:-}" in
--list)
    matches
    ;;
--write)
    counts > "$baseline"
    echo "n64 gate: baseline written, $(wc -l < "$baseline") files, $(awk '{ n += $1 } END { print n + 0 }' "$baseline") matches"
    ;;
"")
    now=$(mktemp)
    trap 'rm -f -- "$now"' EXIT
    counts > "$now"
    [ -f "$baseline" ] || : > "$baseline"
    awk '
        FILENAME == ARGV[1] { allowed[$2] = $1; next }
        { seen[$2] = 1 }
        { if ($1 > allowed[$2] + 0) { printf "n64 gate: %s has %d matches, %d are left from the tearout\n", $2, $1, allowed[$2] + 0; bad = 1 }
          else if ($1 < allowed[$2] + 0) { printf "n64 gate: %s has %d matches, its row says %d: run tools/ci/n64_gate.sh --write\n", $2, $1, allowed[$2]; bad = 1 } }
        END { for (f in allowed) if (!(f in seen)) { printf "n64 gate: %s has no matches, its row says %d: run tools/ci/n64_gate.sh --write\n", f, allowed[f]; bad = 1 }
              exit bad }
    ' "$baseline" "$now" || { echo "n64 gate: failed" >&2; exit 1; }
    echo "n64 gate: ok ($(wc -l < "$now") files with $(awk '{ n += $1 } END { print n + 0 }' "$now") matches left from the tearout)"
    ;;
*)
    echo "usage: tools/ci/n64_gate.sh [--list | --write]" >&2
    exit 2
    ;;
esac
