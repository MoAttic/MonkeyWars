# Windows

MonkeyWars Setup (`MonkeyWars-<version>-windows-x86_64.exe`) is the Windows release. It installs per user without
elevation and writes the game and `default.cfg`. Cartridge data never ships with it. The game asks for a cartridge image
on its first start.

An upgrade deletes the OpenGL libraries that earlier releases laid beside the game and in their `software` folder. It
removes their `base` folder and moves any cartridge dump found there to the `roms` folder of the user. It moves their
root `controller-pak.mpk` to `saves/controller-pak-1.mpk`. A card that differs from the one already there is kept as
`saves/controller-pak.mpk`. It deletes their `fast3d-shaders.o2r`.

A portable zip unpacked over an earlier release does the same with the Controller Pak and `fast3d-shaders.o2r` on its
next portable start. A start that cannot do so stops and names the cause.

Setup writes `uninstall.exe` into the install folder and lists the game in Windows Settings for the current user. A
Portable install writes no entry.

- `--silent [--install-dir DIR] [--portable]` installs or upgrades without a window.
- `--uninstall --keep-user-data --silent [--install-dir DIR]` uninstalls and keeps saves and settings.
- `--uninstall --remove-everything --silent [--install-dir DIR]` uninstalls and removes user data.

Without `--install-dir` an uninstall takes the folder of the program, the registered install or the default folder. It
takes only a folder that holds `version.txt`. When none does it fails with exit code 1.

The game requires Windows 10 or later. It draws through Direct3D 12 with DXIL shaders embedded in `monkeywars.exe` and
plays sound through SDL's WASAPI backend. A PC or VM without a GPU driver draws on WARP, the software rasterizer that
Windows carries. No Vulkan or OpenGL driver is needed and `r_renderer` takes `auto` alone. When no Direct3D 12 device
opens, the game says why in an error dialog.
