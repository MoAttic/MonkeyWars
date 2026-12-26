# Building MonkeyWars

## Dependencies (Debian trixie)

Run these as root. [tools/ci/requirements.txt](../tools/ci/requirements.txt) lists every package, toolchain version and
source pin once, and the workflows install from the same file.

```sh
apt install --no-install-recommends $(sh tools/ci/requirements.sh apt build shaders linux linux-x86_64)
sh tools/ci/install-llvm.sh   # Clang 23, lld 23, llvm-ar 23: the only compiler, on every platform
export PATH=/usr/lib/llvm-23/bin:$PATH
```

CMake refuses any compiler that is not Clang 23. Other builds name other roles after `apt build`:

- 32-bit Linux: `shaders linux linux-i386`, after `dpkg --add-architecture i386` and `apt update`.
- Windows: `shaders windows-x86_64` or `shaders windows-i686`. Clang takes the mingw-w64 headers and libraries from these
  packages, not their compiler.
- Android: `android`, then `sh tools/ci/android-sdk.sh <sdk folder>`.

## Release

```sh
cmake --preset linux-x86_64-release
cmake --build --preset linux-x86_64-release
ctest --test-dir build/linux-x86_64-release -L unit --output-on-failure
```

With your own cartridge copy configured as `-DRAGE_DECOMP_ROM=<rom>`, `ctest -L runner` also plays the attract
demos, split screen matches and menu walks of the scenario runner and checks their frame rates
([Runner.md](Runner.md)).

Each `unit` and `install` test takes at most 100 ms of CPU time, setup and teardown included. Longer tests carry `slice` (real frames, crashes, whole installs, long
sweeps) or `audit` (whole repository scanners and script self tests) instead. `cmake/test_layers.cmake` holds that
table, and `ctest -L audit` and `ctest -L slice` run those layers. `tools/ci/unit-duration-gate.sh <build dir>` runs
every `unit` and `install` test alone and fails one that stays over that bar in three runs. Wall time never fails it: a
test over 100 ms of wall time only gets a hint.

## The CI script

`JOBS=8 sh tools/ci/ci.sh` runs the whole CI test job without ThinLTO, so relinks stay fast. It also needs the packages
of `requirements.sh apt linux-test` and `requirements.sh llvm ci`. `--full` adds the release
ThinLTO in its own build tree, `build/ci-x86_64-lto`. With ccache installed every worktree shares one cache
(`CCACHE_DIR`, or ccache's own default). These environment variables reach the build when they are set:
`RAGE_DEPS_DIR` and `RAGE_DEPS_OFFLINE` for pinned dependency sources read in place, `RAGE_DECOMP_ROM` for a USA v1.1
ROM and `RAGE_INSTALL_ROM_DIR` for a folder of `baserom.<id>.z64` files. Without the ROMs the real ROM tests skip.
`RAGE_TEST_SCRATCH` names a folder, best one in memory, for the files the installer and packaging tests write.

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
