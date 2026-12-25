#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fast unit test for the spec wiki: required pages, markdown bounds, banned characters and the mirror workflow.
# Usage: sh tools/ci/test_wiki.sh
set -eu
cd "$(dirname "$0")/../.."

fail=0
bad() { echo "wiki: $*" >&2; fail=1; }

pages="Home _Sidebar Engine-Quirks-Erased Gameplay-Quirks-Preserved Movement-and-Feel-Spec Quake3-Clean-Code-Audit Source-Console-and-Loader Extensions"
for p in $pages; do
    [ -f "wiki/$p.md" ] || bad "missing wiki/$p.md"
done

for f in wiki/*.md docs/EngineQuirks.md; do
    [ -f "$f" ] || { bad "missing $f"; continue; }
    lines=$(wc -l < "$f")
    bytes=$(wc -c < "$f")
    [ "$lines" -le 150 ] || bad "$f has $lines lines, limit 150"
    [ "$bytes" -le 8192 ] || bad "$f has $bytes bytes, limit 8192"
    if LC_ALL=C grep -q "$(printf '\302\267')" "$f"; then bad "$f has a centered dot"; fi
    if LC_ALL=C grep -Eq "$(printf '\342\200[\224\223]')" "$f"; then bad "$f has a dash family character"; fi
done

# The pattern is assembled so this file itself carries none of the words.
leak="$(printf '%s|%s|%s' '\.a''bu' '\.git''ea' '/m''nt/')"
for f in wiki/*.md docs/EngineQuirks.md; do
    if grep -Eiq "$leak" "$f"; then bad "$f leaks a house reference"; fi
done

# Every wiki link target in the pages exists.
for f in wiki/*.md; do
    for target in $(grep -o '](\([A-Za-z0-9-]*\))' "$f" | sed 's/^](//; s/)$//'); do
        [ -f "wiki/$target.md" ] || bad "$f links missing page $target"
    done
done

wf=.github/workflows/wiki.yml
if [ ! -f "$wf" ]; then
    bad "missing $wf"
else
    grep -q 'workflow_dispatch' "$wf" || bad "$wf: no workflow_dispatch trigger"
    grep -q "'wiki/\*\*'" "$wf" || bad "$wf: no wiki/** path filter"
    grep -q 'branches: \[main\]' "$wf" || bad "$wf: not limited to main"
    grep -q 'contents: write' "$wf" || bad "$wf: no contents: write permission"
    grep -q 'github.token' "$wf" || bad "$wf: does not use the standard token"
    grep -q '\.wiki\.git' "$wf" || bad "$wf: does not push to the .wiki.git repository"
    if grep -q 'secrets\.' "$wf"; then bad "$wf: uses a secret"; fi
    if grep -Eiq "$leak" "$wf"; then bad "$wf: house reference"; fi
fi

[ "$fail" = 0 ] && echo "wiki: ok"
exit "$fail"
