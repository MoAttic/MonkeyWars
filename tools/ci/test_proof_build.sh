#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
ci=$(cd "$(dirname "$0")" && pwd)
unset RAGE_DEPS_DIR
export JOBS=2
if [ "$1" = guest ]; then
    rc=0
    output=$(sh "$ci/guest-gate.sh" 2>&1) || rc=$?
    test "$rc" != 0
    echo "$output" | grep RAGE_DEPS_DIR
    exit 0
fi
tmp=$(mktemp -d "$PWD/proof.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/bin" "$tmp/checkout"
cd "$tmp/checkout"
echo '{}' >CMakePresets.json
export PATH="$tmp/bin:/usr/bin:/bin" PROOF_LOG="$tmp/calls"
cat >"$tmp/bin/cmake" <<'FAKE'
#!/bin/sh
echo "$*" >>"$PROOF_LOG"
while [ "$#" -gt 0 ]; do
    if [ "$1" = "-B" ]; then mkdir -p "$2"; touch "$2/CMakeCache.txt"; fi
    shift
done
FAKE
chmod +x "$tmp/bin/cmake"
. "$ci/proof_build.sh"
if (proof_build i386 1) 2>"$tmp/err"; then exit 1; fi
grep RAGE_DEPS_DIR "$tmp/err"
export RAGE_DEPS_DIR=/deps
proof_build i386 1 ragewars
proof_build x86_64 1
proof_build x86_64 1 >"$tmp/second"
grep -F 'configure unchanged' "$tmp/second"
test "$(grep -c -- '--preset' "$PROOF_LOG")" = 2
for pair in i386:linux-gcc-game-release x86_64:linux-x86_64-release; do
    call=$(grep -F -- "--preset ${pair#*:}" "$PROOF_LOG")
    for flag in -DRAGE_DEBUG_SWITCHES=ON -DRAGE_DEPS_DIR=/deps "-B build/ci-proof-${pair%:*}/game"; do
        echo "$call" | grep -Fq -- "$flag"
    done
done
grep '^--build .*i386.*--target ragewars' "$PROOF_LOG"
if grep -E '^--build .*x86_64.*--target|RAGE_DEBUG_SWITCHES=OFF' "$PROOF_LOG"; then exit 1; fi
grep -F '. tools/ci/proof_build.sh' "$ci/guest-gate.sh"
if grep -E 'RAGE_DEBUG_SWITCHES|ci-debug-|ci-build-' "$ci/guest-gate.sh"; then exit 1; fi
