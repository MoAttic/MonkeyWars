#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
check=$1
cc=$2
tree=$(mktemp -d)
trap 'rm -rf "$tree"' EXIT
cd "$tree"
mkdir -p lib licenses/libtest licenses/libleaf
touch licenses/libtest/copyright licenses/libleaf/copyright
echo 'int leaf(void) { return 0; }' > leaf.c
echo 'extern int leaf(void); int test(void) { return leaf(); }' > test.c
echo 'extern int test(void); int main(void) { return test(); }' > main.c
"$cc" -shared -fPIC leaf.c -o lib/libleaf.so
"$cc" -shared -fPIC test.c -Llib -lleaf -o lib/libtest.so
"$cc" main.c -Llib -ltest -Wl,-rpath-link,lib '-Wl,-rpath,$ORIGIN/lib' -o monkeywars.bin
"$check" .
reject() {
    result=0
    "$check" . "$@" || result=$?
    test "$result" = 1
}
"$cc" main.c -Llib -ltest -Wl,-rpath-link,lib -o badpath
reject --exe badpath
mv lib/libleaf.so .
reject
mv libleaf.so lib/
cp lib/libleaf.so lib/redundant.so
reject
rm lib/redundant.so
rm licenses/libleaf/copyright
reject
touch licenses/libleaf/copyright
printf '\000\000' | dd of=lib/libleaf.so bs=1 seek=18 conv=notrunc 2>/dev/null
reject
