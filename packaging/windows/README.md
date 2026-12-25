# Windows

MonkeyWars Setup (`MonkeyWars-<version>-windows-x86_64.exe`) is the Windows release. It is Shimmy's installer: it asks
for the player's cartridge images, installs per user without elevation and writes the game and `default.cfg`. Cartridge
data never ships with it. An upgrade deletes the OpenGL libraries that earlier releases laid beside the game and in
their `software` folder.

The game requires Windows 10 or later. It draws through Direct3D 12 with DXIL shaders embedded in `monkeywars.exe` and
plays sound through SDL's WASAPI backend. A PC or VM without a GPU driver draws on WARP, the software rasterizer that
Windows carries. No Vulkan or OpenGL driver is needed and `r_renderer` takes `auto` alone. When no Direct3D 12 device
opens, the game says why in an error dialog.
