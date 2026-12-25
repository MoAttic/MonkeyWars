#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
ci=$(cd "$(dirname "$0")" && pwd)
unset RAGE_DEPS_DIR
export JOBS=2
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
exit "${CMAKE_RC:-0}"
FAKE
chmod +x "$tmp/bin/cmake"
. "$ci/proof_build.sh"
if (proof_build i386 1) 2>"$tmp/err"; then exit 1; fi
grep RAGE_DEPS_DIR "$tmp/err"
export RAGE_DEPS_DIR=/deps
proof_build i386 1 monkeywars
proof_build x86_64 1
proof_build x86_64 1 >"$tmp/second"
grep -F 'configure unchanged' "$tmp/second"
test "$(grep -c -- '--preset' "$PROOF_LOG")" = 2
for pair in i386:linux-i386-release x86_64:linux-x86_64-release; do
    call=$(grep -F -- "--preset ${pair#*:}" "$PROOF_LOG")
    for flag in -DRAGE_DEBUG_SWITCHES=ON -DRAGE_DEPS_DIR=/deps "-B build/ci-proof-${pair%:*}/game"; do
        echo "$call" | grep -Fq -- "$flag"
    done
done
grep '^--build .*i386.*--target monkeywars' "$PROOF_LOG"
if grep -E '^--build .*x86_64.*--target|RAGE_DEBUG_SWITCHES=OFF' "$PROOF_LOG"; then exit 1; fi

# A CMake file with a space in its name is part of the stamp.
echo one >'my module.cmake'
proof_build x86_64 1
echo two >'my module.cmake'
: >"$PROOF_LOG"
proof_build x86_64 1
grep -q -- '--preset' "$PROOF_LOG"

# A failed configure is not skipped later, also when the inputs are put back.
echo three >'my module.cmake'
if (export CMAKE_RC=1; proof_build x86_64 1); then exit 1; fi
echo two >'my module.cmake'
: >"$PROOF_LOG"
proof_build x86_64 1
grep -q -- '--preset' "$PROOF_LOG"
