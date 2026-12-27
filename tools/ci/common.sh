# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by tools/ci/*.sh: repo root, shared dependency sources, output directory, job count.
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
: "${CI_OUT:=$ROOT/build/ci-out}"
: "${JOBS:?JOBS is unset: set JOBS to the build width every build here takes}"
if [ -n "${RAGE_DEPS_DIR:-}" ]; then export RAGE_DEPS_DIR; fi
mkdir -p "$CI_OUT"

# Preserve the release link and its link map outside the distributable packages.
audit_release_link() {
    build=$1
    exe=$2
    platform=$3
    audit=$CI_OUT/audit/$platform
    mkdir -p "$audit"
    cp "$build/$exe" "$build/monkeywars.map" "$audit/"
    sha1sum "$audit/$exe"
    sha256sum "$audit/$exe"
    "$build/host-tools/release_audit" paths "$audit/$exe" "$ROOT" "$build" "${RAGE_RELEASE_PATH_AUDIT_ROOT:-}"
    if [ "$platform" = windows ]; then
        "$build/host-tools/release_audit" sdk "$audit/monkeywars.map" tools/ci/sdk-deny.txt --pe-map
        "$build/host-tools/release_audit" sdk "$audit/$exe" tools/ci/sdk-deny.txt --nm i686-w64-mingw32-nm
    elif [ "$platform" = windows-x64 ]; then
        "$build/host-tools/release_audit" sdk "$audit/monkeywars.map" tools/ci/sdk-deny.txt --pe-map
        "$build/host-tools/release_audit" sdk "$audit/$exe" tools/ci/sdk-deny.txt --nm x86_64-w64-mingw32-nm
    else
        "$build/host-tools/release_audit" sdk "$audit/monkeywars.map" tools/ci/sdk-deny.txt
        "$build/host-tools/release_audit" sdk "$audit/$exe" tools/ci/sdk-deny.txt
    fi
}
