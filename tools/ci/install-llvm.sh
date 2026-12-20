#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Install the one pinned LLVM release (23: Clang, libclang headers, lld, llvm-ar) from apt.llvm.org on Ubuntu or Debian.
# Usage: sh tools/ci/install-llvm.sh [23]. Every platform (Linux, Windows, Android) builds with this release; any other
# version is refused. CMakeLists.txt (RAGE_REQUIRED_CLANG_MAJOR) and tools/ci/require-llvm.sh name the same major.
# The versioned binaries land in /usr/lib/llvm-23/bin. In GitHub Actions that directory goes first on PATH and
# CLANG names the versioned compiler, which tools/ci/abi.sh and the CMake presets then pick up.
set -eu
version=23
[ "${1:-$version}" = "$version" ] || { echo "install-llvm: only LLVM $version is supported, not $1" >&2; exit 2; }
. /etc/os-release
codename=${VERSION_CODENAME:?VERSION_CODENAME is unset in /etc/os-release}
sudo=
[ "$(id -u)" = 0 ] || sudo=sudo
$sudo install -d -m 0755 /etc/apt/keyrings
curl -fsSL --retry 3 https://apt.llvm.org/llvm-snapshot.gpg.key | $sudo gpg --dearmor --yes -o /etc/apt/keyrings/apt.llvm.org.gpg
printf 'deb [signed-by=/etc/apt/keyrings/apt.llvm.org.gpg] https://apt.llvm.org/%s/ llvm-toolchain-%s-%s main\n' \
    "$codename" "$codename" "$version" | $sudo tee /etc/apt/sources.list.d/llvm-toolchain.list > /dev/null
$sudo apt-get update
$sudo env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    "clang-$version" "libclang-$version-dev" "lld-$version" "llvm-$version"
bin=/usr/lib/llvm-$version/bin
"$bin/clang" --version
"$bin/ld.lld" --version
if [ -n "${GITHUB_PATH:-}" ]; then
    printf '%s\n' "$bin" >> "$GITHUB_PATH"
fi
if [ -n "${GITHUB_ENV:-}" ]; then
    printf 'CLANG=%s/clang\n' "$bin" >> "$GITHUB_ENV"
fi
