#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
here=$(dirname "$0")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/src" "$work/include"

# A pointer alias is valid. A conflicting block declaration must fail even
# when no call survives optimization and the return width matches on i386.
printf '%s\n' 'typedef struct Node *Handle; Handle head; Handle load(Handle h) { return h; }' > "$work/src/a.c"
printf '%s\n' 'extern void *load(void *);' > "$work/src/b.c"
sh "$here/abi.sh" "$work" "$work" 1

reject() {
    printf '%s\n' "$1" > "$work/src/b.c"
    if sh "$here/abi.sh" "$work" "$work" 1 > "$work/error" 2>&1; then
        echo "ABI gate accepted $1" >&2
        exit 1
    fi
    grep -F -- "$2" "$work/error" || { cat "$work/error" >&2; exit 1; }
}
reject 'void f(void) { extern int load(void *); }' 'load pointer/integer mismatch at position 0'
reject 'extern void *load(unsigned int);' 'load pointer/integer mismatch at position 1'
reject 'extern void *load(void *); int f(void) { return ((int (*)(void *))load)(0); }' 'load pointer/integer mismatch at position 0'
reject 'extern unsigned int head;' 'head pointer/integer mismatch at position 0'
reject 'int f(void) { return missing(); }' '-Wimplicit-function-declaration'
reject 'int f(int i) { return i++ + i; }' '-Wunsequenced'
reject 'int f(void *p) { return p; }' '-Wint-conversion'
reject 'int f(void) { int i; return i; }' '-Wuninitialized'
reject 'int f(void) {}' '-Wreturn-type'
