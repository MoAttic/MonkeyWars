#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Install one LLVM release (Clang, libclang headers, lld) from apt.llvm.org on Ubuntu or Debian.
# Usage: sh tools/ci/install-llvm.sh [VERSION]. VERSION defaults to LLVM_VERSION, then to the release below.
# The versioned binaries land in /usr/lib/llvm-VERSION/bin. In GitHub Actions that directory goes first on PATH and
# CLANG names the versioned compiler, which tools/ci/abi.sh and the CMake presets then pick up.
set -eu
version=${1:-${LLVM_VERSION:-23}}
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
