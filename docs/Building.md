# Building MonkeyWars

## Dependencies (Debian/Ubuntu)

```sh
sudo apt install build-essential cmake ninja-build pkg-config zlib1g-dev \
  libgl-dev libopengl-dev libegl-dev libx11-dev libwayland-dev libpulse-dev
```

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
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
ctest --test-dir build/linux-gcc-debug -L unit --output-on-failure
```
