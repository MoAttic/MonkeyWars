# Building MonkeyWars

## Dependencies (Debian/Ubuntu)

```sh
sudo apt install cmake ninja-build pkg-config zlib1g-dev \
  libgl-dev libopengl-dev libegl-dev libx11-dev libwayland-dev libpulse-dev
sh tools/ci/install-llvm.sh   # Clang 23, lld 23, llvm-ar 23: the only compiler, on every platform
export PATH=/usr/lib/llvm-23/bin:$PATH
```

CMake refuses any compiler that is not Clang 23. The 32-bit Linux build also needs `libc6-dev-i386 lib32gcc-13-dev
lib32stdc++-13-dev` (the 32-bit C library and runtime files Clang links against), and the Windows cross builds need the
`gcc-mingw-w64` runtime packages (Clang takes the mingw-w64 headers and libraries from them, not its compiler).

## Release

```sh
cmake --preset linux-x86_64-release
cmake --build --preset linux-x86_64-release
ctest --test-dir build/linux-x86_64-release -L unit --output-on-failure
```

With your own cartridge copy configured as `-DRAGE_DECOMP_ROM=<rom>`, `ctest -L runner` also plays the attract
demos, split screen matches and menu walks of the scenario runner and checks their frame rates
([Runner.md](Runner.md)).

Each `unit` test finishes within 100 ms. Longer tests carry `slice` (real frames, crashes, whole installs, long
sweeps) or `audit` (whole repository scanners and script self tests) instead. `cmake/test_layers.cmake` holds that
table, and `ctest -L audit` and `ctest -L slice` run those layers.

## The CI script

`JOBS=8 sh tools/ci/ci.sh` runs the whole CI test job without ThinLTO, so relinks stay fast. `--full` adds the release
ThinLTO in its own build tree, `build/ci-x86_64-lto`. With ccache installed every worktree shares one cache
(`CCACHE_DIR`, or ccache's own default). These environment variables reach the build when they are set:
`RAGE_DEPS_DIR` and `RAGE_DEPS_OFFLINE` for pinned dependency sources read in place, `RAGE_DECOMP_ROM` for a USA v1.1
ROM and `RAGE_INSTALL_ROM_DIR` for a folder of `baserom.<id>.z64` files. Without the ROMs the real ROM tests skip.

## Release (no tests)

```sh
cmake --preset linux-x86_64-release -DBUILD_TESTING=OFF -DRAGE_INSTALL_TEST=OFF
cmake --build --preset linux-x86_64-release
```

## Debug

```sh
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
ctest --test-dir build/linux-clang-debug -L unit --output-on-failure
```
