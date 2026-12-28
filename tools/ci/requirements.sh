#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Print entries of tools/ci/requirements.txt, one per line. The whole file is checked first: a bad line, an unknown role
# or an unknown name stops the run with nothing printed.
# Usage: sh tools/ci/requirements.sh apt ROLE...       the Debian packages of the roles
#        sh tools/ci/requirements.sh llvm ROLE...      the apt.llvm.org packages that carry the LLVM tools of the roles
#        sh tools/ci/requirements.sh toolchain NAME    the pinned version
#        sh tools/ci/requirements.sh dep NAME          the pinned repository@commit
set -eu
usage="usage: requirements.sh apt|llvm ROLE... | toolchain|dep NAME"
[ "$#" -ge 2 ] || { echo "$usage" >&2; exit 2; }
kind=$1
shift
case $kind in
    apt | llvm) ;;
    toolchain | dep) [ "$#" -eq 1 ] || { echo "$usage" >&2; exit 2; } ;;
    *) echo "$usage" >&2; exit 2 ;;
esac
LC_ALL=C awk -v kind="$kind" -v wanted="$*" '
    function bad(why) { printf "requirements: line %d: %s\n", NR, why > "/dev/stderr"; failed = 1 }
    # The apt.llvm.org package that carries a tool or runtime, with @ for the LLVM major.
    function carrier(tool) {
        if (tool == "clang" || tool == "clang++") return "clang-@"
        if (tool == "clang-tidy") return "clang-tidy-@"
        if (tool == "ld.lld") return "lld-@"
        if (tool == "llvm-ar" || tool == "llvm-ranlib" || tool == "llvm-strip") return "llvm-@"
        if (tool == "libclang-rt") return "libclang-rt-@-dev"
        return ""
    }
    /\r/ { bad("CR line ending"); next }
    /[^ -~]/ { bad("a tab or a character outside ASCII"); next }
    { sub(/(^| +)#.*$/, "") }
    NF == 0 { next }
    NF != 3 { bad("expected role kind item"); next }
    $1 !~ /^[a-z][a-z0-9_-]*$/ { bad("bad role " $1); next }
    $2 != "apt" && $2 != "llvm" && $2 != "toolchain" && $2 != "dep" && $2 != "tool" && $2 != "module" { bad("unknown kind " $2); next }
    ($1, $2, $3) in seen { bad("listed twice: " $1 " " $2 " " $3); next }
    { seen[$1, $2, $3] = 1; value = $3 }
    # What a build machine must have is for whoever picks the machine: it is checked here and never printed.
    $2 == "tool" || $2 == "module" {
        if ($3 !~ /^[A-Za-z0-9][A-Za-z0-9._+-]*$/) bad("bad " $2 " name " $3)
        next
    }
    $2 == "apt" && $3 !~ /^[a-z0-9][a-z0-9+.-]+(:(i386|arm64))?$/ { bad("bad package name " $3); next }
    $2 == "llvm" {
        value = carrier($3)
        if (value == "") { bad("unknown LLVM tool " $3); next }
    }
    $2 == "toolchain" && $3 !~ /^[a-z][a-z-]*=[a-z0-9][a-z0-9.-]*$/ { bad("expected name=version, got " $3); next }
    $2 == "dep" {
        commit = $3
        sub(/^.*@/, "", commit)
        if ($3 !~ /^[A-Za-z][A-Za-z0-9_]*=https:\/\/[^@]+@[0-9a-f]+$/ || length(commit) != 40) {
            bad("expected name=repository@commit, got " $3)
            next
        }
    }
    $2 == "toolchain" || $2 == "dep" {
        name = substr($3, 1, index($3, "=") - 1)
        if (($2, name) in pinned) bad("pinned twice: " name)
        pinned[$2, name] = substr($3, index($3, "=") + 1)
        next
    }
    { count++; kinds[count] = $2; roles[count] = $1; values[count] = value }
    END {
        if (!(("toolchain", "llvm") in pinned)) { print "requirements: no llvm toolchain pin" > "/dev/stderr"; failed = 1 }
        if (failed) exit 1
        total = split(wanted, want, " ")
        out = ""
        for (w = 1; w <= total; w++) {
            found = 0
            if (kind == "toolchain" || kind == "dep") {
                if ((kind, want[w]) in pinned) { found = 1; out = pinned[kind, want[w]] "\n" }
            } else for (i = 1; i <= count; i++) {
                if (kinds[i] != kind || roles[i] != want[w]) continue
                found = 1
                value = values[i]
                if (kind == "llvm") sub(/@/, pinned["toolchain", "llvm"], value)
                if (value in printed) continue
                printed[value] = 1
                out = out value "\n"
            }
            if (!found) { printf "requirements: no %s entry for %s\n", kind, want[w] > "/dev/stderr"; exit 1 }
        }
        printf "%s", out
    }' "$(dirname "$0")/requirements.txt"
