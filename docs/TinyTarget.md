# The Tiny target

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

## The Tiny benchmark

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

The run holds the processor time of an average frame against 4.2 ms, which is 60 pictures in a second at 1920 by 1080
inside a quarter of a core. The line of numbers names `cpu_budget_ms` and the verdict. A run over the budget still
passes, and the verdict of an emulator says nothing about a board.

`ci/tiny.sh` cross builds the benchmark for 64-bit ARM Linux, starts it under `qemu-aarch64` and holds it to 256 MiB.
`RAGE_ARM64_SYSROOT` names the folder of the unpacked arm64 packages.
