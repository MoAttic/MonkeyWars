#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CI test job in one script: layout, commit messages, game ABI and Clang diagnostics, build, unit and install tests.
# .github/workflows/ci.yml runs this script and nothing else, so a pass here is a pass there.
# Run it before every push: JOBS=8 sh tools/ci/ci.sh
# It needs the packages ci.yml installs. A missing tool stops the run, and no check is skipped.
# CI_COMMITS lists the commits whose messages are checked (default: HEAD). Arguments go to the CMake configure.
set -eu
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
cd "$(dirname "$0")/../.."
build=${CI_BUILD_DIR:-build/ci-x86_64}

echo "ci: repository layout"
sh tools/ci/format-check.sh --strict

echo "ci: commit messages"
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT
for sha in ${CI_COMMITS:-$(git rev-parse HEAD)}; do
    git log -1 --format=%B "$sha" > "$tmp"
    sh .githooks/commit-msg "$tmp"
done

echo "ci: game ABI and Clang diagnostics"
sh tools/ci/test-abi.sh
N64C_PORT_DIR=shim/boot sh tools/ci/abi.sh code/game build/abi "$JOBS"

echo "ci: build, unit and install tests"
ver_arg=""
if ! git describe --tags --long --abbrev=7 --match "v[0-9]*" HEAD >/dev/null 2>&1; then
    base=$(sed -n 's/^project([A-Za-z0-9_]* VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
    cnt=$(git rev-list --count HEAD)
    sha=$(git rev-parse --short=7 HEAD)
    ver_arg="-DRAGE_PACKAGE_VERSION=${base}+${cnt}.g${sha}"
fi
cmake --preset linux-x86_64-release -B "$build" -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF ${ver_arg} "$@"
cmake --build "$build" --parallel "$JOBS"
ctest --test-dir "$build" -L '^(unit|install)$' --no-tests=error --output-on-failure -j "$JOBS"
echo "ci: passed"
