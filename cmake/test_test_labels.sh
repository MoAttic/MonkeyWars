#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify every CTest declared across CMake files carries a label run by tools/ci/check.sh, or one of the layer labels
# audit, slice and permutation (cmake/test_layers.cmake and tests/e2e/runner/CMakeLists.txt).
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)

# 1. Gate labels in tools/ci/check.sh must be {unit, iface, install, image, e2e} and the layers audit and slice.
gate_labels=$(awk '/^ctest[[:space:]]/ && /-L[[:space:]]+/ {
    for (i = 1; i < NF; i++) if ($i == "-L") print $(i + 1)
}' "$ROOT/tools/ci/check.sh" | LC_ALL=C sort -u | tr '\n' ' ')
[ "$gate_labels" = "audit e2e iface image install slice unit " ] || {
    echo "FAIL: unexpected gate labels in tools/ci/check.sh: '$gate_labels'" >&2
    exit 1
}

# 2. Scan every tracked CMakeLists.txt and *.cmake file for add_test(NAME ...) and verify labels. Files under
# code/<subsys>/tests and tests/e2e/<suite> are labelled unit and e2e by cmake/test_discovery.cmake, so they set none.
fail=0
# Listed first: set -e does not see a git that fails inside the word list of a for loop, which would pass with no file read.
files=$(git -C "$ROOT" ls-files '*CMakeLists.txt' '*.cmake')
[ -n "$files" ] || {
    echo "FAIL: git lists no CMake file under $ROOT" >&2
    exit 1
}
for rel in $files; do
    case "$rel" in
        code/*/tests/CMakeLists.txt | tests/e2e/*/CMakeLists.txt) continue ;;
    esac
    f="$ROOT/$rel"
    if ! awk -v rel="$rel" '
    BEGIN { RS = "\0"; ORS = "" }
    {
        # Strip line comments cleanly line by line.
        n = split($0, lines, "\n")
        clean = ""
        for (i = 1; i <= n; i++) {
            l = lines[i]
            sub(/#.*$/, "", l)
            clean = clean l "\n"
        }
        # Collect add_test(NAME <name>
        s = clean
        while (match(s, /add_test\([[:space:]]*NAME[[:space:]]+[^[:space:])]+/)) {
            tok = substr(s, RSTART, RLENGTH)
            sub(/^add_test\([[:space:]]*NAME[[:space:]]+/, "", tok)
            tests[tok] = 1
            s = substr(s, RSTART + RLENGTH)
        }
        # Collect directory-level TESTS variables
        s = clean
        while (match(s, /get_property\([[:space:]]*[A-Za-z0-9_]+[[:space:]]+DIRECTORY[[:space:]]+PROPERTY[[:space:]]+TESTS[[:space:]]*\)/)) {
            tok = substr(s, RSTART, RLENGTH)
            sub(/^get_property\([[:space:]]*/, "", tok)
            sub(/[[:space:]].*$/, "", tok)
            dirvars[tok] = 1
            s = substr(s, RSTART + RLENGTH)
        }
        # Collect set_tests_properties(... PROPERTIES ... LABELS ...)
        s = clean
        while (match(s, /set_tests_properties\([^)]*\)/)) {
            call = substr(s, RSTART, RLENGTH)
            s = substr(s, RSTART + RLENGTH)
            if (call !~ /PROPERTIES/ || call !~ /LABELS[[:space:]]+/) continue
            pidx = index(call, "PROPERTIES")
            targets = substr(call, 22, pidx - 22)
            props = substr(call, pidx + 10)
            sub(/\)$/, "", props)
            if (!match(props, /LABELS[[:space:]]+"?[A-Za-z0-9_;]+"?/)) continue
            lstr = substr(props, RSTART, RLENGTH)
            sub(/^LABELS[[:space:]]+/, "", lstr)
            gsub(/"/, "", lstr)
            # Check if any gate label is present
            ok = 0
            nl = split(lstr, la, ";")
            for (j = 1; j <= nl; j++) {
                if (la[j] == "unit" || la[j] == "iface" || la[j] == "install" || la[j] == "image" || la[j] == "slice" || la[j] == "audit" || la[j] == "permutation") ok = 1
            }
            if (!ok) continue
            nt = split(targets, ta, /[[:space:]]+/)
            for (j = 1; j <= nt; j++) {
                t = ta[j]
                if (t == "") continue
                if (t ~ /^\$\{[A-Za-z0-9_]+\}$/) {
                    vn = substr(t, 3, length(t) - 3)
                    if (vn in dirvars) {
                        for (k in tests) labelled[k] = 1
                    } else {
                        labelled[t] = 1
                    }
                } else {
                    labelled[t] = 1
                }
            }
        }
        miss = 0
        for (k in tests) {
            if (!(k in labelled)) {
                printf "FAIL: %s declares test %s without a gate label\n", rel, k > "/dev/stderr"
                miss = 1
            }
        }
        exit miss
    }' "$f"; then
        fail=1
    fi
done

[ "$fail" -eq 0 ] || exit 1
echo "test_test_labels: ok"
