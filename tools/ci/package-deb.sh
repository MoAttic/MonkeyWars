#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fast deb only: the release preset without any test or installer test object, linked by lld, then cpack. It runs no
# test. tools/ci/linux-x86_64.sh and linux-i386.sh stay the tested release jobs.
# Usage: JOBS=8 sh tools/ci/package-deb.sh x86_64|i386 ABSOLUTE_BUILD_DIR
# From the environment: RAGE_PACKAGE_VERSION and FETCHCONTENT_BASE_DIR. The deb lands in ABSOLUTE_BUILD_DIR/packages.
set -eu
usage="usage: sh tools/ci/package-deb.sh x86_64|i386 ABSOLUTE_BUILD_DIR"
[ "$#" -eq 2 ] || { echo "$usage" >&2; exit 2; }
case $1 in
    x86_64 | i386) preset=linux-$1-release ;;
    *) echo "$usage" >&2; exit 2 ;;
esac
case $2 in
    /*) build=$2 ;;
    *) echo "$usage" >&2; exit 2 ;;
esac
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
cd "$(dirname "$0")/../.."
. tools/ci/require-llvm.sh
set -- -DBUILD_TESTING=OFF -DRAGE_INSTALL_TEST=OFF -DRAGE_LINKER=lld -DRAGE_REQUIRE_LLD=ON
if [ -n "${RAGE_PACKAGE_VERSION:-}" ]; then
    set -- "$@" "-DRAGE_PACKAGE_VERSION=$RAGE_PACKAGE_VERSION"
fi
if [ -n "${FETCHCONTENT_BASE_DIR:-}" ]; then
    set -- "$@" "-DFETCHCONTENT_BASE_DIR=$FETCHCONTENT_BASE_DIR"
fi
cmake --preset "$preset" -B "$build" "$@"
# Only the programs the deb ships, and what they link: the all target also builds the MoTech guard, conformance and
# weapon libraries and the test stubs, none of them shipped.
nice cmake --build "$build" --parallel "$JOBS" --target monkeywars monkeywars_server MonkeyWarsInstaller
(cd "$build" && cpack)
