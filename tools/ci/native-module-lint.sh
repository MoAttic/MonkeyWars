#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Newly written native modules under code/ carry one build with no VERSION_* compile split and no big-endian legacy macro.
# Only files added by the commits in CI_COMMITS (default: everything since the merge base with the trunk) are checked, so the
# old files that still hold such splits stay as they are until they are rewritten.
set -eu
cd "$(dirname "$0")/../.."

commits=${CI_COMMITS:-}
if [ -z "$commits" ]; then
    trunk=$(git for-each-ref --format='%(refname)' 'refs/remotes/*/main' 'refs/heads/main' | head -n 1)
    base=$([ -n "$trunk" ] && git merge-base HEAD "$trunk" 2>/dev/null || git rev-parse HEAD~1 2>/dev/null) || {
        echo "native-module-lint: no CI_COMMITS and no trunk ref to find the merge base" >&2
        exit 1
    }
    commits=$(git rev-list --no-merges "$base..HEAD")
fi

version_split='(^|[^A-Za-z0-9_])VERSION_[A-Z0-9_]+'
big_endian='(^|[^A-Za-z0-9_])(__BIG_ENDIAN__|__ORDER_BIG_ENDIAN__|_MIPSEB|__MIPSEB|__MIPSEB__|[A-Z0-9_]*BIG_?ENDIAN[A-Z0-9_]*)([^A-Za-z0-9_]|$)'
fail=0
for sha in $commits; do
    # No pathspec here: it would hide the other side of a rename, and a moved file is not a new one.
    # Assigned on its own so set -e stops on a commit git cannot read.
    added=$(git diff-tree -r -M --no-commit-id --name-only --diff-filter=A "$sha")
    for path in $added; do
        [ -f "$path" ] || continue
        case "$path" in
            code/*) ;;
            *) continue ;;
        esac
        case "$path" in
            *.c | *.h | *.cc | *.cpp | *.hpp)
                hits=$(grep -nE '^[[:space:]]*#' "$path" | grep -E "$version_split|$big_endian" || true) ;;
            */CMakeLists.txt | *.cmake)
                hits=$(grep -nE '(compile_definitions|add_definitions|-D)' "$path" | grep -E "$version_split" || true) ;;
            *) continue ;;
        esac
        if [ -n "$hits" ]; then
            printf '%s\n' "$hits" | sed "s|^|native-module-lint: $path:|" >&2
            fail=1
        fi
    done
done
if [ "$fail" -ne 0 ]; then
    echo "native-module-lint: a new native module under code/ must not split on VERSION_* or a big-endian legacy macro" >&2
    exit 1
fi
echo "native-module-lint: ok"
