# Sources and licenses

monkeywars is GPL-3.0-or-later. The full GPL version 3 text is in LICENSE;
our source headers grant version 3 or any later version. Vendored components
retain their original notices and licenses. See PROVENANCE.md for data origin.

| Component | Version / scope | License and retained notice |
|---|---|---|
| monkeywars engine, platform adapters, tests, tools, CMake and shaders | Project-owned source | GPL-3.0-or-later, LICENSE and source SPDX headers |
| Rage Wars decomp audio library | RageWarsDecomp a80567951; 46 units in code/game/src/LIBAUDIO and the generated code/game/include/LIBAUDIO/libaudio.h (parity builds only, see PROVENANCE.md "Audio library") | The decomp's own terms, as for the game source fork in code/game (PROVENANCE.md "Game source fork") |
| Native release mixer and tests | Project-owned shim/mixer and synthetic fixtures in shim/tests | GPL-3.0-or-later, LICENSE and source SPDX headers |
| Mupen64Plus-rsp-hle primitives | 8a7a472a7172eb2c8725b305eae26818ed7b51a2; 14 unmodified C/header files for legacy parity and tests | GPL-2.0-or-later; shim/audio_abi/vendor/m64p-rsp-hle/LICENSES and individual headers; UPSTREAM records the pin |
| SDL3 | 7f3ae3d57459e59943a4ecfefc8f6277ec6bf540, fetched by CMake | zlib, upstream LICENSE.txt |
| SDL3 HIDAPI and yuv2rgb | Included in the SDL pin | BSD-3-Clause option for HIDAPI (src/hidapi/LICENSE-bsd.txt); yuv2rgb src/video/yuv2rgb/LICENSE |
| SDL3 Khronos headers, stb_image, X11 helpers and filesystem helper | Included in the SDL pin | Apache-2.0 or MIT as identified by their retained headers; stb_image uses its MIT option |
| SDL3 CMake Git revision helper | Included in the SDL pin | BSL-1.0, cmake/GetGitRevisionDescription.cmake and .cmake.in |
| SDL3 libm | Included in the SDL pin | Sun permissive notice retained in each applicable source/header |
| SDL3 HIDAPI Autoconf macros | Unused by this CMake build | GPL-2.0-or-later with their stated exceptions; original notices retained |
| Pixel Sagas Turok font (title wordmark) | Free font by Pixel Sagas, https://www.pixelsagas.com/; rendered into docs/assets/monkeywars-logo.png and the setup wizard (font files not redistributed) | SIL Open Font License 1.1; packaging/linux/licenses/pixel-sagas-turok/OFL.txt |

GPL-2.0-or-later permits selecting GPL version 3 when combining the audio
primitives with the project. No GPL-2.0-only code was found in the tracked tree.
The vendor's LICENSES introduction names version 2; every imported C/header
file explicitly includes the later-version option. The 15 imported payload and
license files were compared byte-for-byte with the pinned upstream archive.

SDL is fetched, not copied into this repository. Its notices remain in its
source directory. SDL tests/examples/test library are disabled: their test-only
media and fonts are neither linked nor shipped here (the upstream test notices
include public-domain/permissive test code, OFL-1.1 font data, and separately
licensed sample media). These are not part of the project's GPL grant.

The 32-bit original-source build (`linux-gcc-fl`) fetches, never copies:
libultraship c6ecfdb (MIT; only its Fast3D renderer, MIT, is built, against the
port's own clean headers), ImGui v1.91.9b-docking (MIT), thread-pool v4.1.0
(MIT), Monocypher 0d85f98 (BSD-2-Clause or CC0), stb 0bc88af (MIT or public
domain) and prism-processor 1de0544. The game source itself is owned code in
code/game (PROVENANCE.md). The
audio-specific origin record is in shim/audio_abi/SOURCES.md and
PROVENANCE.md.

The native raster shadow uses cxd4 `2a4a300` to run the graphics microcode and
SoftRDP `8444c31` to replay RDP commands. The renderer uses the shadow only when
the preset 21 texture rectangle needs ordered framebuffer reads. The source
views and build-time changes are in `shim/cmake/fast3d_native_shadow.cmake`.
[cxd4 source](https://github.com/mupen64plus/mupen64plus-rsp-cxd4/tree/2a4a30094fdb9f593157cfec978c6560212752fd)
[SoftRDP source](https://github.com/PixelMechanic0/softrdp/tree/8444c312a4c135d7928ddabd3a48250234c1288c)

## Third-party components in the Linux package

Every component below ships in the package (statically in `ragewars`, or as a library in `lib/`) or is used by the
bundled self-test. Its license text sits in the package under `licenses/<name>/` (sources: `packaging/linux/licenses/` and
the Debian copyright files collected by `packaging/linux/bundle.cmake`).

| Component | Where it ships | License | Text in the package |
|---|---|---|---|
| SDL3 (pin above) | static in `ragewars` | zlib | licenses/sdl3/LICENSE |
| libultraship Fast3D renderer | static in `ragewars` | MIT | licenses/libultraship/LICENSE |
| Dear ImGui | static in `ragewars` | MIT | licenses/imgui/LICENSE |
| thread-pool | static in `ragewars` | MIT | licenses/thread-pool/LICENSE |
| Monocypher | static in `ragewars` | BSD-2-Clause or CC0 | licenses/monocypher/LICENSE |
| stb | static in `ragewars` | MIT or public domain | licenses/stb/LICENSE |
| prism-processor | static in `ragewars` | MIT | licenses/prism-processor/LICENSE |
| cxd4 | static in `ragewars` | CC0-1.0 | licenses/cxd4/COPYING |
| SoftRDP | static in `ragewars` | MIT with BSD-3-Clause and MIT notices for derived material | licenses/softrdp/ |
| Pixel Sagas Turok (title wordmark) | rendered artwork in setup wizard and README | OFL-1.1 | licenses/pixel-sagas-turok/OFL.txt |
| zlib | lib/libz.so.1 | zlib | licenses/libz/copyright |
| zstd | lib/libzstd.so.1 | BSD-3-Clause (or GPL-2.0) | licenses/libzstd/copyright |
| C++ runtime: libstdc++, libgcc_s | lib/ | GPL-3.0-or-later with the GCC Runtime Library Exception | licenses/libstdc++, licenses/libgcc_s |
| fmt, spdlog, tinyxml2, libzip, bzip2, liblzma, OpenSSL libcrypto | lib/ | MIT, MIT, zlib, BSD-3-Clause, bzip2 license, 0BSD/public domain, Apache-2.0 | licenses/<library>/copyright |
| Khronos Vulkan loader | self-test only (`libvulkan1`, system on Linux; bundled on Windows) | Apache-2.0 | licenses/vulkan-loader/copyright |
| Mesa lavapipe (software Vulkan) | self-test only (`mesa-vulkan-drivers`, system on Linux; bundled on Windows) | MIT | licenses/mesa-lavapipe/copyright |
| Mesa 26.3.1 llvmpipe OpenGL (mesa-dist-win release-mingw, sha256 c7d8c39f43a248a06debb5523d39facb58d0e029e0334ed49bfd23273e4809cf) | Windows x86_64 `software\opengl32.dll` and `software\libgallium_wgl.dll`, loaded only when the system OpenGL cannot run the game | MIT, with LLVM under Apache-2.0 WITH LLVM-exception | packaging/windows/THIRD-PARTY.txt |

## Original C platform imports

`code/game` now holds only the game fork's src, include, versions, linker
layout and blob metadata. The 510-file copied SDK tree is removed, including
its libultra, libgcc, libsn, MATH, RNC and boot material. No decompiled SDK from
that tree remains. The 46 imported audio units and their header are retained for parity. The
desktop release selects the native mixer and players and omits the legacy
driver and vendored RSP audio from the game link. The source distribution
still contains those parity providers. See PROVENANCE.md for the exception
and artifact checks.
The RWE-owned shim fork in `shim/` supplies the hand-written OS, audio, matrix,
libc and RNC implementations (GPL-3.0-or-later; shim SPDX headers). Its
`boot/n64c_guest_*.h` files declare the original C ABI without importing SDK
headers; generated linker bindings connect them to the native shim. The
compiler provides its own runtime. Game declarations in `code/game/include`
retain game-specific record layouts and function signatures, with no SDK code
or implementation imported into their replacements.

Variadic support comes from the target compiler's `<stdarg.h>`. No copied SDK
or game-local MIPS stdarg provider overrides the native argument ABI.

The original-C desktop executable includes a placed data image generated from
the game fork. Game resource packs, audio samples, songs, dialogue and
selected startup data come from the user's verified US rev 1 ROM, including
the intensity texture, selected text pools, numeric, Huffman and lighting
falloff tables, the menu catalogues and the paged collision setup table. The boot policy
records the extents and native layouts. Release settings omit the identified
SDK-region fragments and audio diagnostics from the generated image. The
remaining image extents still require release qualification.
