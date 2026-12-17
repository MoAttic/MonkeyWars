# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by tools/ci/*.sh: repo root, shared dependency sources, output directory, job count.
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
: "${CI_OUT:=$ROOT/build/ci-out}"
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
if [ -n "${RAGE_DEPS_DIR:-}" ]; then export RAGE_DEPS_DIR; fi
mkdir -p "$CI_OUT"

# Preserve the original link and its inputs outside the distributable packages.
audit_release_link() {
    build=$1
    exe=$2
    platform=$3
    audit=$CI_OUT/audit/$platform
    mkdir -p "$audit/decomp-all" "$audit/decomp-boot"
    cp "$build/$exe" "$build/ragewars.map" "$build/decomp-sources.txt" "$audit/"
    for name in archive-plan.txt members.txt; do
        cp "$build/decomp-all/$name" "$audit/decomp-all/"
    done
    for name in image.json image.ld image.bin bindings.ld; do
        cp "$build/decomp-boot/$name" "$audit/decomp-boot/"
    done
    cmake "-DARTIFACT=$audit/$exe" "-DSOURCE=$ROOT" "-DBUILD=$build" \
        "-DEXTRA=${RAGE_RELEASE_PATH_AUDIT_ROOT:-}" -P cmake/release_paths.cmake
    if [ "$platform" = windows ]; then
        "$build/host-tools/release_audit" sdk "$audit/ragewars.map" tools/ci/sdk-deny.txt --pe-map
        "$build/host-tools/release_audit" sdk "$audit/$exe" tools/ci/sdk-deny.txt --nm i686-w64-mingw32-nm
    elif [ "$platform" = windows-x64 ]; then
        "$build/host-tools/release_audit" sdk "$audit/ragewars.map" tools/ci/sdk-deny.txt --pe-map
        "$build/host-tools/release_audit" sdk "$audit/$exe" tools/ci/sdk-deny.txt --nm x86_64-w64-mingw32-nm
    else
        "$build/host-tools/release_audit" sdk "$audit/ragewars.map" tools/ci/sdk-deny.txt
        "$build/host-tools/release_audit" sdk "$audit/$exe" tools/ci/sdk-deny.txt
    fi
}
