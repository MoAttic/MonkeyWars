#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Adds the platform self-test (rw-iface, a 64-bit build) to an unpacked Linux package folder:
#   packaging/linux/add-selftest.sh <x64-build-dir> <package-folder> [repo-dir]
# The folder then has selftest/run.sh, which runs `rw-iface all` against the system's Vulkan (lavapipe is enough).
set -eu
build=$1
pkg=$2
src=${3:-$(cd "$(dirname "$0")/.." && pwd)}
mkdir -p "$pkg/selftest/data"
cp "$build/tests/iface/rw-iface" "$build/tests/iface/rw-iface-fault" "$pkg/selftest/"
cp -r "$src/tests/iface/golden" "$src/tests/iface/input.stream" "$pkg/selftest/data/"
cat > "$pkg/selftest/run.sh" <<'RUN'
#!/bin/sh
# Runs the five platform interface tests (video, audio, input, file, core); needs a Vulkan driver (libvulkan1 and mesa-vulkan-drivers).
here=$(CDPATH= cd -- "$(dirname -- "$(readlink -f -- "$0")")" && pwd)
work=${TMPDIR:-/tmp}/monkeywars-selftest.$$
mkdir -p "$work"
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=disk \
    "$here/rw-iface" all --data "$here/data" --work "$work"
status=$?
rm -r "$work"
exit $status
RUN
chmod +x "$pkg/selftest/run.sh" "$pkg/selftest/rw-iface" "$pkg/selftest/rw-iface-fault"
