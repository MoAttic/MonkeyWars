#!/bin/sh
# monkeywars local gate (format 1): format, the class sweep, unit tests, the release iface tests, the game build with install tests, the Windows i686 link.
# Heavy: run it as a job, never in a desk session. RAGE_DEPS_DIR (default: a user cache) holds every third-party source, fetched once and pinned, so a primed host gate fetches nothing; the ROM path comes from the environment.
set -eu
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
cd "$(dirname "$0")/../.."
RAGE_DEPS_DIR=${RAGE_DEPS_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/rage-deps}
export RAGE_DEPS_DIR
tools/ci/format-check.sh
[ ! -f tools/ci/match_markers.sh ] || sh tools/ci/match_markers.sh
b=${CI_BUILD_DIR:-build/ci}
cmake --preset linux-gcc-debug -B "$b/unit" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/unit" -j"$JOBS"
ctest --test-dir "$b/unit" -L unit --parallel "$JOBS" --output-on-failure
cmake --preset linux-gcc-release -B "$b/rel" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/rel" -j"$JOBS"
ctest --test-dir "$b/rel" -L iface --parallel "$JOBS" --output-on-failure
cmake --preset linux-gcc-game-release -B "$b/game" -DRAGE_INSTALL_TEST=ON "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/game" -j"$JOBS"
# The shim and Fast3D unit tests exist only in the game preset.
ctest --test-dir "$b/game" -L unit --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L install --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L image --parallel "$JOBS" --output-on-failure
# The 1:1 flavour (RAGE_NATIVE_SETTINGS off) must keep building: its window code is built here, warnings as errors.
cmake --preset linux-gcc-seat -B "$b/seat" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/seat" --target n64c_fast3d -j"$JOBS"
cmake --preset windows-i686-release -B "$b/win" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/win" --target ragewars -j"$JOBS"
test -s "$b/win/ragewars.exe"

# This host test inspects the cross-built archive without executing Windows code.
ctest --test-dir "$b/win" -L iface --parallel "$JOBS" --output-on-failure
sh cmake/test_shim_source.sh --gate-build-root "$b"
