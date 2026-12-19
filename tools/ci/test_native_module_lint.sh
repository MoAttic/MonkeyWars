#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/native-module-lint.sh on a scratch repository.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
LINT="$HERE/native-module-lint.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

mkdir -p "$tmp/tools/ci" "$tmp/code/old" "$tmp/code/new"
cp "$LINT" "$tmp/tools/ci/native-module-lint.sh"
cd "$tmp"
git init -q .
git config user.name lint
git config user.email lint@example.invalid
printf '#if defined(VERSION_US_REV1)\nint old;\n#endif\n' > code/old/old.c
git add -A
git commit -q -m "chore: seed"

commit_added() {
    git add -A
    git commit -q -m "feat: add"
    CI_COMMITS=$(git rev-parse HEAD)
    export CI_COMMITS
}

expect_ok() {
    sh tools/ci/native-module-lint.sh >/dev/null 2>"$tmp/err.txt" || {
        echo "FAIL: expected ok for $1: $(cat "$tmp/err.txt")" >&2
        exit 1
    }
}

expect_fail() {
    if sh tools/ci/native-module-lint.sh >/dev/null 2>"$tmp/err.txt"; then
        echo "FAIL: expected rejection for $1" >&2
        exit 1
    fi
    grep -Fq "$2" "$tmp/err.txt" || {
        echo "FAIL: rejection for $1 did not name $2: $(cat "$tmp/err.txt")" >&2
        exit 1
    }
}

printf 'int clean(void) { return 1; }\n' > code/new/clean.c
commit_added
expect_ok "a clean new module"

printf '#if defined(VERSION_US_REV1)\nint a;\n#endif\n' > code/new/split.c
commit_added
expect_fail "a VERSION_ split" "code/new/split.c"

printf '#ifdef __BIG_ENDIAN__\nint b;\n#endif\n' > code/new/be.h
commit_added
expect_fail "a big-endian macro" "code/new/be.h"

printf '#if _MIPSEB\nint c;\n#endif\n' > code/new/mips.c
commit_added
expect_fail "a MIPS big-endian macro" "code/new/mips.c"

printf 'target_compile_definitions(x PRIVATE VERSION_US_REV1)\n' > code/new/CMakeLists.txt
commit_added
expect_fail "a VERSION_ compile definition" "code/new/CMakeLists.txt"

printf 'int still_old;\n#if defined(VERSION_US_REV1)\n#endif\n' >> code/old/old.c
commit_added
expect_ok "an edit of an old file"

mkdir -p tools/other
printf '#if defined(VERSION_X)\n#endif\n' > tools/other/outside.c
commit_added
expect_ok "a file outside code"

printf 'int version_text = 1;\n// VERSION_NOTE in a comment\n' > code/new/comment.c
commit_added
expect_ok "a non preprocessor mention"

echo "test_native_module_lint: ok"
