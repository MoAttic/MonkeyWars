#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verifies that every changed file in a slice commit belongs to that slice in cmake/wave2_owners.txt.
set -eu

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
    echo "usage: tools/ci/owner-lint.sh <slice> [base-ref]" >&2
    exit 2
fi

slice="$1"
base="${2:-HEAD~1}"
root=$(git rev-parse --show-toplevel)
owners="$root/cmake/wave2_owners.txt"

if [ ! -f "$owners" ]; then
    echo "owner-lint: missing $owners" >&2
    exit 1
fi

fail=0
# Assigned on its own so set -e stops on a base git cannot read; a for list drops that status.
changed=$(git -C "$root" diff --name-only "$base"..HEAD)
for path in $changed; do
    matched=""
    while IFS=' ' read -r owner pattern; do
        case "$owner" in
            ""|\#*) continue ;;
        esac
        case "$path" in
            $pattern)
                matched="$owner"
                break
                ;;
        esac
    done < "$owners"
    if [ "$matched" != "$slice" ]; then
        echo "owner-lint: $path owned by '${matched:-unowned}', not '$slice'" >&2
        fail=1
    fi
done

exit "$fail"
