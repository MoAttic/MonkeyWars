# Windows

MonkeyWars Setup (`MonkeyWars-<version>-windows-x86_64.exe`) is the Windows release. It is Shimmy's installer: it asks
for the player's cartridge images, installs per user without elevation and writes the game, its shader archive and
`default.cfg`, and Mesa's software OpenGL into the `software` folder. Cartridge data never ships with it.

The game requires 64-bit Windows 10 or later. Normal runs use the system OpenGL driver (`opengl32.dll` from System32)
and SDL's WASAPI backend. The game imports no `opengl32.dll`: SDL loads the system one by name, and nothing named
`opengl32.dll` sits beside the game, so a hardware driver is always the one found. When the system OpenGL opens no
context or offers less than OpenGL 3.0 (Windows' own GDI Generic 1.1.0 on a VM without a GPU driver), the game reopens
its window on Mesa's llvmpipe from `software\opengl32.dll` and `software\libgallium_wgl.dll` (mesa-dist-win 26.3.1)
instead of showing the OpenGL 3.0 dialog. `r_renderer software` opens on that library from the start. A user's own
`GALLIUM_DRIVER` is kept. Microsoft's OpenCL, OpenGL, and Vulkan Compatibility Pack still serves a VM as a system
driver (`OpenGLOn12` over WARP) when it is installed.
