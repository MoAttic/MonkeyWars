#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/runner-slice.sh with a faked ctest: no real scenario runs.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

repo="$tmp/repo"
mkdir -p "$repo/tools/ci" "$repo/code" "$repo/docs" "$repo/tests/e2e/runner" "$repo/build/tests/e2e/runner"
cp -- "$HERE/runner-slice.sh" "$repo/tools/ci/runner-slice.sh"
printf 'int a;\n' > "$repo/code/a.c"
printf 'floors\n' > "$repo/tests/e2e/runner/fps-floors.txt"
printf 'notes\n' > "$repo/docs/a.md"
printf 'build/\n' > "$repo/.gitignore"
git -C "$repo" init -q
git -C "$repo" config user.name mo
git -C "$repo" config user.email me@itsmo.me
git -C "$repo" add -A
git -C "$repo" commit -q -m base
base=$(git -C "$repo" rev-parse HEAD)
printf 'runner one\n' > "$repo/build/monkeywars_runner"
printf 'scenarios\n' > "$repo/build/tests/e2e/runner/CTestTestfile.cmake"
printf 'rom\n' > "$tmp/rom.z64"

cat > "$tmp/ctest" <<'EOF'
#!/bin/sh
echo "$*" >> "$FAKE_LOG"
exit "${FAKE_RC:-0}"
EOF
chmod +x "$tmp/ctest"
FAKE_LOG="$tmp/log"
CTEST="$tmp/ctest"
export FAKE_LOG CTEST
stamp="$repo/build/runner-slice-passed.cksum"
run() { : > "$FAKE_LOG"; sh "$repo/tools/ci/runner-slice.sh" build "$@" 2 > "$tmp/out" 2>&1; }
die() { cat "$tmp/out"; echo "FAIL: $1" >&2; exit 1; }
ran() { [ -s "$FAKE_LOG" ]; }

export RAGE_DECOMP_ROM="$tmp/rom.z64"

# 1. No render, audio or layout change: skipped.
printf 'more notes\n' >> "$repo/docs/a.md"
run "$base" 0 || die "an unrelated change failed"
if ran; then die "ctest ran with no code change"; fi
grep -q 'skipped, no render' "$tmp/out" || die "the skip is not reported"

# 2. Without a ROM nothing runs, the output says so and no pass is recorded.
printf 'int a2;\n' > "$repo/code/a.c"
(unset RAGE_DECOMP_ROM; run "$base" 0) || die "a run with no ROM failed"
grep -q 'NOT RUN, RAGE_DECOMP_ROM is unset' "$tmp/out" || die "the missing ROM is not reported"
[ ! -f "$stamp" ] || die "a run with no ROM recorded a pass"

# 3. A code change runs the scenarios, fails on an empty selection and records the pass.
run "$base" 0 || die "a passing run failed"
grep -q -- "-R ^runner_ --no-tests=error" "$FAKE_LOG" || die "wrong ctest call"
[ -s "$stamp" ] || die "no pass recorded"

# 4. The same inputs are not run again, also under full.
run "$base" 1 || die "an up to date run failed"
if ran; then die "ctest ran again on the same inputs"; fi
grep -q 'up to date' "$tmp/out" || die "the reuse is not reported"

# 5. A new runner program runs again. A failing run fails and drops the pass.
printf 'runner two\n' > "$repo/build/monkeywars_runner"
if (export FAKE_RC=8; run FULL 0); then die "a failing ctest passed"; fi
ran || die "a new runner program did not run"
[ ! -f "$stamp" ] || die "a failing run kept a pass"

# 6. A ROM path with no file and a tree with no runner program stop the run.
if (export RAGE_DECOMP_ROM="$tmp/none.z64"; run FULL 0); then die "a missing ROM passed"; fi
rm -f -- "$repo/build/monkeywars_runner"
if run FULL 0; then die "a missing runner program passed"; fi

# 7. A base that names no commit stops the run.
if run no-such-commit 0; then die "a bad base passed"; fi

# 8. A full argument other than 0 or 1 is a usage error, not a silent skip.
git -C "$repo" checkout -q -- code
if run "$base" yes; then die "a bad full argument passed"; fi

# 9. A new file that no commit holds yet is a change.
printf 'runner three\n' > "$repo/build/monkeywars_runner"
printf 'int b;\n' > "$repo/code/new.c"
run "$base" 0 || die "a run for a new file failed"
ran || die "a new untracked source did not run the scenarios"
echo "runner-slice: ok"
