#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for .githooks/commit-msg single-line conventional commit enforcement.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
HOOK="$ROOT/.githooks/commit-msg"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

run_ok() {
    name=$1
    msg=$2
    printf '%s\n' "$msg" > "$tmp/msg.txt"
    if ! env -u GIT_AUTHOR_NAME -u GIT_AUTHOR_EMAIL -u GIT_COMMITTER_NAME -u GIT_COMMITTER_EMAIL \
        sh "$HOOK" "$tmp/msg.txt" >/dev/null 2>"$tmp/err.txt"; then
        echo "FAIL: expected accept for '$name', got: $(cat "$tmp/err.txt")" >&2
        exit 1
    fi
}

run_fail() {
    name=$1
    msg=$2
    want=${3:-}
    printf '%s\n' "$msg" > "$tmp/msg.txt"
    if env -u GIT_AUTHOR_NAME -u GIT_AUTHOR_EMAIL -u GIT_COMMITTER_NAME -u GIT_COMMITTER_EMAIL \
        sh "$HOOK" "$tmp/msg.txt" >/dev/null 2>"$tmp/err.txt"; then
        echo "FAIL: expected reject for '$name'" >&2
        exit 1
    fi
    if [ -n "$want" ] && ! grep -Fq "$want" "$tmp/err.txt"; then
        echo "FAIL: reject '$name' did not mention '$want', got: $(cat "$tmp/err.txt")" >&2
        exit 1
    fi
}

# --- Accepted cases ---
run_ok "plain subject" "fix(options): keep Cheats Back button responsive"
run_ok "subject with trailing blank lines" "feat(audio): enable stereo balance control

"
run_ok "subject with Fixes trailer" "fix(fast3d): clear fullscreen depth buffer

Fixes #123"
run_ok "subject with Closes trailer" "fix(linux): link against GLVND OpenGL

Closes #42"
run_ok "subject with Resolves trailer" "perf(render): cache static room geometry

Resolves #7"
run_ok "subject with lowercase colon trailer" "fix(ui): center pause menu cursor

closes: #19"
run_ok "subject with cross-repo trailer" "fix(ci): enforce release note bullet format

Fixes MoAttic/MonkeyWars#55"
run_ok "subject with git comments and verbose scissor" "fix(input): restore analog deadzone clamp
# Please enter the commit message for your changes.
# ------------------------ >8 ------------------------
diff --git a/foo.c b/foo.c
+a long diff body that must be ignored after scissor"

# CRLF line endings with valid closing trailer.
printf 'fix(settings): flush save file atomically\r\n\r\nFixes #88\r\n' > "$tmp/crlf.txt"
env -u GIT_AUTHOR_NAME -u GIT_AUTHOR_EMAIL -u GIT_COMMITTER_NAME -u GIT_COMMITTER_EMAIL \
    sh "$HOOK" "$tmp/crlf.txt"

# Valid single human author/committer environment.
printf 'fix(audio): avoid click on pause\n' > "$tmp/author.txt"
GIT_AUTHOR_NAME="mo" GIT_AUTHOR_EMAIL="me@itsmo.me" \
    GIT_COMMITTER_NAME="mo" GIT_COMMITTER_EMAIL="me@itsmo.me" \
    sh "$HOOK" "$tmp/author.txt"

# --- Rejected cases ---
run_fail "empty message" "" "empty commit message"
run_fail "comments only" "# just a comment" "empty commit message"
run_fail "missing scope" "fix: missing scope" "must match"
run_fail "uppercase type" "Fix(ui): wrong case" "must match"
run_fail "two sentences in subject" "fix(ui): fix button. Also fix menu" "single short sentence"
run_fail "subject over 100 chars" \
    "fix(options): this commit subject line is intentionally written to exceed the one hundred character limit" \
    "exceeds 100 characters"

# Multi-line / paragraph bodies must be rejected.
run_fail "single paragraph body" "fix(options): unwrap button widget for Cheats Back

SmpButton wraps Cheats Back rows in a button widget whose child holds the element." \
    "multi-line commit bodies are blocked"

run_fail "multi-paragraph novel body" "fix(options): unwrap button widget for Cheats Back

First long paragraph describing internal implementation details across many words.

Second paragraph adding regression test commentary." \
    "multi-line commit bodies are blocked"

run_fail "wrapped second line with no blank line" "fix(options): unwrap button widget
and continue on the next line" \
    "blank line"

run_fail "closing trailer without blank line" "fix(options): unwrap button widget
Fixes #123" \
    "blank line"

run_fail "two closing trailers" "fix(options): unwrap button widget

Fixes #123
Closes #124" \
    "multi-line commit bodies are blocked"

run_fail "closing trailer with trailing prose" "fix(options): unwrap button widget

Fixes #123 because the old wrapper broke captions" \
    "multi-line commit bodies are blocked"

run_fail "non-closing trailer" "fix(options): unwrap button widget

Signed-off-by: Example <example@example.com>" \
    "multi-line commit bodies are blocked"

run_fail "co-author trailer" "fix(options): unwrap button widget

Co-authored-by: Other <other@example.com>" \
    "co-author"

run_fail "AI credit in body" "fix(options): unwrap button widget

Generated with Copilot" \
    "AI credits"

# Author env var rejection.
printf 'fix(audio): avoid click on pause\n' > "$tmp/author.txt"
if GIT_AUTHOR_NAME="mo, other" GIT_AUTHOR_EMAIL="me@itsmo.me" \
    sh "$HOOK" "$tmp/author.txt" >/dev/null 2>&1; then
    echo "FAIL: expected reject for multi-author GIT_AUTHOR_NAME" >&2
    exit 1
fi

echo "test_commit_msg: ok"
