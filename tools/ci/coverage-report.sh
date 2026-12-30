#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The coverage of each file that a fuzz program covers. Usage: sh tools/ci/coverage-report.sh <build dir>
# It runs nothing: it reads the counters that the last local motech_fuzz_cold run left in the build. It writes
# <build dir>/fuzz/files.txt, the files that no input reached first and then the least covered. MoTech's list of the single
# functions stands beside it in cold.txt.
set -eu
[ "$#" -eq 1 ] || { echo "usage: coverage-report.sh <build dir>" >&2; exit 2; }
cd "$(dirname "$0")/../.."
fuzz=$1/fuzz
shown=40
counters=$fuzz/cold/all.profdata
[ -s "$counters" ] || { echo "coverage-report: $counters is missing: run the linux-x86_64-fuzz motech_fuzz_cold target first" >&2; exit 1; }
cov=$(clang -print-prog-name=llvm-cov)
rows=$fuzz/cold/files.lcov
: > "$rows"
while IFS= read -r library; do
    # The first object is an argument of its own and each other one follows -object.
    set --
    while IFS= read -r object; do
        [ "$#" -eq 0 ] || set -- "$@" -object
        set -- "$@" "$object"
    done < "$fuzz/libraries/$library"
    "$cov" export -format=lcov -summary-only "-instr-profile=$counters" "$@" >> "$rows"
done < "$fuzz/cold/libraries"
# A header stands in several libraries: its fullest row counts.
awk -F: -v root="$PWD/" '
    function percent(hit, all) { return all ? 100 * hit / all : 0 }
    /^SF:/ { file = substr($0, 4); if (index(file, root) == 1) file = substr(file, length(root) + 1) }
    /^FNF:/ { functions = $2 }
    /^FNH:/ { reached = $2 }
    /^BRF:/ { branches = $2 }
    /^BRH:/ { taken = $2 }
    /^end_of_record/ {
        if (functions > 0 && (!(file in seen) || reached > seen[file])) {
            seen[file] = reached
            row[file] = sprintf("%6.1f%% %5d/%-5d %6.1f%% %6d/%-6d  %s", percent(reached, functions), reached, functions,
                percent(taken, branches), taken, branches, file)
        }
        functions = reached = branches = taken = 0
    }
    END { for (file in row) print row[file] }
' "$rows" | sort -k1,1n -k3,3n -k5 > "$fuzz/cold/files.sorted"
awk '
    $1 == "0.0%" { cold++ }
    { split($2, of, "/"); functions += of[2]; reached += of[1]; split($4, by, "/"); branches += by[2]; taken += by[1] }
    END {
        printf "%d of %d files hold no function that ran, %d of %d functions and %d of %d branches ran\n", cold, NR, reached,
            functions, taken, branches
        print "functions reached    branches taken          file"
    }
' "$fuzz/cold/files.sorted" > "$fuzz/files.txt"
cat "$fuzz/cold/files.sorted" >> "$fuzz/files.txt"
sed "$((shown + 2))q" "$fuzz/files.txt"
echo "coverage-report: wrote $fuzz/files.txt"
