#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Install the one pinned LLVM release (23: Clang, lld, llvm-ar) from apt.llvm.org on Debian trixie, as root. The llvm role
# of tools/ci/requirements.txt lists the packages.
# Usage: sh tools/ci/install-llvm.sh [23]. Every platform (Linux, Windows, Android) builds with this release; any other
# version is refused. CMakeLists.txt (RAGE_REQUIRED_CLANG_MAJOR), tools/ci/require-llvm.sh and tools/ci/requirements.txt
# name the same major.
# The versioned binaries land in /usr/lib/llvm-23/bin. In GitHub Actions that directory goes first on PATH and
# CLANG names the versioned compiler, which the CMake presets then pick up.
set -eu
version=23
[ "${1:-$version}" = "$version" ] || { echo "install-llvm: only LLVM $version is supported, not $1" >&2; exit 2; }
. /etc/os-release
[ "$ID" = debian ] && [ "${VERSION_CODENAME:-}" = trixie ] || { echo "install-llvm: only Debian trixie is supported" >&2; exit 2; }
[ "$(id -u)" = 0 ] || { echo "install-llvm: run as root inside the Debian trixie container" >&2; exit 2; }
codename=trixie
here=$(cd "$(dirname "$0")" && pwd)
fetch_packages=$(sh "$here/requirements.sh" apt llvm)
packages=$(sh "$here/requirements.sh" llvm llvm)
export DEBIAN_FRONTEND=noninteractive
apt-get update
# shellcheck disable=SC2086
apt-get install -y --no-install-recommends $fetch_packages
install -d -m 0755 /etc/apt/keyrings
curl -fsSL --retry 3 https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor --yes -o /etc/apt/keyrings/apt.llvm.org.gpg
printf 'deb [signed-by=/etc/apt/keyrings/apt.llvm.org.gpg] https://apt.llvm.org/%s/ llvm-toolchain-%s-%s main\n' \
    "$codename" "$codename" "$version" > /etc/apt/sources.list.d/llvm-toolchain.list
apt-get update
# shellcheck disable=SC2086
apt-get install -y --no-install-recommends $packages
bin=/usr/lib/llvm-$version/bin
"$bin/clang" --version
"$bin/ld.lld" --version
if [ -n "${GITHUB_PATH:-}" ]; then
    printf '%s\n' "$bin" >> "$GITHUB_PATH"
fi
if [ -n "${GITHUB_ENV:-}" ]; then
    printf 'CLANG=%s/clang\n' "$bin" >> "$GITHUB_ENV"
fi
