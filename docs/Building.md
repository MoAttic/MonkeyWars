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
- 64-bit ARM Linux: `linux linux-arm64`, after `dpkg --add-architecture arm64` and `apt update`.
- Windows: `shaders windows-x86_64` or `shaders windows-i686`. Clang takes the mingw-w64 headers and libraries from these
  packages, not their compiler.
- Android: `android`, then `sh tools/ci/android-sdk.sh <sdk folder>`.

## Release

```sh
cmake --preset linux-x86_64-release
cmake --build --preset linux-x86_64-release
ctest --test-dir build/linux-x86_64-release -L unit --output-on-failure
```

While you work, build only the programs you changed and run their tests. The whole build belongs to the CI script:

```sh
cmake --build build/linux-x86_64-release --target test_build_env
ctest --test-dir build/linux-x86_64-release -R '^build_env$' --output-on-failure
```

The scenario runner plays the game by hand and measures its frame rates ([Runner.md](Runner.md)).

Each `unit` and `install` test takes at most 100 ms of CPU time, setup and teardown included. Longer tests carry `slice` (real frames, crashes, whole installs, long
sweeps) or `audit` (whole repository scanners and script self tests) instead. `cmake/test_layers.cmake` holds that
table, and `ctest -L audit` and `ctest -L slice` run those layers. The C tool `unit_duration_gate <build dir>` (`tools/ci/unit_duration_gate.c`) runs
every `unit` and `install` test alone and fails one that stays over that bar in three runs. Wall time never fails it: a
test over 100 ms of wall time only gets a hint.

## The CI script

`JOBS=8 sh tools/ci/ci.sh` runs the whole CI test job without ThinLTO, so relinks stay fast. It also needs the packages
of `requirements.sh apt linux-test` and `requirements.sh llvm ci`. `--full` adds the release
ThinLTO in its own build tree, `build/ci-x86_64-lto`. These environment variables reach the build when they are set:
`FETCHCONTENT_BASE_DIR` and `RAGE_DEPS_OFFLINE` for pinned dependency sources read in place, with the answers SDL got from the
compiler kept beside them for the next fresh build tree (`cmake/answers.cmake`), `RAGE_DECOMP_ROM` for a USA v1.1
ROM (with `RAGE_RUN_ROOT`, the folder of the shared packs and run folders) and `RAGE_INSTALL_ROM_DIR` for a folder of
`baserom.<id>.z64` files. Without the ROMs the real ROM tests skip.
`RAGE_TEST_SCRATCH` names a folder, best one in memory, for the files the installer and packaging tests write.

## Shared dependency sources

`FETCHCONTENT_BASE_DIR`, set in the CMake cache or the environment, names one folder for the pinned third party sources
(SDL3, Jolt and the rest). Without it `/mnt/BuildCache/deps` is used when that folder exists. Each source lies there once
at `<name>-<pin>`, is published by a rename and is then only read, so any number of build folders share it. FetchContent's
`-build` and `-subbuild` folders stay under `_deps` of each build folder. `-DFETCHCONTENT_BASE_DIR=` makes one build folder
fetch its own copy. To set up a build machine, make `/mnt/BuildCache/deps` beside the ccache folder, writable by every
build user.

## Build folders and the compiler cache

Give each worktree a build folder of its own. Never point two worktrees at one folder: they share compiled objects through
the compiler cache instead. The cache is ccache when it is installed (`CCACHE_DIR`, or ccache's own default), or the
launcher that `CMAKE_C_COMPILER_LAUNCHER` and `CMAKE_CXX_COMPILER_LAUNCHER` name.

These rules keep a second worktree and a repeated build warm:

- A compile command names no worktree. `tools/build_env.c` runs before each compile. It names a source file through the
  `.src` link in the build folder and writes every path of the build folder relative to it. The `-ffile-prefix-map` values
  still hold full paths, so a launcher must leave them out of its key, as ccache does. A test that reads the source
  tree at run time calls `Test_SourcePath` (`tests/source_tree.h`) and `rage_reads_source_tree` names its program. Only the
  one unit that holds the root compiles once per worktree. Never pass a source folder in a definition.
- A second configure changes nothing. `cmake/deps.cmake` adds the same prefix maps on every configure and
  `cmake/shaders.cmake` writes a shader only when its text changes, so Ninja has nothing to do afterwards. A file that CMake
  writes and a target reads must follow the same rule.
- A new commit links only the programs that ship. The version text is the library `rage_build_version`, which a program
  takes through `rage_carries_build_version`. Every other program links the fixed text of `rage_test_version`.
- A unit that several test programs build with the same command compiles once. `cmake/shared_units` finds these units after
  all tests are declared, so a suite lists its sources and does nothing more.
- A source still compiles more than once for these reasons:
  - The commands differ. Game units are built with the flags of the program under test: warning lists, include paths,
    version definitions, sanitizer and profiler switches. Their order counts too, because include order picks headers.
  - A program that links with `--allow-multiple-definition` compiles its own units, because its link depends on the order
    of the objects.
  - A shipped program, a position independent one and a source with properties such as `OBJECT_DEPENDS` keep their own.
  - Some commands are equal and still run twice, because the pass compares target settings as written. Sharing more of
    them is not free: a program that relies on `--gc-sections` to drop a data table can stop linking when its object order
    changes.

## Windows runtime checks

The Windows builds are cross builds, and no Windows program runs on the build machine. ctest lists every test of such a
build tree as disabled. After `tools/ci/windows-x64.sh` or `tools/ci/windows-i686.sh`, run these checks on the Windows VM.
`<build>` is `build/ci/winx64` or `build/ci/win32`. A build with `RAGE_PACKAGE_ONLY=1` makes no test programs.

- Run `monkeywars.exe --version` from `<build>` and `--version` of the Setup `MonkeyWars-<Version>-windows-<Arch>.exe`
  from `$CI_OUT`. Each must exit 0.
- Run that Setup and complete an install, then start the installed game.
- Copy `test_install.exe` and `test_game2.exe` from `<build>/tests/install` and the `install-fixtures` folder from
  `<build>` into one folder, then run
  `test_install.exe install-fixtures <empty folder>` and `test_game2.exe install-fixtures <another empty folder>`.
  Each must exit 0.

## Release (no tests)

```sh
cmake --preset linux-x86_64-release -DBUILD_TESTING=OFF -DRAGE_INSTALL_TEST=OFF
cmake --build --preset linux-x86_64-release
```

## The Tiny target

Tiny is the build for small ARM boards with a VideoCore IV GPU and 512 MB of memory or less. It is a cross build for 64-bit
ARM Linux that draws with OpenGL ES 2.0 through Mesa's vc4 driver.

```sh
cmake --preset linux-arm64-tiny-release
cmake --build --preset linux-arm64-tiny-release
```

`RAGE_GPU` chooses the GPU device of any build: `sdl` (Vulkan or Direct3D 12), `gles3` or `gles2`. The OpenGL ES 2.0 device
draws the baked light of the levels, so it refuses `r_levelDynamicLighting 1` and `r_msaa`. A new Tiny player starts with the
bilinear texture filter. `r_aaMethod` still smooths edges. On a build machine without the arm64 packages, unpack them and
`wayland-protocols` in a folder and pass it as `-DRAGE_ARM64_SYSROOT`. `sh tools/ci/linux-arm64.sh` builds the game and starts it under `qemu-aarch64`.

## Debug

```sh
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
ctest --test-dir build/linux-clang-debug -L unit --output-on-failure
```

## Thread sanitizer

The render thread (`r_smp`), the frame queue and the worker pool have their own preset. It instruments SDL and MoTech too.

```sh
cmake --preset linux-clang-tsan
cmake --build --preset linux-clang-tsan --target thread_tests
ctest --test-dir build/linux-clang-tsan -L threads --output-on-failure
```

`tests/smp_parity` draws menus, an attract demo and four split views at `r_smp` 0 and 1 on a real device and compares every
picture. It runs on SDL_GPU, and on 64-bit Linux also on the Android OpenGL ES device, whose context moves between the
threads. Its scenes are its own and need no cartridge.
