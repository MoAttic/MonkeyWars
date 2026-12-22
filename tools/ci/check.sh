#!/bin/sh
# monkeywars local gate (format 1): format, the class sweep, unit tests, the release iface tests, the game build with install tests, the Windows i686 link.
# Heavy: run it as a job, never in a desk session. RAGE_DEPS_DIR (default: a user cache) holds every third-party source, fetched once and pinned, so a primed host gate fetches nothing; the ROM path comes from the environment.
set -eu
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
cd "$(dirname "$0")/../.."
RAGE_DEPS_DIR=${RAGE_DEPS_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/rage-deps}
export RAGE_DEPS_DIR
tools/ci/format-check.sh
tools/ci/native-module-lint.sh
sh tools/ci/test_runtime_overlay_lint.sh
sh tools/ci/runtime-overlay-lint.sh
tools/ci/javadoc-lint.sh
[ ! -f tools/ci/match_markers.sh ] || sh tools/ci/match_markers.sh
b=${CI_BUILD_DIR:-build/ci}
cmake --preset linux-clang-debug -B "$b/unit" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/unit" -j"$JOBS"
ctest --test-dir "$b/unit" -L unit --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/unit" -L audit --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/unit" -L slice --parallel "$JOBS" --output-on-failure
cmake --preset linux-clang-release -B "$b/rel" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/rel" -j"$JOBS"
ctest --test-dir "$b/rel" -L iface --parallel "$JOBS" --output-on-failure
cmake --preset linux-i386-release -B "$b/game" -DRAGE_INSTALL_TEST=ON "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/game" -j"$JOBS"
# The shim and Fast3D unit tests exist only in the game preset.
ctest --test-dir "$b/game" -L unit --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L audit --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L slice --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L e2e --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L install --parallel "$JOBS" --output-on-failure
ctest --test-dir "$b/game" -L image --parallel "$JOBS" --output-on-failure
cmake --preset windows-i686-release -B "$b/win" "-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR" >/dev/null
nice cmake --build "$b/win" --target monkeywars -j"$JOBS"
test -s "$b/win/monkeywars.exe"

# This host test inspects the cross-built archive without executing Windows code.
ctest --test-dir "$b/win" -L iface --parallel "$JOBS" --output-on-failure
sh cmake/test_shim_source.sh --gate-build-root "$b"
