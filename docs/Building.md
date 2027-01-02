# Building MonkeyWars

## Dependencies (Debian trixie)

Run these as root. [tools/ci/requirements.txt](../tools/ci/requirements.txt) pins every package, toolchain and source,
also for the workflows.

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

While you work, build and test only what you changed:

```sh
cmake --build build/linux-x86_64-release --target test_package_version
ctest --test-dir build/linux-x86_64-release -R '^package_version$' --output-on-failure
```

The scenario runner plays the game by hand and measures its frame rates ([Runner.md](Runner.md)).

Each `unit` and `install` test takes at most 100 ms of CPU time (setup and teardown included). Longer tests carry `slice` or `audit` in `cmake/test_layers.cmake`; run with `ctest -L audit` and `ctest -L slice`. `unit_duration_gate <build dir>` (`tools/ci/unit_duration_gate.c`) fails a test over 100 ms of CPU time in three runs.

## The CI script

`JOBS=8 sh tools/ci/ci.sh` runs the whole CI test job without ThinLTO, so relinks stay fast. It also needs the packages
of `requirements.sh apt linux-test` and `requirements.sh llvm ci`. `--full` adds the release
ThinLTO in its own build tree, `build/ci-x86_64-lto`. These environment variables reach the build when they are set:
`FETCHCONTENT_BASE_DIR` and `RAGE_DEPS_OFFLINE` for pinned dependency sources read in place, with the answers SDL got from the
compiler kept beside them for the next fresh build tree (`cmake/answers.cmake`), `RAGE_DECOMP_ROM` for a USA v1.1
ROM (with `RAGE_RUN_ROOT`, the folder of the shared packs and run folders) and `RAGE_INSTALL_ROM_DIR` for a folder of
`baserom.<id>.z64` files. Without the ROMs the real ROM tests skip.
`RAGE_TEST_SCRATCH` names a folder, best one in memory, for the files the installer and packaging tests write.

## ci/build

`sh ci/build` checks a checkout: `tools/ci/n64_gate.sh`, a release build in `build/ci`, the checks and the tests with the MoTech
guard. Sanitizers, clang-tidy, arm64 and packages stay with the GitHub jobs.

## Shared dependency sources

`FETCHCONTENT_BASE_DIR` (CMake cache or environment) names one shared folder for pinned third-party sources (`<name>-<pin>`, published by rename, then read-only). Without it, each build folder fetches its own copy under `_deps`.

MoAttic/MoA is not public yet. A build without `RAGE_MOA=ON` never asks for it, see [ModPackScripts.md](ModPackScripts.md#build).

Every build links the library of MoAttic/MoAExampleMods, pinned in `cmake/moa.cmake`. Its public copy has a history of its own,
so the pin is two commits with the same files: one for a checkout from GitHub and one for a checkout from our own server.

## Build folders and the compiler cache

Give each worktree its own build folder. Name a compiler cache in `CMAKE_{C,CXX}_COMPILER_LAUNCHER` to share objects.

- A compile command holds the full paths of its worktree, so the compiler cache must take them out of its key. The
  CacheMaster Clang role does this with `base_dir` and `hash_dir=false`, and it gives every compile one locale. A plain
  ccache shares between worktrees only when it is given the same settings. A test that reads the source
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

Cross builds do not run on Linux, so ctest disables their tests. After `tools/ci/windows-x64.sh` or `tools/ci/windows-i686.sh`, on the Windows VM (`<build>` is `build/ci/winx64` or `build/ci/win32`; `RAGE_PACKAGE_ONLY=1` omits tests):

- Run `<build>/monkeywars.exe --version` and `$CI_OUT/MonkeyWars-<Version>-windows-<Arch>.exe --version` (exit 0).
- Complete the Setup install and launch the game.
- Copy `<build>/tests/install/test_install.exe`, `<build>/tests/install/test_game2.exe`, and `<build>/install-fixtures` together; run each test with `install-fixtures` and an empty output folder (exit 0).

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

`RAGE_GPU` chooses the GPU device of any build: `sdl` (Vulkan or Direct3D 12), `gles3`, `gles2` or `soft`. The `soft` device
(`code/soft`) draws on the processor with no graphics driver, on Linux, with the lights, shadows and normal maps of the desktop
device. No package takes it yet. The OpenGL ES 2.0 device
draws the baked light of the levels, so it refuses `r_levelDynamicLighting 1` and `r_msaa`. A new Tiny player starts with the
bilinear texture filter. `r_aaMethod` still smooths edges. On a build machine without the arm64 packages, unpack them and
`wayland-protocols` in a folder and pass it as `-DRAGE_ARM64_SYSROOT`. `sh tools/ci/linux-arm64.sh` builds the game and starts it under `qemu-aarch64`.

### The Tiny benchmark

`monkeywars_tiny_bench` draws a fixed arena on the processor alone, with no cartridge, window or GPU. The renderer of
the game builds each frame and `code/soft` draws it, as it does for a game built with `RAGE_GPU=soft`.

```sh
cmake --build build/linux-x86_64-release --target monkeywars_tiny_bench
build/linux-x86_64-release/monkeywars_tiny_bench --width 640 --height 360
build/linux-x86_64-release/monkeywars_tiny_bench --threads 1 --stages on
sh ci/tiny.sh
```

It uses every core it may run on, and `--threads` sets another number. The pictures are the same on any number of threads.
`--stages on` prints the processor time of each step, from the corners to the HUD. `--filter nearest` takes one texel in
place of a mix of four. `--fog` takes `off`, `original` or `enhanced`. `--light on` adds what a level with a light profile has:
a sun, lamps, shots, the shadows of the fighters, baked walls and normal maps.

`ci/tiny.sh` cross builds the benchmark for 64-bit ARM Linux, starts it under `qemu-aarch64` and holds it to 256 MiB.
`RAGE_ARM64_SYSROOT` names the folder of the unpacked arm64 packages.

## Debug

```sh
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
ctest --test-dir build/linux-clang-debug -L unit --output-on-failure
```

## Address and undefined behavior sanitizers

The optimized preset of `tools/ci/sanitize-gate.sh`, far faster than Debug on long tests.

```sh
cmake --preset linux-x86_64-sanitize
cmake --build build/linux-x86_64-sanitize
ctest --test-dir build/linux-x86_64-sanitize -L 'unit|sanitize' --output-on-failure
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
threads. Its scenes need no cartridge.
