# Sources and licenses

monkeywars is GPL-3.0-or-later. The full GPL version 3 text is in LICENSE;
our source headers grant version 3 or any later version. Vendored components
retain their original notices and licenses.

| Component | Version / scope | License and retained notice |
|---|---|---|
| monkeywars engine, platform adapters, audio mixer, tests, tools, CMake and shaders | Project-owned source | GPL-3.0-or-later, LICENSE and source SPDX headers |
| Rage Wars game source fork | code/game, from RageWarsDecomp | The decomp's own terms |
| SDL3 | 7f3ae3d57459e59943a4ecfefc8f6277ec6bf540, fetched by CMake | zlib, upstream LICENSE.txt |
| SDL3 HIDAPI and yuv2rgb | Included in the SDL pin | BSD-3-Clause option for HIDAPI (src/hidapi/LICENSE-bsd.txt); yuv2rgb src/video/yuv2rgb/LICENSE |
| SDL3 Khronos headers, stb_image, X11 helpers and filesystem helper | Included in the SDL pin | Apache-2.0 or MIT as identified by their retained headers; stb_image uses its MIT option |
| SDL3 CMake Git revision helper | Included in the SDL pin | BSL-1.0, cmake/GetGitRevisionDescription.cmake and .cmake.in |
| SDL3 libm | Included in the SDL pin | Sun permissive notice retained in each applicable source/header |
| SDL3 HIDAPI Autoconf macros | Unused by this CMake build | GPL-2.0-or-later with their stated exceptions; original notices retained |
| Pixel Sagas Turok font (title wordmark) | Free font by Pixel Sagas, https://www.pixelsagas.com/; rendered into docs/assets/monkeywars-logo.png and the setup wizard (font files not redistributed) | SIL Open Font License 1.1; packaging/linux/licenses/pixel-sagas-turok/OFL.txt |
| Monocypher | 4.0.2, unchanged in the UDP plugin of the engine source (`plugins/netudp/vendor/monocypher`), fetched by CMake | BSD-2-Clause or CC0-1.0; packaging/linux/licenses/monocypher/LICENCE.txt |
| rcheevos | 12.5.0, unchanged in the achievement plugin of the engine source (`plugins/retroachievements/vendor/rcheevos`), fetched by CMake | MIT; packaging/linux/licenses/rcheevos/LICENSE |
| ozz-animation | 744eb9d99f606eda849acb0b1204f7a3dc20bca1 (0.17.0), fetched by CMake for the animation plugin of the engine source | MIT; packaging/linux/licenses/ozz-animation/LICENSE |
| Jolt Physics | cf16769bb0ede9c45d57d06068ff0689e9702f5c (5.7.0), fetched by CMake for the physics plugin of the engine source | MIT; packaging/linux/licenses/jolt-physics/LICENSE |

SDL is fetched, not copied into this repository. Its notices remain in its
source directory. SDL tests/examples/test library are disabled: their test-only
media and fonts are neither linked nor shipped here (the upstream test notices
include public-domain/permissive test code, OFL-1.1 font data, and separately
licensed sample media). These are not part of the project's GPL grant.

Every build fetches, never copies: MoTech (the engine core and its plugins, pinned in `cmake/motech.cmake`),
ozz-animation and Jolt Physics (pinned in `cmake/fighter.cmake`), MoAExampleMods (pinned in `cmake/moa.cmake`), SDL3,
the installer kit (MIT, pinned in `cmake/install.cmake`) and stb 0bc88af (MIT or public domain).

## Third-party components in the Linux package

Every component below ships in the package, statically in `monkeywars` or as a library in `lib/`. License texts sit in
the package under `licenses/<name>/`, from `packaging/linux/licenses/` and from the Debian copyright files collected by
`packaging/linux/bundle.cmake`. That step copies every shared library the game links beyond libc and the GL stack. The
`lib/` rows list what the x86_64 build links.

| Component | Where it ships | License | Text in the package |
|---|---|---|---|
| SDL3 (pin above) | static in `monkeywars` | zlib | licenses/sdl3/LICENSE |
| MoTech | static in `monkeywars` | see the MoTech repository | none |
| MoAExampleMods | static in `monkeywars` | see the MoAExampleMods repository | none |
| Installer kit and UDP backend | static in `monkeywars` | MIT | none |
| stb (stb_vorbis) | static in `monkeywars` | MIT or public domain | licenses/stb/LICENSE |
| ozz-animation (pin above) | static in `monkeywars` | MIT | licenses/ozz-animation/LICENSE |
| Jolt Physics (pin above) | static in `monkeywars` | MIT | licenses/jolt-physics/LICENSE |
| Monocypher | static in `monkeywars` | BSD-2-Clause or CC0-1.0 | licenses/monocypher/LICENCE.txt |
| rcheevos | static in `monkeywars` | MIT | licenses/rcheevos/LICENSE |
| Pixel Sagas Turok (title wordmark) | rendered artwork in setup wizard and README | OFL-1.1 | licenses/pixel-sagas-turok/OFL.txt |
| Wayland client and cursor | lib/ | MIT | licenses/libwayland-client, licenses/libwayland-cursor |
| libxkbcommon | lib/ | MIT and MIT-style notices | licenses/libxkbcommon/copyright |
| Fontconfig | lib/ | MIT-style | licenses/libfontconfig/copyright |
| FreeType | lib/ | FTL or GPL-2.0-or-later | licenses/libfreetype/copyright |
| libffi, Expat | lib/ | MIT | licenses/libffi, licenses/libexpat |
| zlib, bzip2 | lib/ | zlib, bzip2 license | licenses/libz, licenses/libbz2 |
| libpng | lib/ | PNG Reference Library License | licenses/libpng16/copyright |
| Brotli decoder | lib/ | MIT | licenses/libbrotlidec, licenses/libbrotlicommon |
| DirectXShaderCompiler v1.9.2609 (release archive, sha256 96faadc7f5c282d2ffda49804beb4c3ee38127bc252b723234e3c5cdf7aa39a1) | Windows builds only: compiles the embedded DXIL shaders, not shipped | NCSA | in the release archive |
| SPIRV-Cross (vulkan-sdk-1.4.350.1) | Windows builds only: turns the SPIR-V shaders into HLSL, not shipped | Apache-2.0 | in the pinned sources |

## Original C platform imports

`code/game` now holds only the game fork's src, include, versions, linker
layout and blob metadata. The 510-file copied SDK tree is removed, including
its libultra, libgcc, libsn, MATH, RNC and boot material. No decompiled SDK from
that tree remains. The game units compile as plain C sources and run on the
MoTech engine through the plugins in `code/sys`, `code/renderer`, `code/input`,
`code/audio` and `code/assets`. The compiler provides its own runtime and
variadic support comes from the target compiler's `<stdarg.h>`.

The executable embeds no data image of the cartridge. It carries the baked light of the 36 levels (`code/assets/light`), which our
own baker made: the colour of the light on each wall, which holds the room colours of the cartridge, the light in the air and our own
lamps. It holds no picture and no wall outline. Game resource packs, audio samples, songs, dialogue and
selected startup data come from the user's verified US rev 1 ROM, including
the intensity texture, selected text pools, numeric, Huffman and lighting
falloff tables, the menu catalogues and the paged collision setup table, and
the importer writes them as plain files.
