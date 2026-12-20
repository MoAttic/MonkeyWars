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

With your own cartridge copy configured as `-DRAGE_DECOMP_ROM=<rom>`, `ctest -L harness` also plays the attract
demos, split screen matches and menu walks of the scenario harness and checks their frame rates
([Harness.md](Harness.md)).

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
