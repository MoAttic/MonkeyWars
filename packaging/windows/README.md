# Windows

MonkeyWars Setup (`MonkeyWars-<version>-windows-x86_64.exe`) is the Windows release. It is Shimmy's installer: it asks
for the player's cartridge images, installs per user without elevation and writes the game, its shader archive and
`default.cfg`. Cartridge data never ships with it.

The game requires 64-bit Windows 10 or later. Normal runs use the system OpenGL driver (`opengl32.dll`) and SDL's
WASAPI backend, and no third-party GPU DLL ships. On a Windows VM without a hardware GPU driver, Microsoft's signed
OpenCL, OpenGL, and Vulkan Compatibility Pack supplies `OpenGLOn12` over WARP.
