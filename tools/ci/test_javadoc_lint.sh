#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/javadoc-lint.sh on a scratch repository.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

mkdir -p "$tmp/tools/ci" "$tmp/code/old" "$tmp/code/new"
cp "$HERE/javadoc-lint.sh" "$tmp/tools/ci/javadoc-lint.sh"
cd "$tmp"
git init -q .
git config user.name lint
git config user.email lint@example.invalid
printf 'int old(int a) {\n    return a;\n}\n' > code/old/old.c
git add -A
git commit -q -m "chore: seed"

add_file() {
    printf '%s\n' "$2" > "code/new/$1"
    git add -A
    git commit -q -m "feat: add"
    CI_COMMITS=$(git rev-parse HEAD)
    export CI_COMMITS
}

expect_ok() {
    sh tools/ci/javadoc-lint.sh >/dev/null 2>"$tmp/err.txt" || {
        echo "FAIL: expected ok for $1: $(cat "$tmp/err.txt")" >&2
        exit 1
    }
}

expect_fail() {
    if sh tools/ci/javadoc-lint.sh >/dev/null 2>"$tmp/err.txt"; then
        echo "FAIL: expected rejection for $1" >&2
        exit 1
    fi
    grep -Fq "$2" "$tmp/err.txt" || {
        echo "FAIL: rejection for $1 did not say '$2': $(cat "$tmp/err.txt")" >&2
        exit 1
    }
}

add_file good.c '/**
 * Add two numbers.
 * @param a first number
 * @param b second number
 * @return the sum
 */
int Add(int a, int b) {
    return a + b;
}

/**
 * Reset the counter.
 */
static void Reset(void) {
}

/**
 * Call a callback over a table.
 * @param table the values
 * @param visit called once per value
 * @return the count visited
 */
int Visit(const int table[4], void (*visit)(int, int)) {
    return table[0] + (visit != 0);
}

/**
 * Wrapped signature.
 * @param first the first
 * @param second the second
 * @return zero
 */
int Wrapped(int first,
            int second)
{
    return first + second;
}

int Declared(int a);'
expect_ok "documented functions"

add_file nodoc.c 'int Bare(int a) {
    return a;
}'
expect_fail "a function with no comment" "Bare has no /** comment"

add_file plain.c '/* Not a javadoc block. */
int Plain(void) {
    return 1;
}'
expect_fail "a plain comment" "Plain has no /** comment"

add_file noparam.c '/**
 * Summary.
 * @param a first
 * @return sum
 */
int TwoArgs(int a, int b) {
    return a + b;
}'
expect_fail "a missing @param" "missing @param b"

add_file noreturn.c '/**
 * Summary.
 * @param a first
 */
int NoReturn(int a) {
    return a;
}'
expect_fail "a missing @return" "missing @return"

add_file nosummary.c '/**
 * @param a first
 * @return the value
 */
int NoSummary(int a) {
    return a;
}'
expect_fail "a missing summary" "no summary line"

git mv code/new/nodoc.c code/old/moved.c
git commit -q -m "refactor: move a file"
CI_COMMITS=$(git rev-parse HEAD)
export CI_COMMITS
expect_ok "a moved file"

printf 'int old(int a) {\n    return a + 1;\n}\n' > code/old/old.c
git add -A
git commit -q -m "fix: edit an old file"
CI_COMMITS=$(git rev-parse HEAD)
export CI_COMMITS
expect_ok "an edit of an old file"

echo "test_javadoc_lint: ok"
