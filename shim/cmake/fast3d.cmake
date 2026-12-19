# SPDX-License-Identifier: GPL-3.0-or-later
# Consumer contract: n64c_dep (defined here unless the consumer has its own; cmake/deps.cmake), the
# SDL3::SDL3-static target, N64C_M32 and the n64compat target (cmake/n64compat.cmake).
# Fast3D renderer (LUS c6ecfdb, Emill MIT lineage) built from the pinned sources against the
# clean interface headers in fast3d/ (fast3d_grey_headers.txt). A checked compile view repairs the
# texture address contract without changing pinned sources. Clean headers come first; every grey LUS header is
# replaced by a stub that stops the build if anything still includes it.
get_filename_component(N64C_SHIM_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT COMMAND n64c_dep)
    include("${CMAKE_CURRENT_LIST_DIR}/deps.cmake")
endif()
if(NOT N64C_M32 AND NOT (CMAKE_SIZEOF_VOID_P EQUAL 8))
    message(FATAL_ERROR "The Fast3D renderer requires N64C_M32=ON or a 64-bit target")
endif()
# The consumer already adds -m32 to the C and C++ flags on 32-bit builds; C++ is enabled here with them.
if(NOT ANDROID OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86)")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -msse2 -mfpmath=sse")
endif()
enable_language(CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # no C++ modules; skips a dependency scan per source
if(N64C_M32 AND NOT WIN32 AND NOT ANDROID)
    # Find the i386 multiarch builds of the system libraries (tools/i386-deps.sh installs them).
    set(CMAKE_LIBRARY_ARCHITECTURE i386-linux-gnu)
endif()
if(NOT TARGET SDL3::SDL3-static)
    message(FATAL_ERROR "The Fast3D renderer needs the consumer's SDL3::SDL3-static target")
endif()
set(fast3d_dir "${N64C_SHIM_DIR}/fast3d")

n64c_dep(lus https://github.com/Kenix3/libultraship.git c6ecfdb491cc3a0d08aa04eff2f17f0bf5946297
    GIT_SHALLOW FALSE
    GIT_SUBMODULES ""
    SOURCE_SUBDIR fetch-only)
# Dependencies at the versions LUS pins in cmake/dependencies/common.cmake. ImGui takes LUS's
# own configuration patch (ImTextureID as a pointer, which the renderer API relies on).
n64c_dep(lus_imgui https://github.com/ocornut/imgui.git v1.91.9b-docking
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR fetch-only)
n64c_dep(lus_threadpool https://github.com/bshoshany/thread-pool.git v4.1.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR fetch-only)
n64c_dep(lus_prism https://github.com/KiritoDv/prism-processor.git 1de054450e7b3c5f777d2e3dfcb228ad120c329d
    GIT_SHALLOW FALSE)
n64c_dep(lus_monocypher https://github.com/LoupVaillant/Monocypher.git 0d85f98c9d9b0227e42cf795cb527dff372b40a4
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR fetch-only)
n64c_dep(lus_stb https://github.com/nothings/stb.git 0bc88af4de5fb022db643c2d8e549a0927749354
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR fetch-only)
set(PRISM_STANDALONE OFF CACHE BOOL "" FORCE)
if(WIN32)
    # Windows (mingw-w64): window and GL context come from SDL (WGL); there is no EGL device to pick, and the C++
    # libraries have no system package, so they are built from their pinned sources (licences in SOURCES.md). They are
    # defined before prism, which looks spdlog up itself and must not find the build host's.
    set(CMAKE_DISABLE_FIND_PACKAGE_spdlog ON)
    set(CMAKE_DISABLE_FIND_PACKAGE_fmt ON)
    include("${CMAKE_CURRENT_LIST_DIR}/fast3d_win_deps.cmake")
elseif(NOT ANDROID AND NOT N64C_M32)
    set(CMAKE_DISABLE_FIND_PACKAGE_spdlog ON)
    set(CMAKE_DISABLE_FIND_PACKAGE_fmt ON)
    include("${CMAKE_CURRENT_LIST_DIR}/fast3d_linux64_deps.cmake")
endif()
FetchContent_MakeAvailable(lus lus_imgui lus_threadpool lus_prism lus_monocypher lus_stb)
# prism replaces CMAKE_CXX_FLAGS in its own CMakeLists, so it gets the port's pointer width here.
if(N64C_M32 AND NOT ANDROID)
    target_compile_options(prism PRIVATE -m32 -msse2 -mfpmath=sse)
elseif(NOT ANDROID OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86)")
    target_compile_options(prism PRIVATE -msse2 -mfpmath=sse)
endif()
execute_process(COMMAND git -C "${lus_imgui_SOURCE_DIR}" apply --reverse --check
        "${lus_SOURCE_DIR}/cmake/dependencies/patches/imgui-fixes-and-config.patch"
    RESULT_VARIABLE fast3d_imgui_patched OUTPUT_QUIET ERROR_QUIET)
if(NOT fast3d_imgui_patched EQUAL 0)
    execute_process(COMMAND git -C "${lus_imgui_SOURCE_DIR}" apply
            "${lus_SOURCE_DIR}/cmake/dependencies/patches/imgui-fixes-and-config.patch"
        COMMAND_ERROR_IS_FATAL ANY)
endif()

find_package(Threads REQUIRED)
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    # x86_64 imports no opengl32.dll (fast3d/f3d_gl_import.h): every export is a thunk the window binds to the OpenGL
    # library SDL loaded, the system one or the bundled software one.
    add_library(fast3d_gl_import STATIC "${fast3d_dir}/f3d_gl_import_win.c")
    target_compile_options(fast3d_gl_import PRIVATE -Wall -Wextra -Werror)
    add_library(OpenGL::GL INTERFACE IMPORTED)
    target_link_libraries(OpenGL::GL INTERFACE fast3d_gl_import)
    set(FAST3D_OPENGL_TARGET OpenGL::GL)
elseif(WIN32)
    find_package(OpenGL REQUIRED)
    set(FAST3D_OPENGL_TARGET OpenGL::GL)
elseif(ANDROID)
    # The NDK has no system packages: the four libraries LUS uses are built from pinned sources, and the GL backend
    # is OpenGL ES 3 (LUS USE_OPENGLES; <GLES3/gl3.h>, libGLESv3).
    n64c_dep(nlohmann_json https://github.com/nlohmann/json.git v3.11.3 GIT_SHALLOW TRUE)
    n64c_dep(tinyxml2 https://github.com/leethomason/tinyxml2.git 10.0.0 GIT_SHALLOW TRUE)
    n64c_dep(spdlog https://github.com/gabime/spdlog.git v1.14.1 GIT_SHALLOW TRUE)
    n64c_dep(libzip https://github.com/nih-at/libzip.git v1.10.1 GIT_SHALLOW TRUE)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    set(JSON_Install OFF CACHE BOOL "" FORCE)
    set(tinyxml2_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(SPDLOG_INSTALL OFF CACHE BOOL "" FORCE)
    foreach(option BUILD_TOOLS BUILD_REGRESS BUILD_EXAMPLES BUILD_DOC BUILD_SHARED_LIBS ENABLE_COMMONCRYPTO
            ENABLE_GNUTLS ENABLE_MBEDTLS ENABLE_OPENSSL ENABLE_WINDOWS_CRYPTO ENABLE_BZIP2 ENABLE_LZMA ENABLE_ZSTD)
        set(${option} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_MakeAvailable(nlohmann_json tinyxml2 spdlog libzip)
    if(NOT TARGET tinyxml2::tinyxml2)
        add_library(tinyxml2::tinyxml2 ALIAS tinyxml2)
    endif()
    if(NOT TARGET libzip::zip)
        add_library(libzip::zip ALIAS zip)
    endif()
    add_library(OpenGL::GL INTERFACE IMPORTED)
    target_link_libraries(OpenGL::GL INTERFACE GLESv3)
    set(FAST3D_OPENGL_TARGET OpenGL::GL)
else()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # Require GLVND libOpenGL.so.0 so Linux binaries never silently fall back to legacy libGL.so.1
        # (which transitively links libGLX.so.0 and libX11.so.6).
        set(OpenGL_GL_PREFERENCE GLVND)
        find_package(OpenGL REQUIRED COMPONENTS OpenGL)
        set(FAST3D_OPENGL_TARGET OpenGL::OpenGL)
    else()
        find_package(OpenGL REQUIRED)
        set(FAST3D_OPENGL_TARGET OpenGL::GL)
    endif()
    find_library(FAST3D_EGL_LIBRARY EGL REQUIRED) # n64c_f3d picks the software EGL device
    if(N64C_M32)
        find_package(nlohmann_json REQUIRED)
        find_package(tinyxml2 REQUIRED)
        find_package(spdlog REQUIRED)
        find_package(libzip REQUIRED)
    endif()
endif()

add_library(fast3d_imgui STATIC
    ${lus_imgui_SOURCE_DIR}/imgui.cpp ${lus_imgui_SOURCE_DIR}/imgui_demo.cpp
    ${lus_imgui_SOURCE_DIR}/imgui_draw.cpp ${lus_imgui_SOURCE_DIR}/imgui_tables.cpp
    ${lus_imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${lus_imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${lus_imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp)
target_include_directories(fast3d_imgui SYSTEM PUBLIC ${lus_imgui_SOURCE_DIR} ${lus_imgui_SOURCE_DIR}/backends)
target_link_libraries(fast3d_imgui PRIVATE SDL3::SDL3-static)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/fast3d-stb/stb_impl.c"
    "#define STB_IMAGE_IMPLEMENTATION\n#include \"stb_image.h\"\n")
add_library(fast3d_stb STATIC "${CMAKE_CURRENT_BINARY_DIR}/fast3d-stb/stb_impl.c")
target_include_directories(fast3d_stb PUBLIC ${lus_stb_SOURCE_DIR})
add_library(fast3d_monocypher STATIC
    ${lus_monocypher_SOURCE_DIR}/src/monocypher.c
    ${lus_monocypher_SOURCE_DIR}/src/optional/monocypher-ed25519.c)
target_include_directories(fast3d_monocypher PUBLIC
    ${lus_monocypher_SOURCE_DIR}/src ${lus_monocypher_SOURCE_DIR}/src/optional)

# Grey header guard: one stub per grey LUS include path that has no clean replacement.
set(fast3d_guard "${CMAKE_CURRENT_BINARY_DIR}/fast3d-guard")
file(REMOVE_RECURSE "${fast3d_guard}")
set(fast3d_grey_list "${CMAKE_CURRENT_LIST_DIR}/fast3d_grey_headers.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${fast3d_grey_list}")
file(STRINGS "${fast3d_grey_list}" fast3d_grey_headers REGEX "^[^#]")
foreach(header IN LISTS fast3d_grey_headers)
    if(NOT EXISTS "${fast3d_dir}/include/${header}")
        file(WRITE "${fast3d_guard}/${header}"
            "#error \"grey LUS header ${header} is blocked (shim/cmake/fast3d_grey_headers.txt)\"\n")
    endif()
endforeach()

# Renderer, OpenGL/SDL backends and the ship framework they use. Left out: the grey bridge and
# os_* code (src/libultraship), Fast3dWindow/Fast3dGui and the SDL backend (they wire LUS's GUI and
# grey debugger window; the port has its own window, fast3d/f3d_window.cpp), the OTR display-list/vertex/matrix resources and their factories
# (they need the game-facing GBI), scripting and MPQ archives (off), non-Linux backends.
set(lus_src "${lus_SOURCE_DIR}/src")
file(GLOB_RECURSE fast3d_sources CONFIGURE_DEPENDS "${lus_src}/fast/*.cpp" "${lus_src}/ship/*.cpp" "${lus_src}/ship/*.c")
set(fast3d_excluded
    "/fast/Fast3d(Window|Gui)\\.cpp|/fast/backends/gfx_(direct3d|dxgi|metal|sdl)|/fast/resource/factory/|/fast/resource/type/(DisplayList|Vertex|Matrix)\\.cpp|/ship/(scripting|security|port)/|WasapiAudioPlayer|CoreAudioAudioPlayer|/ship/utils/Apple")
if(WIN32)
    # The ship audio component names its WASAPI player on Windows; it builds with mingw-w64's COM headers.
    string(REPLACE "|WasapiAudioPlayer" "" fast3d_excluded "${fast3d_excluded}")
endif()
list(FILTER fast3d_sources EXCLUDE REGEX "${fast3d_excluded}")
# SegAddr marks segmented addresses with bit zero; small even host pointers are
# valid. The upstream magnitude/module heuristic drops ordinary Win32 heap views.
file(READ "${lus_src}/fast/interpreter.cpp" fast3d_interpreter)
set(texture_guard_begin "    // If the resolved address is still in the N64 segmented range")
set(texture_guard_end "    gfx->GfxDpSetTextureImage(C0(21, 3)")
string(FIND "${fast3d_interpreter}" "${texture_guard_begin}" guard_begin)
string(FIND "${fast3d_interpreter}" "${texture_guard_end}" guard_end)
if(guard_begin LESS 0 OR guard_end LESS guard_begin)
    message(FATAL_ERROR "Fast3D texture address contract changed; review the pinned source")
endif()
math(EXPR guard_length "${guard_end} - ${guard_begin}")
string(SUBSTRING "${fast3d_interpreter}" ${guard_begin} ${guard_length} old_guard)
string(REPLACE "${old_guard}" "" fast3d_interpreter "${fast3d_interpreter}")
set(texture_resolve "    uintptr_t i = (uintptr_t)gfx->SegAddr(cmd->words.w1);")
string(FIND "${fast3d_interpreter}" "${texture_resolve}" texture_resolve_at)
if(texture_resolve_at LESS 0)
    message(FATAL_ERROR "Fast3D texture resolver changed; review the pinned source")
endif()
string(REPLACE "${texture_resolve}" "${texture_resolve}
    if (!N64c::TextureAddressValid(cmd->words.w1, i)) return false;"
    fast3d_interpreter "${fast3d_interpreter}")
# A viewport or scissor set inside a framebuffer takes that framebuffer's row order (f3d_area.h).
set(fb_area_y "        area->y = mActiveFrameBuffer->second.orig_height - area->y;")
string(FIND "${fast3d_interpreter}" "${fb_area_y}" fb_area_y_at)
if(fb_area_y_at LESS 0)
    message(FATAL_ERROR "Fast3D framebuffer viewport/scissor contract changed; review the pinned source")
endif()
string(REPLACE "${fb_area_y}" "        area->y = N64c::FramebufferAreaY(area->y, area->height, mActiveFrameBuffer->second.orig_height,
                                         mRapi->GetClipParameters().invertY);"
    fast3d_interpreter "${fast3d_interpreter}")
# The widescreen mapping of viewports, scissors and fills against the centred 4:3 frame (f3d_widescreen.h). Each anchor
# must occur once in the pinned source, or the build stops for a review.
function(fast3d_patch anchor replacement)
    string(FIND "${fast3d_interpreter}" "${anchor}" first)
    string(FIND "${fast3d_interpreter}" "${anchor}" last REVERSE)
    if(first LESS 0 OR NOT first EQUAL last)
        message(FATAL_ERROR "Fast3D widescreen contract changed (anchor not found once): ${anchor}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" patched "${fast3d_interpreter}")
    set(fast3d_interpreter "${patched}" PARENT_SCOPE)
endfunction()
# The texture decode scratch image grows with the textures drawn (f3d_upload_buffer.h) in place of one 256 MiB block
# sized for the largest image the GL takes.
fast3d_patch("    if (mTexUploadBuffer == nullptr) {
        // We cap texture max to 8k, because why would you need more?
        int max_tex_size = std::min(8192, mRapi->GetMaxTextureSize());
        mTexUploadBuffer = (uint8_t*)malloc(max_tex_size * max_tex_size * 4);
    }
" "")
fast3d_patch("    free(mTexUploadBuffer);\n" "")
fast3d_patch("        memcpy(mTexUploadBuffer + i, addr + j, safeLineSizeBytes);"
    "        memcpy(mTexUploadBuffer.Span((size_t)i + safeLineSizeBytes) + i, addr + j, safeLineSizeBytes);")
fast3d_patch("        memset(mTexUploadBuffer + resourceImageSizeBytes, 0, numLoadedBytes - resourceImageSizeBytes);"
    "        memset(mTexUploadBuffer.Span(numLoadedBytes) + resourceImageSizeBytes, 0, numLoadedBytes - resourceImageSizeBytes);")
string(REGEX REPLACE "UploadTexture\\(mTexUploadBuffer, ([^,]+), ([^)]+)\\)"
    "UploadTexture(mTexUploadBuffer.Span((size_t)(\\1) * (size_t)(\\2) * 4), \\1, \\2)"
    fast3d_interpreter "${fast3d_interpreter}")
string(FIND "${fast3d_interpreter}" "UploadTexture(mTexUploadBuffer," fast3d_upload_left)
if(NOT fast3d_upload_left LESS 0)
    message(FATAL_ERROR "Fast3D texture upload contract changed; review the pinned source")
endif()
# Manual VI allocations still use the viewport and scissor ratios of their applied size.
fast3d_patch("        if (mActiveFrameBuffer->second.resize) {
            area->width *= RATIO_X(mActiveFrameBuffer, mCurDimensions);"
    "        if (N64c::SurfaceHasScaledCoordinates(mActiveFrameBuffer->second)) {
            area->width *= RATIO_X(mActiveFrameBuffer, mCurDimensions);")
fast3d_patch("(!mActiveFrameBuffer->second.resize || mActiveFrameBuffer->second.forceFixedAspect)"
    "(!N64c::SurfaceHasScaledCoordinates(mActiveFrameBuffer->second) || mActiveFrameBuffer->second.forceFixedAspect)")
fast3d_patch("        return x * (4.0f / 3.0f) / ((float)mCurDimensions.width / (float)mCurDimensions.height);
    }
}"
    "        return N64c::WideClipX(x, mCurDimensions.width, mCurDimensions.height);
    }
}

float Interpreter::AdjYForAspectRatio(float y) const {
    if (mFbActive && mActiveFrameBuffer != mFrameBuffers.end() &&
        (!N64c::SurfaceHasScaledCoordinates(mActiveFrameBuffer->second) || mActiveFrameBuffer->second.forceFixedAspect)) {
        return y;
    } else {
        return N64c::WideClipY(y, mCurDimensions.width, mCurDimensions.height);
    }
}")
fast3d_patch("        x = AdjXForAspectRatio(x);"
    "        x = AdjXForAspectRatio(x);
        y = AdjYForAspectRatio(y);")
fast3d_patch("    ulxf = AdjXForAspectRatio(ulxf);
    lrxf = AdjXForAspectRatio(lrxf);"
    "    ulxf = AdjXForAspectRatio(ulxf);
    lrxf = AdjXForAspectRatio(lrxf);
    ulyf = AdjYForAspectRatio(ulyf);
    lryf = AdjYForAspectRatio(lryf);")
# The shim allocates manual VI surfaces during display-list translation. StartFrame must
# keep those allocations when the drawable changes, just as it keeps fixed-size surfaces.
fast3d_patch("            uint32_t width = fb.second.orig_width, height = fb.second.orig_height;
            if (fb.second.resize) {
                AdjustWidthHeightForScale(width, height, fb.second.native_width, fb.second.native_height);
            }"
    "            if (!fb.second.resize)
                continue;
            uint32_t width = fb.second.orig_width, height = fb.second.orig_height;
            AdjustWidthHeightForScale(width, height, fb.second.native_width, fb.second.native_height);")
# Each vertex records whether it was loaded under an orthographic projection (WideScreenLayer reads it).
fast3d_patch("void Interpreter::GfxSpVertex(size_t n_vertices, size_t dest_index, const F3DVtx* vertices) {\n    for (size_t i = 0; i < n_vertices; i++, dest_index++) {"
    "void Interpreter::GfxSpVertex(size_t n_vertices, size_t dest_index, const F3DVtx* vertices) {\n    const bool n64c_ortho = N64c::ProjectionIsOrthographic(mRsp->P_matrix);\n    for (size_t i = 0; i < n_vertices; i++, dest_index++) {")
fast3d_patch("        d->z = z;
        d->w = w;
" "        d->z = z;
        d->w = w;
        d->orthographic = n64c_ortho;
")
# Replay the HUD brackets from the host copy of the list, through the existing texture-image decoder.
# Each marker payload has exactly one kind (f3d_markers.h), so one switch routes it to exactly one handler.
fast3d_patch("${texture_resolve}" "    if (cmd->words.w0 == N64c::kHudMarker) {
        const uintptr_t n64c_marker = cmd->words.w1;
        const N64c::MarkerKind n64c_kind = N64c::MarkerKindOf(n64c_marker);
        if (N64c::MarkerFlushesBatch(n64c_kind)) {
            N64c::g_flush_cause = N64c::FlushMarker;
            gfx->Flush();
        }
        switch (n64c_kind) {
        case N64c::MarkerKind::Hud:
            N64c::g_wide_hud_anchor =
                n64c_marker == N64c::kHudLeftBegin || n64c_marker == N64c::kHudPanelLeftBegin ? N64c::WideLeft
                : n64c_marker == N64c::kHudRightBegin || n64c_marker == N64c::kHudPanelRightBegin ? N64c::WideRight
                : N64c::WideNone;
            N64c::g_wide_hud_panel =
                n64c_marker == N64c::kHudPanelLeftBegin || n64c_marker == N64c::kHudPanelRightBegin;
            return false;
        case N64c::MarkerKind::Panel: {
            gfx->Flush();
            const unsigned slot = (unsigned)(n64c_marker - N64c::kPanelBeginBase);
            N64c::g_wide_panel = N64c::IsPanelBegin(n64c_marker) && slot < N64c::g_wide_panels.count
                                     ? N64c::g_wide_panels.panel[slot] : N64c::WidePanel{};
            gfx->mRdp->viewport_or_scissor_changed = true;
            return false;
        }
        case N64c::MarkerKind::Border:
            N64c::g_wide_border = n64c_marker == N64c::kBorderLeftBegin ? N64c::WideLeft
                                  : n64c_marker == N64c::kBorderRightBegin ? N64c::WideRight
                                  : n64c_marker == N64c::kBorderTopBegin ? N64c::WideTop
                                  : n64c_marker == N64c::kBorderBottomBegin ? N64c::WideBottom : N64c::WideNone;
            return false;
        case N64c::MarkerKind::World:
            if (N64c::g_world_boundary) N64c::g_world_boundary(n64c_marker == N64c::kWorldBegin);
            return false;
        case N64c::MarkerKind::MenuCover:
            if (N64c::g_opcode_timing && n64c_marker == N64c::kMenuCoverBegin) {
                N64c::g_texture_switch[4]++;
                N64c::g_texture_switch[5] += N64c::g_task_draws;
            }
            if (N64c::g_rock_suppress && n64c_marker == N64c::kMenuCoverBegin) {
                // The rock's draws were held back. The cover clears g_rock_redo when its kept copy matches. When it
                // does not, the rock plays again from its first command with the textures record put back.
                N64c::g_rock_suppress = false;
                N64c::g_rock_redo = true;
                if (N64c::g_menu_boundary) N64c::g_menu_boundary(true);
                if (!N64c::g_rock_redo) {
                    N64c::g_rock_skips++;
                    return false;
                }
                N64c::g_rock_redo = false;
                N64c::g_rock_redos++;
                if (g_exec_stack.cmd_stack.size() == N64c::g_rock_depth && N64c::g_rock_resume) {
                    *gfx->mRdp = gfx->mN64cRockSavedRdp;
                    gfx->mRdp->textures_changed[0] = true;
                    gfx->mRdp->textures_changed[1] = true;
                    gfx->mRdp->viewport_or_scissor_changed = true;
                    gfx->mN64cTexUseRecord = N64c::g_rock_record;
                    *cmd0 = (F3DGfx*)N64c::g_rock_resume;
                    return true;
                }
                return false;
            }
            if (N64c::g_menu_boundary) N64c::g_menu_boundary(n64c_marker == N64c::kMenuCoverBegin);
            return false;
        case N64c::MarkerKind::RockSkip:
            gfx->Flush();
            gfx->mN64cRockSavedRdp = *gfx->mRdp;
            N64c::g_rock_suppress = true;
            N64c::g_rock_resume = (void*)(cmd + 1);
            N64c::g_rock_depth = g_exec_stack.cmd_stack.size();
            N64c::g_rock_record = gfx->mN64cTexUseRecord;
            return false;
        case N64c::MarkerKind::Weapon:
            N64c::g_weapon_pass = (n64c_marker == N64c::kWeaponBegin);
            return false;
        case N64c::MarkerKind::FullWide:
            N64c::g_wide_full_rect = (n64c_marker == N64c::kFullWideBegin);
            return false;
        case N64c::MarkerKind::MenuZoom:
            N64c::g_menu_zoom = (n64c_marker == N64c::kMenuZoomBegin) ? gfx->mN64cDraw->menu_zoom_factor : 1.0f;
            return false;
        case N64c::MarkerKind::MenuFont:
            N64c::g_menu_font = (n64c_marker == N64c::kMenuFontBegin);
            return false;
        case N64c::MarkerKind::PakPart: {
            const uint32_t pak_raw = (uint32_t)(n64c_marker - N64C_PAK_PART_MARKER);
            const uint32_t pak_id = pak_raw & ~N64C_PAK_PART_BIASED_FLAG;
            if (pak_id < N64C_PAK_COUNT) {
                N64c::g_pak_part = (N64cPakPart)pak_id;
                N64c::g_pak_biased = (pak_raw & N64C_PAK_PART_BIASED_FLAG) != 0;
                return false;
            }
            break;
        }
        case N64c::MarkerKind::NativeFill:
            if (N64c::g_native_fill) {
                gfx->Flush();
                N64c::g_native_fill((uint64_t)n64c_marker);
            }
            return false;
        case N64c::MarkerKind::None:
            break;
        }
    }
${texture_resolve}")
    fast3d_patch("    mBufVbo = new float[MAX_TRI_BUFFER * (32 * 3)];"
        "    mBufVbo = new float[MAX_TRI_BUFFER * (40 * 3)];")
    fast3d_patch("    const bool n64c_ortho = N64c::ProjectionIsOrthographic(mRsp->P_matrix);\n    for (size_t i = 0; i < n_vertices; i++, dest_index++) {"
        "    const bool n64c_ortho = N64c::ProjectionIsOrthographic(mRsp->P_matrix);\n    const bool dyn_active = N64c::DynamicLightEffectiveEnabled();\n    for (size_t i = 0; i < n_vertices; i++, dest_index++) {")
    fast3d_patch("        float world_pos[3] = { 0.0 };
        if (mRsp->geometry_mode & G_LIGHTING_POSITIONAL) {
            float(*mtx)[4] = mRsp->modelview_matrix_stack[mRsp->modelview_matrix_stack_size - 1];
            world_pos[0] = v->ob[0] * mtx[0][0] + v->ob[1] * mtx[1][0] + v->ob[2] * mtx[2][0] + mtx[3][0];
            world_pos[1] = v->ob[0] * mtx[0][1] + v->ob[1] * mtx[1][1] + v->ob[2] * mtx[2][1] + mtx[3][1];
            world_pos[2] = v->ob[0] * mtx[0][2] + v->ob[1] * mtx[1][2] + v->ob[2] * mtx[2][2] + mtx[3][2];
        }"
        "        float world_pos[3] = { 0.0f, 0.0f, 0.0f };
        if (dyn_active || (mRsp->geometry_mode & G_LIGHTING_POSITIONAL)) {
            float(*mtx)[4] = mRsp->modelview_matrix_stack[mRsp->modelview_matrix_stack_size - 1];
            world_pos[0] = v->ob[0] * mtx[0][0] + v->ob[1] * mtx[1][0] + v->ob[2] * mtx[2][0] + mtx[3][0];
            world_pos[1] = v->ob[0] * mtx[0][1] + v->ob[1] * mtx[1][1] + v->ob[2] * mtx[2][1] + mtx[3][1];
            world_pos[2] = v->ob[0] * mtx[0][2] + v->ob[1] * mtx[1][2] + v->ob[2] * mtx[2][2] + mtx[3][2];
            d->wx = world_pos[0];
            d->wy = world_pos[1];
            d->wz = world_pos[2];
            if (dyn_active && (mRsp->geometry_mode & G_LIGHTING)) {
                float nx = vn->n[0] * mtx[0][0] + vn->n[1] * mtx[1][0] + vn->n[2] * mtx[2][0];
                float ny = vn->n[0] * mtx[0][1] + vn->n[1] * mtx[1][1] + vn->n[2] * mtx[2][1];
                float nz = vn->n[0] * mtx[0][2] + vn->n[1] * mtx[1][2] + vn->n[2] * mtx[2][2];
                float nlen = std::sqrt(nx * nx + ny * ny + nz * nz);
                if (nlen > 1e-5f) {
                    const float inv_nlen = 1.0f / nlen;
                    d->nx = nx * inv_nlen;
                    d->ny = ny * inv_nlen;
                    d->nz = nz * inv_nlen;
                    d->has_normal = 1;
                } else {
                    d->nx = 0.0f; d->ny = 1.0f; d->nz = 0.0f; d->has_normal = 0;
                }
            } else {
                d->nx = 0.0f; d->ny = 0.0f; d->nz = 0.0f; d->has_normal = 0;
            }
        } else {
            d->wx = 0.0f; d->wy = 0.0f; d->wz = 0.0f;
            d->nx = 0.0f; d->ny = 0.0f; d->nz = 0.0f; d->has_normal = 0;
        }")
    fast3d_patch("        case F3DEX2_G_MV_LIGHT: {
            int lightidx = offset / 24 - 2;"
        "        case F3DEX2_G_MV_LIGHT: {
            if (offset >= 96 && ((offset - 96) % 16) == 0 && (offset % 24) != 0) {
                break;
            }
            int lightidx = offset / 24 - 2;")
    fast3d_patch("    struct ShaderProgram* prg = comb->prg[tm];"
        "    // A rock held back for its cover (kRockSkipBegin) imports its textures, so the cover's key still records them,
    // and draws nothing.
    if (N64c::g_rock_suppress) return;
    bool dyn_3d = !is_rect && !screen_layer && N64c::DynamicLightEffectiveEnabled();
    // A triangle no light reaches is shaded the same by either variant. It keeps the lit variant only while lit
    // triangles wait in the buffer, so the cull never adds a flush: the only switch is to lit.
    if (dyn_3d) {
        const float corner0[3] = { v_arr[0]->wx, v_arr[0]->wy, v_arr[0]->wz };
        const float corner1[3] = { v_arr[1]->wx, v_arr[1]->wy, v_arr[1]->wz };
        const float corner2[3] = { v_arr[2]->wx, v_arr[2]->wy, v_arr[2]->wz };
        if (!N64c::DynamicLightsReachTriangle(corner0, corner1, corner2)) {
            dyn_3d = N64c::g_dyn_draw_active && mBufVboLen > 0;
        }
    }
    if (dyn_3d != N64c::g_dyn_draw_active) {
        N64c::g_flush_cause = N64c::FlushDynamicLight;
        Flush();
        N64c::g_dyn_draw_active = dyn_3d;
    }
    const bool enhance_2d = screen_layer && (comb->usedTextures[0] || comb->usedTextures[1]);
    N64c::Draw2DState next_2d{};
    if (enhance_2d) {
        bool rect_in_tile_s = true;
        bool rect_in_tile_t = true;
        if (is_rect && comb->usedTextures[0]) {
            const uint32_t t0 = effective_tile[0];
            const auto& dt0 = mRdp->texture_tile[t0];
            const float active_w = (float)(tex_width2[0] > 0 && tex_width2[0] < tex_width[0] ? tex_width2[0] : tex_width[0]);
            const float active_h = (float)(tex_height2[0] > 0 && tex_height2[0] < tex_height[0] ? tex_height2[0] : tex_height[0]);
            for (int vi = 0; vi < 3; ++vi) {
                float vu = v_arr[vi]->u / 32.0f;
                float vv = v_arr[vi]->v / 32.0f;
                if (dt0.shifts != 0) vu = (dt0.shifts <= 10) ? (vu / (1 << dt0.shifts)) : (vu * (1 << (16 - dt0.shifts)));
                if (dt0.shiftt != 0) vv = (dt0.shiftt <= 10) ? (vv / (1 << dt0.shiftt)) : (vv * (1 << (16 - dt0.shiftt)));
                vu -= dt0.uls / 4.0f;
                vv -= dt0.ult / 4.0f;
                if (vu < -0.25f || vu > active_w + 0.25f) rect_in_tile_s = false;
                if (vv < -0.25f || vv > active_h + 0.25f) rect_in_tile_t = false;
            }
        }
        const bool is_2cyc_2d = (mRdp->other_mode_h & (3U << G_MDSFT_CYCLETYPE)) == G_CYC_2CYCLE;
        next_2d = N64c::MakeDraw2DState(
            comb->usedTextures, tex_width, tex_height, tex_width2, tex_height2,
            mRdp->texture_tile, effective_tile, N64c::g_menu_font, is_rect, use_alpha, is_2cyc_2d,
            mRdp->combine_mode, mRdp->other_mode_l,
            {mRdp->prim_color.r, mRdp->prim_color.g, mRdp->prim_color.b, mRdp->prim_color.a},
            {mRdp->env_color.r, mRdp->env_color.g, mRdp->env_color.b, mRdp->env_color.a},
            rect_in_tile_s, rect_in_tile_t);
    }
    if (enhance_2d != N64c::g_2d_enhance_active || (enhance_2d && N64c::Draw2DStateChanged(next_2d))) {
        N64c::g_flush_cause = N64c::FlushDraw2D;
        Flush();
        N64c::ApplyDraw2DState(enhance_2d, next_2d);
    }
    struct ShaderProgram* prg = comb->prg[tm];")
    fast3d_patch("    for (int i = 0; i < 3; i++) {
        float z = v_arr[i]->z, w = v_arr[i]->w;"
        "    float inv_tex_w[2] = { 0.0f, 0.0f }, inv_tex_h[2] = { 0.0f, 0.0f };
    for (int t = 0; t < 2; t++) {
        if (usedTextures[t]) {
            inv_tex_w[t] = 1.0f / tex_width[t];
            inv_tex_h[t] = 1.0f / tex_height[t];
        }
    }
    float dyn_fnx = 0.0f, dyn_fny = 0.0f, dyn_fnz = 0.0f;
    if (dyn_3d && (!v_arr[0]->has_normal || !v_arr[1]->has_normal || !v_arr[2]->has_normal)) {
        N64c::ComputeTriangleNormal(v_arr[0]->wx, v_arr[0]->wy, v_arr[0]->wz,
                                    v_arr[1]->wx, v_arr[1]->wy, v_arr[1]->wz,
                                    v_arr[2]->wx, v_arr[2]->wy, v_arr[2]->wz,
                                    dyn_fnx, dyn_fny, dyn_fnz);
    }
    for (int i = 0; i < 3; i++) {
        float z = v_arr[i]->z, w = v_arr[i]->w;")
    fast3d_patch("            mBufVbo[mBufVboLen++] = u / tex_width[t];
            mBufVbo[mBufVboLen++] = v / tex_height[t];

            bool clampS = tm & (1 << 2 * t);
            bool clampT = tm & (1 << 2 * t + 1);

            if (clampS) {
                mBufVbo[mBufVboLen++] = (tex_width2[t] - 0.5f) / tex_width[t];
            }

            if (clampT) {
                mBufVbo[mBufVboLen++] = (tex_height2[t] - 0.5f) / tex_height[t];
            }"
        "            mBufVbo[mBufVboLen++] = u * inv_tex_w[t];
            mBufVbo[mBufVboLen++] = v * inv_tex_h[t];

            bool clampS = tm & (1 << 2 * t);
            bool clampT = tm & (1 << 2 * t + 1);

            if (clampS) {
                mBufVbo[mBufVboLen++] = (tex_width2[t] - 0.5f) * inv_tex_w[t];
            }

            if (clampT) {
                mBufVbo[mBufVboLen++] = (tex_height2[t] - 0.5f) * inv_tex_h[t];
            }")
    fast3d_patch("        // struct RGBA *color = &v_arr[i]->color;"
        "        if (dyn_3d) {
            mBufVbo[mBufVboLen++] = v_arr[i]->wx;
            mBufVbo[mBufVboLen++] = v_arr[i]->wy;
            mBufVbo[mBufVboLen++] = v_arr[i]->wz;
            if (v_arr[i]->has_normal) {
                mBufVbo[mBufVboLen++] = v_arr[i]->nx;
                mBufVbo[mBufVboLen++] = v_arr[i]->ny;
                mBufVbo[mBufVboLen++] = v_arr[i]->nz;
            } else {
                mBufVbo[mBufVboLen++] = dyn_fnx;
                mBufVbo[mBufVboLen++] = dyn_fny;
                mBufVbo[mBufVboLen++] = dyn_fnz;
            }
        } else {
            mBufVbo[mBufVboLen++] = 0.0f;
            mBufVbo[mBufVboLen++] = 0.0f;
            mBufVbo[mBufVboLen++] = 0.0f;
            mBufVbo[mBufVboLen++] = 0.0f;
            mBufVbo[mBufVboLen++] = 0.0f;
            mBufVbo[mBufVboLen++] = 0.0f;
        }
        // struct RGBA *color = &v_arr[i]->color;")
# The time of each opcode of a run, when the harness asks for it (f3d_widescreen.h g_opcode_timing).
fast3d_patch("        gfx_step();\n    }\n\n    Flush();\n    mGfxFrameBuffer = 0;\n"
    "        if (N64c::g_opcode_timing) {
            const unsigned n64c_opcode = (unsigned)(cmd->words.w0 >> 24) & 0xffu;
            const unsigned n64c_slot = cmd->words.w0 == N64c::kHudMarker
                ? 256u + (unsigned)N64c::MarkerKindOf((uintptr_t)cmd->words.w1) : n64c_opcode;
            N64c::g_opcode_slot = n64c_slot;
            N64c::g_flush_cause = N64c::FlushOther;
            const auto n64c_begin = std::chrono::steady_clock::now();
            gfx_step();
            N64c::g_opcode_ns[n64c_slot] += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - n64c_begin).count();
            N64c::g_opcode_calls[n64c_slot]++;
        } else {
            gfx_step();
        }
    }

    N64c::g_flush_cause = N64c::FlushFrameEnd;
    Flush();
    mGfxFrameBuffer = 0;\n")
# The draws the interpreter submits, counted by the command that caused them (f3d_widescreen.h g_opcode_slot).
fast3d_patch("    if (mBufVboLen > 0) {\n        mRapi->SetCurrentPrimDepth((float)mRdp->prim_depth / N64_PRIM_DEPTH_MAX);"
    "    if (mBufVboLen > 0) {
        if (N64c::g_opcode_timing) {
            N64c::g_opcode_flushes[N64c::g_opcode_slot]++;
            N64c::g_opcode_flush_tris[N64c::g_opcode_slot] += (uint64_t)mBufVboNumTris;
            N64c::g_flush_cause_all[N64c::g_flush_cause]++;
            N64c::g_task_draws++;
            if (N64c::g_opcode_slot == 0xE4u)
                N64c::g_flush_cause_count[N64c::g_flush_cause]++;
        }
        N64c::g_flush_cause = N64c::FlushOther;
        mRapi->SetCurrentPrimDepth((float)mRdp->prim_depth / N64_PRIM_DEPTH_MAX);")
# The cause of the draws that state changes force, kept for the harness (f3d_widescreen.h FlushCause).
# A texture import submits the draw under way only when it selects another GL texture: TextureCacheLookup flushes
# before it selects or uploads one. A tile set again to the texture it already holds draws on in the same batch.
fast3d_patch("                Flush();\n                ImportTexture(i, tile, false);"
    "                ImportTexture(i, tile, false);")
fast3d_patch("    if (mTextureCache.map.size() >= TEXTURE_CACHE_MAX_SIZE) {\n        // Remove the texture that was least recently used"
    "    N64c::g_flush_cause = N64c::FlushTextureImport;\n    Flush();
    if (mTextureCache.map.size() >= TEXTURE_CACHE_MAX_SIZE) {\n        // Remove the texture that was least recently used")
fast3d_patch("    mRapi->SelectTexture(i, texture_id);\n    mRapi->SetSamplerParameters(i, false, 0, 0);\n    *n = node;"
    "    mRapi->SelectTexture(i, texture_id);\n    mN64cSelectedTexture[i] = texture_id;\n    mRapi->SetSamplerParameters(i, false, 0, 0);\n    *n = node;")
fast3d_patch("            mRapi->SelectTextureFb(fbIt->second);\n"
    "            mRapi->SelectTextureFb(fbIt->second);\n            mN64cSelectedTexture[i] = UINT32_MAX;\n")
fast3d_patch("    gfx->mRapi->SelectTextureFb((uint32_t)cmd->words.w1);\n"
    "    gfx->mRapi->SelectTextureFb((uint32_t)cmd->words.w1);
    for (uint32_t& selected : gfx->mN64cSelectedTexture)
        selected = UINT32_MAX;\n")
fast3d_patch("cmt != mRenderingState.mTextures[i]->second.cmt) {\n                Flush();"
    "cmt != mRenderingState.mTextures[i]->second.cmt) {\n                N64c::g_flush_cause = N64c::FlushSampler;\n                Flush();")
fast3d_patch("    if (prg != mRenderingState.mShaderProgram) {\n        Flush();"
    "    if (prg != mRenderingState.mShaderProgram) {\n        N64c::g_flush_cause = N64c::FlushShader;\n        Flush();")
fast3d_patch("    if (use_alpha != mRenderingState.alpha_blend) {\n        Flush();"
    "    if (use_alpha != mRenderingState.alpha_blend) {\n        N64c::g_flush_cause = N64c::FlushAlpha;\n        Flush();")
fast3d_patch("    if (depth_test_and_mask != mRenderingState.depth_test_and_mask) {\n        Flush();"
    "    if (depth_test_and_mask != mRenderingState.depth_test_and_mask) {\n        N64c::g_flush_cause = N64c::FlushDepth;\n        Flush();")
fast3d_patch("    if (zmode_decal != mRenderingState.decal_mode) {\n        Flush();"
    "    if (zmode_decal != mRenderingState.decal_mode) {\n        N64c::g_flush_cause = N64c::FlushDecal;\n        Flush();")
fast3d_patch("    Flush();\n    mPrevCombiner = mColorCombinerPool.insert("
    "    N64c::g_flush_cause = N64c::FlushCombiner;\n    Flush();\n    mPrevCombiner = mColorCombinerPool.insert(")
fast3d_patch("            Flush();\n            mRapi->SelectTextureFb(fbIt->second);\n"
    "            N64c::g_flush_cause = N64c::FlushFramebufferTexture;\n            Flush();\n            mRapi->SelectTextureFb(fbIt->second);\n")
fast3d_patch("    if (++mBufVboNumTris == MAX_TRI_BUFFER) {\n        // if (++mBufVbo_num_tris == 1) {\n        Flush();"
    "    if (++mBufVboNumTris == MAX_TRI_BUFFER) {\n        // if (++mBufVbo_num_tris == 1) {\n        N64c::g_flush_cause = N64c::FlushBufferFull;\n        Flush();")
# The caller says how the task draws in one DrawContext (f3d_draw_context.h), held for the length of the run.
fast3d_patch("void Interpreter::Run(Gfx* commands, const std::unordered_map<Mtx*, MtxF>& mtx_replacements) {\n"
        "void Interpreter::Run(Gfx* commands, const std::unordered_map<Mtx*, MtxF>& mtx_replacements,
                      N64c::DrawContext& draw) {
    struct DrawScope {
        Interpreter& interpreter;
        ~DrawScope() { interpreter.mN64cDraw = &interpreter.mN64cNoDraw; }
    } const draw_scope{*this};
    mN64cDraw = &draw;
    // Another user of the GL context may have bound other textures since the last run: select every slot again.
    for (uint32_t& selected : mN64cSelectedTexture)
        selected = UINT32_MAX;\n")
    fast3d_patch("void Interpreter::GfxDrawRectangle(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry) {\n"
        "void Interpreter::GfxDrawRectangle(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry) {
    // The Controller Pak page on a wide window: the page places each rectangle by the part the game tagged it with
    // (f3d_pak_wide.h), with copies of a scanline strip that fill the rows beyond it.
    static thread_local bool pak_placing = false;
    const float pak_extend = mN64cDraw->pak_wide ? N64c::PakExtend(N64C_WIDE_K) : 0.0f;
    const float pak_bias = N64c::g_pak_biased ? N64C_PAK_SLIDE_BIAS : 0.0f;
    if (!pak_placing && N64c::g_pak_part != N64C_PAK_NONE &&
        ((mN64cDraw->pak_wide && pak_extend > 0.0f) || pak_bias != 0.0f)) {
        const N64c::PakBox before{ulx / 4.0f - pak_bias, uly / 4.0f, lrx / 4.0f - pak_bias, lry / 4.0f};
        const N64c::PakPlace place = N64c::PakPlaceRect(before, N64c::g_pak_part, pak_extend);
        if (pak_bias != 0.0f || place.Moved(before)) {
            pak_placing = true;
            N64c::g_pak_draw = true;
            const int32_t step = lry - uly;
            const int32_t px0 = (int32_t)std::lround(place.box.x0 * 4.0f), px1 = (int32_t)std::lround(place.box.x1 * 4.0f);
            const int32_t py0 = (int32_t)std::lround(place.box.y0 * 4.0f), py1 = (int32_t)std::lround(place.box.y1 * 4.0f);
            LoadedVertex* corner = &mRsp->loaded_vertices[MAX_VERTICES];
            if (place.pieces && corner[0].u == corner[1].u && corner[2].u == corner[3].u && before.Width() > 0.0f) {
                // Each piece shows its part of the source's texture across its own width.
                const float u0 = corner[0].u, u1 = corner[2].u;
                for (int i = 0; i < place.pieces; ++i) {
                    const N64c::PakPiece& p = place.piece[i];
                    const float a = u0 + (u1 - u0) * (p.src0 - before.x0) / before.Width();
                    const float b = u0 + (u1 - u0) * (p.src1 - before.x0) / before.Width();
                    corner[0].u = corner[1].u = a;
                    corner[2].u = corner[3].u = b;
                    GfxDrawRectangle((int32_t)std::lround(p.dst0 * 4.0f), py0, (int32_t)std::lround(p.dst1 * 4.0f), py1);
                }
                corner[0].u = corner[1].u = u0;
                corner[2].u = corner[3].u = u1;
                N64c::g_pak_draw = false;
                pak_placing = false;
                return;
            }
            GfxDrawRectangle(px0, py0, px1, py1);
            for (int i = 1; i <= place.copies_up; ++i)
                GfxDrawRectangle(px0, py0 - i * step, px1, py1 - i * step);
            for (int i = 1; i <= place.copies_down; ++i)
                GfxDrawRectangle(px0, py0 + i * step, px1, py1 + i * step);
            N64c::g_pak_draw = false;
            pak_placing = false;
            return;
        }
    }
")
# gSPTexture's level field (the mip levels below the base) is what tells a load holding a pyramid from one that does
# not (CropTexture). Fast3D reads it and drops it.
fast3d_patch("    mRsp->texture_scaling_factor.t = tc;\n"
    "    mRsp->texture_scaling_factor.t = tc;\n    mRdp->n64c_mip_levels = level;\n")
fast3d_patch("    AdjustVIewportOrScissor(&mRdp->viewport);\n"
    "    AdjustVIewportOrScissor(&mRdp->viewport);\n    N64c::WideViewport(mRdp->viewport, N64C_WIDE_TARGET_W, N64C_WIDE_K);\n    N64c::WideViewportY(mRdp->viewport, N64C_WIDE_TARGET_H, N64C_WIDE_KY);\n")
fast3d_patch("    AdjustVIewportOrScissor(&mRdp->scissor);\n"
    "    AdjustVIewportOrScissor(&mRdp->scissor);\n    N64c::WideScissor(mRdp->scissor, N64C_WIDE_TARGET_W, N64C_WIDE_K);\n    N64c::WideScissorY(mRdp->scissor, N64C_WIDE_TARGET_H, N64C_WIDE_KY);\n    mRdp->n64c_scissor[0] = (int32_t)ulx;\n    mRdp->n64c_scissor[1] = (int32_t)uly;\n    mRdp->n64c_scissor[2] = (int32_t)lrx;\n    mRdp->n64c_scissor[3] = (int32_t)lry;\n")
# A split screen panel's draws go through the frame viewport moved by the panel shift (N64c::WidePanelViewport).
fast3d_patch("        if (memcmp(&mRdp->viewport, &mRenderingState.viewport, sizeof(mRdp->viewport)) != 0) {
            Flush();
            mRapi->SetViewport(mRdp->viewport.x, mRdp->viewport.y, mRdp->viewport.width, mRdp->viewport.height);
            mRenderingState.viewport = mRdp->viewport;
        }"
    "        const XYWidthHeight n64c_viewport = N64c::WidePanelViewport(mRdp->viewport, N64C_WIDE_PANEL_PLACE);
        if (memcmp(&n64c_viewport, &mRenderingState.viewport, sizeof(n64c_viewport)) != 0) {
            N64c::g_flush_cause = N64c::FlushViewport;
            Flush();
            mRapi->SetViewport(n64c_viewport.x, n64c_viewport.y, n64c_viewport.width, n64c_viewport.height);
            mRenderingState.viewport = n64c_viewport;
        }")
fast3d_patch("        if (memcmp(&mRdp->scissor, &mRenderingState.scissor, sizeof(mRdp->scissor)) != 0) {
            Flush();
            mRapi->SetScissor(mRdp->scissor.x, mRdp->scissor.y, mRdp->scissor.width, mRdp->scissor.height);
            mRenderingState.scissor = mRdp->scissor;
        }
        mRdp->viewport_or_scissor_changed = false;
    }
" "        mRdp->viewport_or_scissor_changed = false;
    }
    const bool screen_layer = is_rect || N64c::WideScreenLayer(v1->orthographic, v2->orthographic, v3->orthographic);
    float hud_shift = 0.0f;
    using HudVertex = std::remove_cv_t<std::remove_reference_t<decltype(*v1)>>;
    HudVertex hud_vertices[3];
    // Inside a split screen panel the viewport carries the panel shift; a HUD element and a view border on the panel's
    // side move on by the panel pillar. A HUD element declared inside a panel moves only while a panel is open.
    const N64c::Native::PlaceContext n64c_place = N64C_PLACE_CONTEXT;
    const N64c::WidePanelPlace n64c_panel = N64C_WIDE_PANEL_PLACE;
    const N64c::Native::HudPlace n64c_hud = N64c::Native::PlaceHud(n64c_place, screen_layer, is_rect, n64c_wide_fill);
    const unsigned n64c_panel_side = n64c_hud.panel_side;
    if (n64c_hud.shift != 0.0f && mRdp->viewport.width != 0) {
        hud_shift = n64c_hud.shift;
        const float clip_dx = 2.0f * hud_shift / mRdp->viewport.width;
        for (size_t i = 0; i < 3; ++i) {
            hud_vertices[i] = *v_arr[i];
            hud_vertices[i].x += clip_dx;
            v_arr[i] = &hud_vertices[i];
        }
    }
    // A full-screen 2D screen-layer quad (pause dim backdrop) covers the whole target edge to edge without zoom.
    const bool full_wide_tri = N64c::g_wide_full_rect && screen_layer && !is_rect;
    HudVertex full_wide_vertices[3];
    if (full_wide_tri) {
        for (size_t i = 0; i < 3; ++i) {
            full_wide_vertices[i] = *v_arr[i];
            N64c::WideFullScreenVertex(full_wide_vertices[i].x, full_wide_vertices[i].y);
            v_arr[i] = &full_wide_vertices[i];
        }
    }
    // A menu zoom (the pause root) scales the 2D draws of its section about the target centre.
    const bool menu_zoom = N64c::g_menu_zoom != 1.0f && screen_layer && !full_wide_tri;
    HudVertex zoom_vertices[3];
    if (menu_zoom) {
        for (size_t i = 0; i < 3; ++i) {
            zoom_vertices[i] = *v_arr[i];
            zoom_vertices[i].x *= N64c::g_menu_zoom;
            zoom_vertices[i].y *= N64c::g_menu_zoom;
            v_arr[i] = &zoom_vertices[i];
        }
    }
    // A triangle of a Controller Pak page part takes the part's place (f3d_pak_wide.h PakPlacePoint), the same as a
    // rectangle of that part: the gradient panel runs out to every screen edge, a quarter's boxes move with its words.
    bool pak_placed = false;
    HudVertex pak_vertices[3];
    const float pak_tri_extend = mN64cDraw->pak_wide ? N64c::PakExtend(N64C_WIDE_K) : 0.0f;
    const float pak_tri_bias = N64c::g_pak_biased ? N64C_PAK_SLIDE_BIAS : 0.0f;
    if (screen_layer && !is_rect && N64c::g_pak_part != N64C_PAK_NONE &&
        ((mN64cDraw->pak_wide && pak_tri_extend > 0.0f) || pak_tri_bias != 0.0f)) {
        const float nw = 2.0f * HALF_SCREEN_WIDTH(mActiveFrameBuffer), nh = 2.0f * HALF_SCREEN_HEIGHT(mActiveFrameBuffer);
        const float kk = N64C_WIDE_K;
        float px[3], py[3];
        for (int i = 0; i < 3; ++i) {
            px[i] = (v_arr[i]->x * kk + 1.0f) * nw * 0.5f - pak_tri_bias;
            py[i] = (1.0f - v_arr[i]->y) * nh * 0.5f;
            if (N64c::PakPlacePoint(px[i], py[i], N64c::g_pak_part, pak_tri_extend) || pak_tri_bias != 0.0f) {
                pak_placed = true;
            }
        }
        if (pak_placed) {
            for (int i = 0; i < 3; ++i) {
                pak_vertices[i] = *v_arr[i];
                pak_vertices[i].x = (2.0f * px[i] / nw - 1.0f) / kk;
                pak_vertices[i].y = 1.0f - 2.0f * py[i] / nh;
                v_arr[i] = &pak_vertices[i];
            }
        }
    }
    // Tagged menu font rectangles snap their final clip edges onto exact integer viewport pixels so
    // nearest-neighbor CI4 glyph texels stay crisp across every aspect ratio and pause zoom.
    HudVertex font_vertices[3];
    if (N64c::MenuFontUsesPoint(N64c::g_menu_font, is_rect)) {
        for (size_t i = 0; i < 3; ++i) {
            font_vertices[i] = *v_arr[i];
            font_vertices[i].x = N64c::SnapNdcToPixel(font_vertices[i].x, mRdp->viewport.width);
            font_vertices[i].y = N64c::SnapNdcToPixel(font_vertices[i].y, mRdp->viewport.height);
            v_arr[i] = &font_vertices[i];
        }
    }
    {
        const unsigned wide = is_rect ? n64c_wide_fill : screen_layer ? N64c::WideNone : N64c::WideWhole;
        // The scissor the placement gives the draw (native_place.h). The zoom is taken below, after the notes that read it.
        XYWidthHeight scissor = N64c::Native::PlaceScissor(n64c_place, mRdp->scissor, N64C_PLACE_SCISSOR, wide,
                                                           N64c::Native::HudPlace{hud_shift, n64c_panel_side}, 0.0f);
        if (wide == N64c::WideWhole) {
            N64c::NotePanelDraw(mN64cDraw->panel_3d, mRdp->scissor, scissor, N64C_RDP_SCISSOR);
            if (N64c::WholeViewDraw(mRdp->scissor, scissor, N64C_RDP_SCISSOR))
                mN64cDraw->whole_view_3d = true;
        }
        if (menu_zoom)
            N64c::MenuZoomScissor(scissor, N64c::g_menu_zoom, N64C_WIDE_TARGET_W,
                                  2.0f * HALF_SCREEN_HEIGHT(mActiveFrameBuffer) * RATIO_Y(mActiveFrameBuffer, mCurDimensions));
        // A draw the Controller Pak page placed shifts sub-frame clips with its part and opens full-edge clips.
        if ((pak_placed || N64c::g_pak_draw) && mN64cDraw->pak_wide) {
            const float pak_target_h =
                mFbActive ? (float)mActiveFrameBuffer->second.applied_height : (float)mCurDimensions.height;
            N64c::PakScissor(scissor, N64c::g_pak_part, N64c::PakExtend(N64C_WIDE_K), N64C_WIDE_K,
                             N64C_WIDE_TARGET_W, pak_target_h, N64C_RDP_SCISSOR, mRapi->GetClipParameters().invertY);
        }
        if (full_wide_tri) {
            scissor.x = 0;
            scissor.y = 0;
            scissor.width = (uint32_t)N64C_WIDE_TARGET_W;
            scissor.height = (uint32_t)(mFbActive ? mActiveFrameBuffer->second.applied_height : mCurDimensions.height);
        }
        // A full-screen fill, a menu page and the Controller Pak page reach the bottom row the cartridge's scissor leaves out.
        if (n64c_wide_bottom || mN64cDraw->wide_menu_bottom || pak_placed || N64c::g_pak_draw)
            N64c::WideBottomRow(scissor, N64C_RDP_SCISSOR, mRapi->GetClipParameters().invertY,
                                 mFbActive ? (float)mActiveFrameBuffer->second.applied_height : (float)mCurDimensions.height,
                                 n64c_wide_bottom ? 1.0f : N64C_WIDE_KY);
        if (memcmp(&scissor, &mRenderingState.scissor, sizeof(scissor)) != 0) {
            N64c::g_flush_cause = N64c::FlushScissor;
            Flush();
            mRapi->SetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
            mRenderingState.scissor = scissor;
        }
    }
")
fast3d_patch("        bool isFullScreen = (ulx <= 0 && uly <= 0 && lrx >= (int32_t)(mNativeDimensions.width - 1) * 4 &&
                             lry >= (int32_t)(mNativeDimensions.height - 1) * 4);
        if (isFullScreen) {
            return;
        }"
    "        bool isFullScreen = (ulx <= 0 && uly <= 0 && lrx >= (int32_t)(mNativeDimensions.width - 1) * 4 &&
                             lry >= (int32_t)(mNativeDimensions.height - 1) * 4);
        if (isFullScreen) {
            N64c::g_flush_cause = N64c::FlushFill;
            Flush();
            mRapi->ClearFramebuffer(false, true);
            return;
        }")
fast3d_patch("        AdjustVIewportOrScissor(&area);\n\n        mRapi->ClearDepthRegion"
    "        AdjustVIewportOrScissor(&area);
        N64c::WideScissor(area, N64C_WIDE_TARGET_W, N64C_WIDE_K);
        N64c::WideScissorY(area, N64C_WIDE_TARGET_H, N64C_WIDE_KY);
        const auto n64c_depth_native = N64C_NATIVE_SCISSOR(ulx, uly, lrx, lry);
        area = N64c::WideDrawScissor(area, N64c::WideWhole, N64C_WIDE_TARGET_W, n64c_depth_native);
        area = N64c::WideDrawScissorY(area, N64c::WideWhole, N64C_WIDE_TARGET_H, n64c_depth_native, N64C_WIDE_KY);
        // A split screen panel's depth clear covers the whole panel, as its 3D does.
        if (const auto n64c_place = N64C_WIDE_PANEL_PLACE; n64c_place.spread)
            area = N64c::WidePanelScissor(area, n64c_place, n64c_depth_native, N64c::g_wide_panel, N64c::WideWhole);
\n\n        mRapi->ClearDepthRegion")
fast3d_patch("        gfx->SetFrameBuffer((int32_t)cmd->words.w1, 1.0f);\n"
    "        const bool n64c_inherited = C0(0, 1) != 0;
        const bool n64c_same_fb = gfx->mFbActive && gfx->mActiveFrameBuffer != gfx->mFrameBuffers.end() &&
                                  gfx->mActiveFrameBuffer->first == (int32_t)cmd->words.w1;
        if (n64c_inherited || n64c_same_fb)
            gfx->mRapi->StartDrawToFramebuffer((int32_t)cmd->words.w1, 1.0f);
        else
            gfx->SetFrameBuffer((int32_t)cmd->words.w1, 1.0f);\n")
fast3d_patch("        gfx->mActiveFrameBuffer = gfx->mFrameBuffers.find((int32_t)cmd->words.w1);\n        gfx->mFbActive = true;\n"
    "        gfx->mActiveFrameBuffer = gfx->mFrameBuffers.find((int32_t)cmd->words.w1);
        gfx->mFbActive = true;
        if (!n64c_inherited && N64c::g_wide_surface_begun && gfx->mActiveFrameBuffer != gfx->mFrameBuffers.end())
            N64c::g_wide_surface_begun((int)cmd->words.w1, gfx->mActiveFrameBuffer->second.applied_width,
                                       gfx->mActiveFrameBuffer->second.applied_height,
                                       gfx->AdjYForAspectRatio(1.0f) / gfx->AdjXForAspectRatio(1.0f));\n")
fast3d_patch("    if (ulx == 0 && uly == 0) {
        bool isFullScreen = (lrx == ((int32_t)(mNativeDimensions.width - 1) * 4) &&
                             lry == ((int32_t)(mNativeDimensions.height - 1) * 4));
        if (isFullScreen) {
            ulx = -1024;
            uly = -1024;
            lrx = 2048;
            lry = 2048;
        }
    }
" "    // Where the fill lands on a widescreen target is the placement the native draw takes too (native_place.h).
    const N64c::Native::FillPlace n64c_fill_place = N64c::Native::PlaceFill(ulx, uly, lrx, lry, N64C_PLACE_CONTEXT);
    const bool n64c_full_fill = n64c_fill_place.bottom;
    n64c_wide_bottom = n64c_full_fill;
    const unsigned wide_fill = n64c_fill_place.flags();
")
fast3d_patch("    GfxDrawRectangle(ulx, uly, lrx, lry);
    mRdp->combine_mode = saved_combine_mode;
}

void Interpreter::GfxDpSetZImage" "    n64c_wide_fill = wide_fill;
    GfxDrawRectangle(ulx, uly, lrx, lry);
    n64c_wide_fill = N64c::WideNone;
    n64c_wide_bottom = false;
    if (n64c_full_fill && mFbActive && mActiveFrameBuffer->first == mN64cDraw->cover_fb) {
        const auto n64c_fill_scissor = N64C_RDP_SCISSOR;
        if (n64c_fill_scissor.Sides() == N64c::WideBoth && n64c_fill_scissor.ReachesVertical()) {
            N64c::ApplyRdpFullFillFade(
                mN64cDraw->cover_fade, mode, saved_combine_mode, mRdp->other_mode_l,
                {mRdp->prim_color.r, mRdp->prim_color.g, mRdp->prim_color.b, mRdp->prim_color.a},
                {mRdp->env_color.r, mRdp->env_color.g, mRdp->env_color.b, mRdp->env_color.a},
                {mRdp->fill_color.r, mRdp->fill_color.g, mRdp->fill_color.b, mRdp->fill_color.a});
        }
    }
    mRdp->combine_mode = saved_combine_mode;
}

// Where a native 2D rectangle of the list lands: the placement the interpreter gives its own fill (native_place.h),
// from the state the list has left in it. rect is left, top, right, bottom in pixels of the target surface from its
// top left. scissor is x, y, width, height in the same pixels from the top left. False when the draw is not one the
// placement covers (a Controller Pak part, a full screen quad, a viewport that is not the whole surface).
bool Interpreter::N64cPlaceNative2D(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, float rect[4], int32_t scissor[4]) {
    if (!mFbActive || mActiveFrameBuffer == mFrameBuffers.end() || N64c::g_pak_part != N64C_PAK_NONE ||
        N64c::g_pak_biased || N64c::g_wide_full_rect)
        return false;
    N64c::Native::PlaceContext ctx = N64C_PLACE_CONTEXT;
    // A rectangle is drawn under a viewport over the whole surface, whatever the list set last, moved by its panel.
    XYWidthHeight whole_viewport = mRdp->viewport;
    whole_viewport.x = 0;
    whole_viewport.y = 0;
    whole_viewport.width = (uint32_t)ctx.target_w;
    whole_viewport.height = (uint32_t)ctx.target_h;
    const XYWidthHeight panel_viewport = N64c::Native::WidePanelViewport(whole_viewport, ctx.panel);
    const N64c::Native::FillPlace fill = N64c::Native::PlaceFill(ulx, uly, lrx, lry, ctx);
    const N64c::Native::HudPlace hud = N64c::Native::PlaceHud(ctx, true, true, fill.flags());
    const float zoom_target_h = 2.0f * HALF_SCREEN_HEIGHT(mActiveFrameBuffer) * RATIO_Y(mActiveFrameBuffer, mCurDimensions);
    XYWidthHeight area = N64c::Native::PlaceScissor(ctx, mRdp->scissor, N64C_PLACE_SCISSOR, fill.flags(), hud, 0.0f);
    if (N64c::g_menu_zoom != 1.0f)
        N64c::MenuZoomScissor(area, N64c::g_menu_zoom, N64C_WIDE_TARGET_W, zoom_target_h);
    const float applied_h = (float)mActiveFrameBuffer->second.applied_height;
    if (fill.bottom || mN64cDraw->wide_menu_bottom)
        N64c::WideBottomRow(area, N64C_RDP_SCISSOR, ctx.invert_y, applied_h, fill.bottom ? 1.0f : N64C_WIDE_KY);
    ctx.menu_zoom = N64c::g_menu_zoom;
    // The edges in the interpreter's own float order, so an edge on a pixel centre falls where the guest's does.
    const N64c::Native::PlacedRect placed = N64c::Native::PlaceRectExact(
        ulx, uly, lrx, lry, ctx, hud.shift, (float)(panel_viewport.x - whole_viewport.x),
        [&](float v) { return AdjXForAspectRatio(v); }, [&](float v) { return AdjYForAspectRatio(v); });
    rect[0] = placed.x0;
    rect[1] = placed.y0;
    rect[2] = placed.x1;
    rect[3] = placed.y1;
    scissor[0] = (int32_t)area.x;
    scissor[1] = ctx.invert_y ? (int32_t)area.y : (int32_t)(ctx.target_h - (float)area.y - (float)area.height);
    scissor[2] = (int32_t)area.width;
    scissor[3] = (int32_t)area.height;
    return true;
}

void Interpreter::GfxDpSetZImage")
function(fast3d_header_read out relative)
    set(source "${lus_SOURCE_DIR}/include/${relative}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" header)
    set(${out} "${header}" PARENT_SCOPE)
endfunction()

function(fast3d_header_patch variable anchor replacement)
    string(FIND "${${variable}}" "${anchor}" first)
    string(FIND "${${variable}}" "${anchor}" last REVERSE)
    if(first LESS 0 OR NOT first EQUAL last)
        message(FATAL_ERROR "Fast3D header contract changed at ${anchor}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" header "${${variable}}")
    set(${variable} "${header}" PARENT_SCOPE)
endfunction()

set(fast3d_headers "${CMAKE_CURRENT_BINARY_DIR}/fast3d-headers")
fast3d_header_read(fast_interpreter_header fast/interpreter.h)
fast3d_header_patch(fast_interpreter_header "#include \"backends/gfx_rendering_api.h\""
    "#include \"fast/backends/gfx_rendering_api.h\"")
fast3d_header_read(fast_opengl_header fast/backends/gfx_opengl.h)
fast3d_header_patch(fast_opengl_header "#include \"gfx_rendering_api.h\"\n#include \"../interpreter.h\""
    "#include \"fast/backends/gfx_rendering_api.h\"\n#include \"fast/interpreter.h\"")
fast3d_header_patch(fast_opengl_header "    GLuint openglProgramId;" "    GLuint openglProgramId = 0;")
fast3d_header_patch(fast_opengl_header "    uint8_t mCurrentTile;" "    uint8_t mCurrentTile = 0;")
fast3d_header_patch(fast_opengl_header "    ShaderProgram* mCurrentShaderProgram;"
    "    ShaderProgram* mCurrentShaderProgram = nullptr;")
fast3d_header_patch(fast_opengl_header "    GLuint mOpenglVao;" "    GLuint mOpenglVao = 0;")
fast3d_header_read(fast_window_header fast/Fast3dWindow.h)
fast3d_header_patch(fast_window_header "#include \"interpreter.h\"" "#include \"fast/interpreter.h\"")
fast3d_header_patch(fast_window_header "#include \"FastMouseStateManager.h\""
    "#include \"fast/FastMouseStateManager.h\"")
fast3d_header_patch(fast_interpreter_header
    "    float AdjXForAspectRatio(float x) const;"
    "    float AdjXForAspectRatio(float x) const;\n    float AdjYForAspectRatio(float y) const;\n    bool N64cPlaceNative2D(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, float rect[4], int32_t scissor[4]);")
# The cartridge's own scissor (ulx, uly, lrx, lry as gDPSetScissor gave them), beside Fast3D's scaled and truncated one.
fast3d_header_patch(fast_interpreter_header
    "    struct XYWidthHeight viewport, scissor;\n    bool viewport_or_scissor_changed;"
    "    struct XYWidthHeight viewport, scissor;\n    int32_t n64c_scissor[4] = {};\n    uint8_t n64c_mip_levels = 0;\n    bool viewport_or_scissor_changed;")
# Whether the projection in force when a vertex was loaded leaves w alone (an orthographic projection: the game's 2D).
fast3d_header_patch(fast_interpreter_header
    "struct LoadedVertex {\n    float x, y, z, w;"
    "struct LoadedVertex {\n    float x, y, z, w;\n    bool orthographic;")
include("${CMAKE_CURRENT_LIST_DIR}/fast3d_tmem.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/fast3d_native_raster.cmake")
fast3d_header_patch(fast_interpreter_header "    uint8_t* mTexUploadBuffer = nullptr;"
    "    N64c::TexUploadBuffer mTexUploadBuffer;")
# The run's draw context (f3d_draw_context.h): Run takes it, and the draws it makes read it from the interpreter.
fast3d_header_patch(fast_interpreter_header "#include \"fast/lus_gbi.h\""
        "#include \"fast/lus_gbi.h\"\n#include \"${fast3d_dir}/f3d_draw_context.h\"\n#include \"${fast3d_dir}/f3d_upload_buffer.h\"")
    fast3d_header_patch(fast_interpreter_header
        "    void Run(Gfx* commands, const std::unordered_map<Mtx*, MtxF>& mtx_replacements);"
        "    void Run(Gfx* commands, const std::unordered_map<Mtx*, MtxF>& mtx_replacements, N64c::DrawContext& draw);")
    fast3d_header_patch(fast_interpreter_header
        "    const std::unordered_map<Mtx*, MtxF>* mCurMtxReplacements;"
        "    const std::unordered_map<Mtx*, MtxF>* mCurMtxReplacements;\n    N64c::DrawContext mN64cNoDraw;\n    N64c::DrawContext* mN64cDraw = &mN64cNoDraw;
    // The GL texture each slot has selected, UINT32_MAX when unknown (a framebuffer texture or a new run).
    uint32_t mN64cSelectedTexture[SHADER_MAX_TEXTURES] = {};
    // RDP state snapshot at kRockSkipBegin so a cover cache miss replays the rock with its original TLUT and tiles.
    RDP mN64cRockSavedRdp{};")
    # The final VI copy says whether it interpolates: a parameter of the copy, not a flag set around it.
    fast3d_header_read(fast_api_header fast/backends/gfx_rendering_api.h)
    fast3d_header_patch(fast_api_header
        "    virtual void CopyFramebuffer(int fbDstId, int fbSrcId, int srcX0, int srcY0, int srcX1, int srcY1, int dstX0,\n                                 int dstY0, int dstX1, int dstY1) = 0;"
        "    virtual void CopyFramebuffer(int fbDstId, int fbSrcId, int srcX0, int srcY0, int srcX1, int srcY1, int dstX0,\n                                 int dstY0, int dstX1, int dstY1, bool filtered = false) = 0;")
    fast3d_header_patch(fast_opengl_header
        "    void CopyFramebuffer(int fbDstId, int fbSrcId, int srcX0, int srcY0, int srcX1, int srcY1, int dstX0, int dstY0,\n                         int dstX1, int dstY1) override;"
        "    void CopyFramebuffer(int fbDstId, int fbSrcId, int srcX0, int srcY0, int srcX1, int srcY1, int dstX0, int dstY0,\n                         int dstX1, int dstY1, bool filtered = false) override;")
    # Single sampled and multisampled colour images keep texture attachments the world seal reads in place
    # (f3d_world_target.h). Multisampled images use GL_TEXTURE_2D_MULTISAMPLE when GL 3.2 or GLES 3.1 supports it,
    # falling back cleanly to multisampled renderbuffers otherwise.
    fast3d_header_patch(fast_opengl_header
        "namespace Fast {"
        "#include \"${fast3d_dir}/f3d_msaa_gl.h\"\nnamespace Fast {")
    fast3d_header_patch(fast_api_header
        "    virtual void* GetFramebufferTextureId(int fbId) = 0;"
        "    virtual void* GetFramebufferTextureId(int fbId) = 0;\n    virtual void* GetFramebufferDepthTextureId(int fbId) = 0;")
    fast3d_header_patch(fast_opengl_header
        "    void* GetFramebufferTextureId(int fbId) override;"
        "    void* GetFramebufferTextureId(int fbId) override;\n    void* GetFramebufferDepthTextureId(int fbId) override;")
    fast3d_header_patch(fast_opengl_header
        "    GLuint fbo, clrbuf, clrbufMsaa, rbo;"
        "    GLuint fbo, clrbuf, clrbufMsaa, rbo;\n    GLuint depth_texture = 0; // single sampled or multisampled depth texture, 0 when rbo is active\n    GLuint color_msaa_texture = 0; // multisampled colour texture, 0 when clrbufMsaa rbo is active\n    bool msaa_textures = false;\n    bool shared_depth = false;")
    # The pinned header is third party code and warns under -Wextra; it was an -isystem header before it was copied here.
    file(CONFIGURE OUTPUT "${fast3d_headers}/fast/backends/gfx_rendering_api.h"
        CONTENT "#pragma GCC system_header\n${fast_api_header}" @ONLY)
    fast3d_header_patch(fast_interpreter_header
        "    struct RGBA color;\n    uint8_t clip_rej;"
        "    struct RGBA color;\n    uint8_t clip_rej;\n    float wx, wy, wz, nx, ny, nz;\n    uint8_t has_normal;")
    fast3d_header_patch(fast_opengl_header
        "    GLint texture_filtering_location;\n};"
        "    GLint texture_filtering_location;\n    struct Variant {\n        GLuint openglProgramId = 0;\n        GLint attribLocations[16] = {};\n        uint8_t attribSizes[16] = {};\n        uint8_t numAttribs = 0;\n        GLint frameCountLocation = -1;\n        GLint noiseScaleLocation = -1;\n        GLint prim_depth_location = -1;\n        GLint texture_width_location = -1;\n        GLint texture_height_location = -1;\n        GLint texture_filtering_location = -1;\n        GLint dyn_enabled_loc = -1;\n        GLint dyn_light_count_loc = -1;\n        GLint dyn_light_pos_rad_loc = -1;\n        GLint dyn_light_col_int_loc = -1;\n        GLint dyn_light_params_loc = -1;\n        GLint dyn_caster_count_loc = -1;\n        GLint dyn_casters_loc = -1;\n        GLint dyn_camera_pos_loc = -1;\n        GLint dyn_weapon_pass_loc = -1;\n        GLint u2d_uv_clamp_loc = -1;\n        GLint u2d_shadow_strength_loc = -1;\n        GLint u2d_shadow_offset_loc = -1;\n        uint64_t cached_dyn_serial = 0;\n        int cached_dyn_enabled = -1;\n        int cached_dyn_weapon = -1;\n        int cached_frame_count = -1;\n        float cached_noise_scale = -1.0f;\n        float cached_prim_depth = -1e30f;\n        GLint cached_tex_filter[2] = {-1, -1};\n        GLint cached_tex_width[2] = {-1, -1};\n        GLint cached_tex_height[2] = {-1, -1};\n        float cached_2d_uv_clamp[8] = {-2.f, -2.f, -2.f, -2.f, -2.f, -2.f, -2.f, -2.f};\n        float cached_2d_shadow_strength = -1.0f;\n        float cached_2d_shadow_offset[2] = {-1e30f, -1e30f};\n    };\n    CCFeatures cc_features = {};\n    Variant variants[5] = {};\n    int active_variant = -1;\n};")
    fast3d_header_patch(fast_opengl_header
        "    std::string BuildFsShader(const CCFeatures& cc_features);"
        "    std::string BuildFsShader(const CCFeatures& cc_features, bool with_dyn, bool with_3pt, bool with_2d);\n    int CurrentVariantIndex() const;\n    void CompileShaderVariant(ShaderProgram* prg, int idx);\n    void ActivateShaderVariant(ShaderProgram* prg, int idx);")
    fast3d_header_patch(fast_opengl_header
        "struct TextureInfo {\n    uint16_t width;\n    uint16_t height;\n    uint16_t filtering;\n};"
        "struct TextureInfo {\n    uint16_t width;\n    uint16_t height;\n    uint16_t filtering;\n    GLint cached_filter = -1;\n    GLint cached_wrap_s = -1;\n    GLint cached_wrap_t = -1;\n};")
    fast3d_header_patch(fast_opengl_header
        "    GLuint mOpenglVbo = 0;"
        "    GLuint mOpenglVbo = 0;\n    N64c::F3dMsaaGl mMsaaGl;\n    struct SharedDepthTex { uint32_t width; uint32_t height; GLuint texture; };\n    std::vector<SharedDepthTex> mSharedDepthTextures;\n    size_t mVboCapacity = 0;\n    size_t mVboOffset = 0;\n    GLint mTrackedViewport[4] = {0, 0, 0, 0};\n    GLint mTrackedScissor[4] = {0, 0, 0, 0};")
    fast3d_header_patch(fast_opengl_header
        "    ImTextureID GetTextureById(int id) override;"
        "    ImTextureID GetTextureById(int id) override;\n    struct TrackedGlState {\n        GLuint draw_fbo;\n        GLuint program;\n        GLuint vao;\n        GLuint tex0;\n        GLuint tex1;\n        GLenum active_unit;\n        GLint viewport[4];\n        GLint scissor[4];\n        bool blend;\n        bool depth;\n        bool scissor_enabled;\n        int samples;\n    };\n    TrackedGlState GetTrackedGlState() const;\n    bool SwapFramebufferColorTexture(GLuint fbo, GLuint old_tex, GLuint new_tex, int samples);")
file(CONFIGURE OUTPUT "${fast3d_headers}/fast/interpreter.h" CONTENT "${fast_interpreter_header}" @ONLY)
file(CONFIGURE OUTPUT "${fast3d_headers}/fast/backends/gfx_opengl.h" CONTENT "${fast_opengl_header}" @ONLY)
file(CONFIGURE OUTPUT "${fast3d_headers}/fast/Fast3dWindow.h" CONTENT "${fast_window_header}" @ONLY)
# The target the bound framebuffer is stretched to, how much wider than 4:3 it is (1 when Fast3D keeps the native
# aspect), one native pixel in the frame, the target edges the fill being drawn reaches (set only around its
# rectangle, WideFill), and the shim's hook for a game surface bound again (its pillars).
set(fast3d_wide_prelude "#include \"${fast3d_dir}/f3d_widescreen.h\"
#include \"${fast3d_dir}/../render/native_place.h\"
#include <type_traits>
#define N64C_WIDE_TARGET_W (2.0f * HALF_SCREEN_WIDTH(mActiveFrameBuffer) * RATIO_X(mActiveFrameBuffer, mCurDimensions))
#define N64C_WIDE_TARGET_H (2.0f * HALF_SCREEN_HEIGHT(mActiveFrameBuffer) * RATIO_Y(mActiveFrameBuffer, mCurDimensions))
#define N64C_WIDE_K (1.0f / AdjXForAspectRatio(1.0f))
#define N64C_WIDE_KY (1.0f / AdjYForAspectRatio(1.0f))
#define N64C_NATIVE_SCISSOR(ulx, uly, lrx, lry) \\
    N64c::NativeScissor{(int32_t)(ulx), (int32_t)(uly), (int32_t)(lrx), (int32_t)(lry), \\
                        (uint32_t)(2 * HALF_SCREEN_WIDTH(mActiveFrameBuffer)), \\
                        (uint32_t)(2 * HALF_SCREEN_HEIGHT(mActiveFrameBuffer))}
#define N64C_RDP_SCISSOR \\
    N64C_NATIVE_SCISSOR(mRdp->n64c_scissor[0], mRdp->n64c_scissor[1], mRdp->n64c_scissor[2], mRdp->n64c_scissor[3])
// The same scissor as the clean placement of render/native_place.h takes it (N64c::Native), for the placement calls.
#define N64C_PLACE_SCISSOR \\
    N64c::Native::NativeScissor{(int32_t)(mRdp->n64c_scissor[0]), (int32_t)(mRdp->n64c_scissor[1]), \\
                                (int32_t)(mRdp->n64c_scissor[2]), (int32_t)(mRdp->n64c_scissor[3]), \\
                                (uint32_t)(2 * HALF_SCREEN_WIDTH(mActiveFrameBuffer)), \\
                                (uint32_t)(2 * HALF_SCREEN_HEIGHT(mActiveFrameBuffer))}
static unsigned n64c_wide_fill = N64c::WideNone;
static bool n64c_wide_bottom = false; // the fill being drawn spans the whole screen (WideFillReachesBottom)
#include \"${fast3d_dir}/f3d_pak_wide.h\"
thread_local unsigned N64c::g_wide_hud_anchor = N64c::WideNone;
thread_local unsigned N64c::g_wide_border = N64c::WideNone;
thread_local N64c::WidePanelTable N64c::g_wide_panels;
thread_local N64c::WidePanel N64c::g_wide_panel;
thread_local bool N64c::g_wide_hud_panel = false;
#define N64C_WIDE_PANEL_PLACE \\
    N64c::WidePanelPlaceOf(N64c::g_wide_panel, 2.0f * HALF_SCREEN_WIDTH(mActiveFrameBuffer), N64C_WIDE_TARGET_W, \\
                           N64C_WIDE_K)
// The facts the widescreen placement of a 2D draw reads (native_place.h), as this draw holds them. The menu zoom is not
// in them: the caller sets it where the draw takes it.
#define N64C_PLACE_CONTEXT \\
    ([&]() { \\
        N64c::Native::PlaceContext n64c_place_ctx; \\
        n64c_place_ctx.native_w = (uint32_t)(2 * HALF_SCREEN_WIDTH(mActiveFrameBuffer)); \\
        n64c_place_ctx.native_h = (uint32_t)(2 * HALF_SCREEN_HEIGHT(mActiveFrameBuffer)); \\
        n64c_place_ctx.target_w = N64C_WIDE_TARGET_W; \\
        n64c_place_ctx.target_h = N64C_WIDE_TARGET_H; \\
        n64c_place_ctx.k = N64C_WIDE_K; \\
        n64c_place_ctx.ky = N64C_WIDE_KY; \\
        n64c_place_ctx.wide_panel = N64c::Native::WidePanel{N64c::g_wide_panel.left, N64c::g_wide_panel.right, \\
                                                            N64c::g_wide_panel.active}; \\
        n64c_place_ctx.panel = N64c::Native::WidePanelPlaceOf(n64c_place_ctx.wide_panel, \\
                                                              2.0f * HALF_SCREEN_WIDTH(mActiveFrameBuffer), \\
                                                              N64C_WIDE_TARGET_W, N64C_WIDE_K); \\
        n64c_place_ctx.hud_anchor = N64c::g_wide_hud_anchor; \\
        n64c_place_ctx.border = N64c::g_wide_border; \\
        n64c_place_ctx.hud_panel = N64c::g_wide_hud_panel; \\
        n64c_place_ctx.menu_page = mN64cDraw->wide_menu_page; \\
        n64c_place_ctx.invert_y = mRapi->GetClipParameters().invertY; \\
        return n64c_place_ctx; \\
    }())
thread_local bool N64c::g_wide_full_rect = false;
thread_local bool N64c::g_pak_draw = false;
thread_local N64cPakPart N64c::g_pak_part = N64C_PAK_NONE;
thread_local bool N64c::g_pak_biased = false;
thread_local float N64c::g_menu_zoom = 1.0f;
thread_local void (*N64c::g_world_boundary)(bool) = nullptr;
thread_local bool N64c::g_menu_font = false;
void (*N64c::g_wide_surface_begun)(int, uint32_t, uint32_t, float) = nullptr;
// Where a native textured rectangle lands is placed at draw time from the facts above (native_ui_live.h).
#include \"${fast3d_dir}/../render/native_ui_live.h\"")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/interpreter.cpp.in"
    "#include \"${fast3d_dir}/f3d_address.h\"\n#include \"${fast3d_dir}/f3d_area.h\"\n#include \"${fast3d_dir}/f3d_surface.h\"\n#include \"${fast3d_dir}/f3d_tmem.h\"\n#include \"${fast3d_dir}/f3d_menu_font.h\"\n#include \"${fast3d_dir}/f3d_native_raster.h\"\n#include \"${fast3d_dir}/f3d_dynamic_lights.h\"\n#include \"${fast3d_dir}/f3d_2d_enhance.h\"\n${fast3d_wide_prelude}\n${fast3d_interpreter}")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/interpreter.cpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/interpreter.cpp" COPYONLY)
list(REMOVE_ITEM fast3d_sources "${lus_src}/fast/interpreter.cpp")
list(APPEND fast3d_sources "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/interpreter.cpp")
set(fast3d_opengl_source "${lus_src}/fast/backends/gfx_opengl.cpp")
# Lazily specialize shaders on (dynamic lighting active, 3-point filtering active) so 2D/HUD/menu
# and bilinear/nearest draws compile minimal shaders with zero extra varyings or 3-point branches.
file(READ "${fast3d_opengl_source}" fast3d_opengl)
    # Squared world distances and the noise hash overflow half precision on mobile GPUs.
    string(REPLACE "precision mediump float;" "precision highp float;" fast3d_opengl "${fast3d_opengl}")
    set(filter_define "{ \"o_three_point_filtering\", mCurrentFilterMode == FILTER_THREE_POINT }")
    set(fs_sig "std::string GfxRenderingAPIOGL::BuildFsShader(const CCFeatures& cc_features) {")
    set(vs_sig "static std::string BuildVsShader(const CCFeatures& cc_features) {")
    set(sampler_block [=[
    const GLint filter = linear_filter && mCurrentFilterMode == FILTER_LINEAR ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    textures[mCurrentTextureIds[tile]].filtering = !linear_filter ? FILTER_LINEAR : FILTER_THREE_POINT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, gfx_cm_to_opengl(cms));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, gfx_cm_to_opengl(cmt));
]=])
    set(new_tex_block [=[
    textures.resize(std::max(textures.size(), (size_t)ret + 1));
    return ret;
]=])
    set(shader_runtime_block [=[
static void VertexArraySetAttribs(ShaderProgram* prg) {
    size_t numFloats = prg->numFloats;
    size_t pos = 0;

    for (int i = 0; i < prg->numAttribs; i++) {
        if (prg->attribLocations[i] >= 0) {
            glEnableVertexAttribArray(prg->attribLocations[i]);
            glVertexAttribPointer(prg->attribLocations[i], prg->attribSizes[i], GL_FLOAT, GL_FALSE,
                                  numFloats * sizeof(float), (void*)(pos * sizeof(float)));
        }
        pos += prg->attribSizes[i];
    }
}

void GfxRenderingAPIOGL::SetUniforms(ShaderProgram* prg) const {
    glUniform1i(prg->frameCountLocation, mFrameCount);
    glUniform1f(prg->noiseScaleLocation, mCurrentNoiseScale);
}

void GfxRenderingAPIOGL::SetPerDrawUniforms() {
    glUniform1f(mCurrentShaderProgram->prim_depth_location, mCurrentPrimDepth);

    if (mCurrentShaderProgram->usedTextures[0] || mCurrentShaderProgram->usedTextures[1]) {
        GLint filtering[2] = { textures[mCurrentTextureIds[0]].filtering, textures[mCurrentTextureIds[1]].filtering };
        glUniform1iv(mCurrentShaderProgram->texture_filtering_location, 2, filtering);

        GLint width[2] = { textures[mCurrentTextureIds[0]].width, textures[mCurrentTextureIds[1]].width };
        glUniform1iv(mCurrentShaderProgram->texture_width_location, 2, width);

        GLint height[2] = { textures[mCurrentTextureIds[0]].height, textures[mCurrentTextureIds[1]].height };
        glUniform1iv(mCurrentShaderProgram->texture_height_location, 2, height);
    }
}

void GfxRenderingAPIOGL::UnloadShader(ShaderProgram* old_prg) {
    if (old_prg != nullptr && old_prg == mLastLoadedShader) {
        for (unsigned int i = 0; i < old_prg->numAttribs; i++) {
            if (old_prg->attribLocations[i] >= 0) {
                glDisableVertexAttribArray(old_prg->attribLocations[i]);
            }
        }
        mLastLoadedShader = nullptr;
    }
}

void GfxRenderingAPIOGL::LoadShader(ShaderProgram* new_prg) {
    // if (!new_prg) return;
    mCurrentShaderProgram = new_prg;
    if (new_prg != mLastLoadedShader) {
        glUseProgram(new_prg->openglProgramId);
        VertexArraySetAttribs(new_prg);
        mLastLoadedShader = new_prg;
    }
    SetUniforms(new_prg);
}
]=])
    set(create_shader_block [=[
void GfxRenderingAPIOGL::ClearShaderCache() {
    mShaderProgramPool.clear();
}

ShaderProgram* GfxRenderingAPIOGL::CreateAndLoadNewShader(uint64_t shader_id0, uint64_t shader_id1) {
    CCFeatures cc_features;
    gfx_cc_get_features(shader_id0, shader_id1, &cc_features);
    const auto fs_buf = BuildFsShader(cc_features);
    const auto vs_buf = BuildVsShader(cc_features);
    const GLchar* sources[2] = { vs_buf.data(), fs_buf.data() };
    const GLint lengths[2] = { (GLint)vs_buf.size(), (GLint)fs_buf.size() };
    GLint success;

    GLuint vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, 1, &sources[0], &lengths[0]);
    glCompileShader(vertex_shader);
    glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint max_length = 0;
        glGetShaderiv(vertex_shader, GL_INFO_LOG_LENGTH, &max_length);
        char error_log[1024];
        // fprintf(stderr, "Vertex shader compilation failed\n");
        glGetShaderInfoLog(vertex_shader, max_length, &max_length, &error_log[0]);
        // fprintf(stderr, "%s\n", &error_log[0]);
        abort();
    }

    GLuint fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, 1, &sources[1], &lengths[1]);
    glCompileShader(fragment_shader);
    glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint max_length = 0;
        glGetShaderiv(fragment_shader, GL_INFO_LOG_LENGTH, &max_length);
        char error_log[1024];
        fprintf(stderr, "Fragment shader compilation failed\n");
        glGetShaderInfoLog(fragment_shader, max_length, &max_length, &error_log[0]);
        fprintf(stderr, "%s\n", &error_log[0]);
        abort();
    }

    GLuint shader_program = glCreateProgram();
    glAttachShader(shader_program, vertex_shader);
    glAttachShader(shader_program, fragment_shader);
    glLinkProgram(shader_program);

    size_t cnt = 0;

    struct ShaderProgram* prg = &mShaderProgramPool[std::make_pair(shader_id0, shader_id1)];
    prg->attribLocations[cnt] = glGetAttribLocation(shader_program, "aVtxPos");
    prg->attribSizes[cnt] = 4;
    ++cnt;

    for (int i = 0; i < 2; i++) {
        if (cc_features.usedTextures[i]) {
            char name[32];
            snprintf(name, sizeof(name), "aTexCoord%d", i);
            prg->attribLocations[cnt] = glGetAttribLocation(shader_program, name);
            prg->attribSizes[cnt] = 2;
            ++cnt;

            for (int j = 0; j < 2; j++) {
                if (cc_features.clamp[i][j]) {
                    snprintf(name, sizeof(name), "aTexClamp%s%d", j == 0 ? "S" : "T", i);
                    prg->attribLocations[cnt] = glGetAttribLocation(shader_program, name);
                    prg->attribSizes[cnt] = 1;
                    ++cnt;
                }
            }
        }
    }

    if (cc_features.opt_fog) {
        prg->attribLocations[cnt] = glGetAttribLocation(shader_program, "aFog");
        prg->attribSizes[cnt] = 4;
        ++cnt;
    }

    if (cc_features.opt_grayscale) {
        prg->attribLocations[cnt] = glGetAttribLocation(shader_program, "aGrayscaleColor");
        prg->attribSizes[cnt] = 4;
        ++cnt;
    }

    for (int i = 0; i < cc_features.numInputs; i++) {
        char name[16];
        snprintf(name, sizeof(name), "aInput%d", i + 1);
        prg->attribLocations[cnt] = glGetAttribLocation(shader_program, name);
        prg->attribSizes[cnt] = cc_features.opt_alpha ? 4 : 3;
        ++cnt;
    }

    prg->openglProgramId = shader_program;
    prg->numInputs = cc_features.numInputs;
    prg->usedTextures[0] = cc_features.usedTextures[0];
    prg->usedTextures[1] = cc_features.usedTextures[1];
    prg->usedTextures[2] = cc_features.used_masks[0];
    prg->usedTextures[3] = cc_features.used_masks[1];
    prg->usedTextures[4] = cc_features.used_blend[0];
    prg->usedTextures[5] = cc_features.used_blend[1];
    prg->numFloats = numFloats;
    prg->numAttribs = cnt;

    prg->frameCountLocation = glGetUniformLocation(shader_program, "frame_count");
    prg->noiseScaleLocation = glGetUniformLocation(shader_program, "noise_scale");
    prg->prim_depth_location = glGetUniformLocation(shader_program, "prim_depth");
    prg->texture_width_location = glGetUniformLocation(shader_program, "texture_width");
    prg->texture_height_location = glGetUniformLocation(shader_program, "texture_height");
    prg->texture_filtering_location = glGetUniformLocation(shader_program, "texture_filtering");

    LoadShader(prg);

    if (cc_features.usedTextures[0]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTex0");
        glUniform1i(sampler_location, 0);
    }
    if (cc_features.usedTextures[1]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTex1");
        glUniform1i(sampler_location, 1);
    }
    if (cc_features.used_masks[0]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexMask0");
        glUniform1i(sampler_location, 2);
    }
    if (cc_features.used_masks[1]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexMask1");
        glUniform1i(sampler_location, 3);
    }
    if (cc_features.used_blend[0]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexBlend0");
        glUniform1i(sampler_location, 4);
    }
    if (cc_features.used_blend[1]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexBlend1");
        glUniform1i(sampler_location, 5);
    }

    return prg;
}
]=])
    set(resolve_binding [=[
                      GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, mCurrentFrameBuffer);
]=])
    set(scanout_blit [=[
    glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
]=])
    set(dyn_fs_ret [=[
    auto result = processor.process();
    // SPDLOG_INFO("=========== FRAGMENT SHADER ============");
]=])
    set(dyn_vs_ret [=[
    auto result = processor.process();
    // SPDLOG_INFO("=========== VERTEX SHADER ============");
]=])
    set(copy_signature [=[
void GfxRenderingAPIOGL::CopyFramebuffer(int fb_dst_id, int fb_src_id, int srcX0, int srcY0, int srcX1, int srcY1,
                                         int dstX0, int dstY0, int dstX1, int dstY1) {
]=])
    set(draw_vbo_block [=[
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * buf_vbo_len, buf_vbo, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 3 * buf_vbo_num_tris);
]=])
    set(fb_storage_block [=[
    if (fb_id != 0) {
        if (fb.width != width || fb.height != height || fb.msaa_level != msaa_level) {
            if (msaa_level <= 1) {
                glBindTexture(GL_TEXTURE_2D, fb.clrbuf);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
                glBindTexture(GL_TEXTURE_2D, 0);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fb.clrbuf, 0);
            } else {
                glBindRenderbuffer(GL_RENDERBUFFER, fb.clrbufMsaa);
                glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa_level, GL_RGB8, width, height);
                glBindRenderbuffer(GL_RENDERBUFFER, 0);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, fb.clrbufMsaa);
            }
        }

        if (has_depth_buffer &&
            (fb.width != width || fb.height != height || fb.msaa_level != msaa_level || !fb.has_depth_buffer)) {
            glBindRenderbuffer(GL_RENDERBUFFER, fb.rbo);
            if (msaa_level <= 1) {
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
            } else {
                glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa_level, GL_DEPTH24_STENCIL8, width, height);
            }
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
        }

        if (!fb.has_depth_buffer && has_depth_buffer) {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, fb.rbo);
        } else if (fb.has_depth_buffer && !has_depth_buffer) {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, 0);
        }
    }
]=])
    set(color_texture_getter [=[
void* GfxRenderingAPIOGL::GetFramebufferTextureId(int fb_id) {
    return (void*)(uintptr_t)mFrameBuffers[fb_id].clrbuf;
}
]=])
    set(clear_depth_region_block [=[
    // Save current scissor state so callers don't need to manually invalidate.
    GLint prevScissor[4];
    GLboolean scissorWasEnabled = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_SCISSOR_BOX, prevScissor);

    glEnable(GL_SCISSOR_TEST);
    glScissor(x, y, w, h);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDepthMask(mCurrentDepthMask ? GL_TRUE : GL_FALSE);

    // Restore previous scissor state.
    glScissor(prevScissor[0], prevScissor[1], prevScissor[2], prevScissor[3]);
    if (!scissorWasEnabled) {
        glDisable(GL_SCISSOR_TEST);
    }
]=])
    foreach(seam IN ITEMS filter_define fs_sig vs_sig sampler_block new_tex_block shader_runtime_block create_shader_block draw_vbo_block resolve_binding scanout_blit copy_signature dyn_fs_ret dyn_vs_ret fb_storage_block color_texture_getter
            clear_depth_region_block)
        string(FIND "${fast3d_opengl}" "${${seam}}" found)
        if(found LESS 0)
            message(FATAL_ERROR "Fast3D OpenGL advanced video contract changed at ${seam}")
        endif()
    endforeach()
    # The dynamic lights and 2D enhancement patch the shader text at these anchors. A Fast3D without one stops the build.
    file(READ "${lus_src}/fast/shaders/opengl/default.shader.glsl" fast3d_default_shader)
    foreach(anchor IN ITEMS "void main()" "gl_Position = aVtxPos;" "texel = clamp(texel, 0.0, 1.0);" "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize)")
        string(FIND "${fast3d_default_shader}" "${anchor}" found)
        if(found LESS 0)
            message(FATAL_ERROR "Fast3D shader changed: the shader patch anchor is gone: ${anchor}")
        endif()
    endforeach()
    string(REPLACE "${fs_sig}" "std::string GfxRenderingAPIOGL::BuildFsShader(const CCFeatures& cc_features, bool with_dyn, bool with_3pt, bool with_2d) {" fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${vs_sig}" "static std::string BuildVsShader(const CCFeatures& cc_features, bool with_dyn) {" fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${filter_define}" "{ \"o_three_point_filtering\", with_3pt }" fast3d_opengl "${fast3d_opengl}")
    # The backend starts with its scissor state unknown (-1) and learns it only at the first call that sets it, so until
    # then the tracked state read the test as off whatever the context held. Read it once here, at init, and every later
    # read is the tracked value with no GL query.
    set(init_scissor_old [=[    glDepthFunc(GL_LEQUAL);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    mFrameBuffers.resize(1); // for the default screen buffer]=])
    set(init_scissor_new [=[    glDepthFunc(GL_LEQUAL);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    mLastScissorEnabled = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE ? 1 : 0;

    mFrameBuffers.resize(1); // for the default screen buffer]=])
    string(REPLACE "${init_scissor_old}" "${init_scissor_new}" fast3d_opengl "${fast3d_opengl}")
    # Every split screen view clears its own depth (ClearDepthRegion) once a frame. The scissor it puts back is the one
    # the backend tracks, not one read back from the GL: a readback stalls a driver that runs on its own thread.
    string(REPLACE "${clear_depth_region_block}" [=[
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, y, w, h);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDepthMask(mCurrentDepthMask ? GL_TRUE : GL_FALSE);
    glScissor(mTrackedScissor[0], mTrackedScissor[1], mTrackedScissor[2], mTrackedScissor[3]);
    if (mLastScissorEnabled == 0) {
        glDisable(GL_SCISSOR_TEST);
    } else {
        mLastScissorEnabled = 1;
    }
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${new_tex_block}" [=[
    textures.resize(std::max(textures.size(), (size_t)ret + 1));
    textures[ret].cached_filter = -1;
    textures[ret].cached_wrap_s = -1;
    textures[ret].cached_wrap_t = -1;
    return ret;
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${sampler_block}" [=[
    auto& tex_info = textures[mCurrentTextureIds[tile]];
    const GLint filter = linear_filter && mCurrentFilterMode == FILTER_LINEAR ? GL_LINEAR : GL_NEAREST;
    if (tex_info.cached_filter != filter) {
        tex_info.cached_filter = filter;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    }
    tex_info.filtering = linear_filter && mCurrentFilterMode == FILTER_THREE_POINT ? FILTER_THREE_POINT : FILTER_LINEAR;
    const GLint wrap_s = (GLint)gfx_cm_to_opengl(cms);
    const GLint wrap_t = (GLint)gfx_cm_to_opengl(cmt);
    if (tex_info.cached_wrap_s != wrap_s) {
        tex_info.cached_wrap_s = wrap_s;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_s);
    }
    if (tex_info.cached_wrap_t != wrap_t) {
        tex_info.cached_wrap_t = wrap_t;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_t);
    }
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${shader_runtime_block}" [=[
int GfxRenderingAPIOGL::CurrentVariantIndex() const {
    if (N64c::g_2d_enhance_active && mCurrentFilterMode != FILTER_NONE) {
        return 4;
    }
    const int dyn = (N64c::g_dyn_draw_active && N64c::DynamicLightEffectiveEnabled()) ? 1 : 0;
    const int three_pt = (mCurrentFilterMode == FILTER_THREE_POINT) ? 2 : 0;
    return dyn | three_pt;
}

void GfxRenderingAPIOGL::ActivateShaderVariant(ShaderProgram* prg, int idx) {
    if (mLastLoadedShader != nullptr && mLastLoadedShader->active_variant >= 0) {
        const auto& old_v = mLastLoadedShader->variants[mLastLoadedShader->active_variant];
        for (unsigned int i = 0; i < old_v.numAttribs; i++) {
            if (old_v.attribLocations[i] >= 0) {
                glDisableVertexAttribArray(old_v.attribLocations[i]);
            }
        }
        mLastLoadedShader->active_variant = -1;
    }
    if (prg->variants[idx].openglProgramId == 0) {
        CompileShaderVariant(prg, idx);
    }
    auto& var = prg->variants[idx];
    glUseProgram(var.openglProgramId);
    size_t pos = 0;
    for (int i = 0; i < var.numAttribs; i++) {
        if (var.attribLocations[i] >= 0) {
            glEnableVertexAttribArray(var.attribLocations[i]);
            glVertexAttribPointer(var.attribLocations[i], var.attribSizes[i], GL_FLOAT, GL_FALSE,
                                  prg->numFloats * sizeof(float), (void*)(pos * sizeof(float)));
        }
        pos += var.attribSizes[i];
    }
    prg->active_variant = idx;
    mLastLoadedShader = prg;
}

void GfxRenderingAPIOGL::SetUniforms(ShaderProgram* prg) const {
    if (!prg || prg->active_variant < 0) return;
    auto& var = prg->variants[prg->active_variant];
    if (var.frameCountLocation >= 0 && var.cached_frame_count != (int)mFrameCount) {
        var.cached_frame_count = (int)mFrameCount;
        glUniform1i(var.frameCountLocation, mFrameCount);
    }
    if (var.noiseScaleLocation >= 0 && var.cached_noise_scale != mCurrentNoiseScale) {
        var.cached_noise_scale = mCurrentNoiseScale;
        glUniform1f(var.noiseScaleLocation, mCurrentNoiseScale);
    }
}

void GfxRenderingAPIOGL::SetPerDrawUniforms() {
    const int want_var = CurrentVariantIndex();
    if (mCurrentShaderProgram != mLastLoadedShader || mCurrentShaderProgram->active_variant != want_var) {
        ActivateShaderVariant(mCurrentShaderProgram, want_var);
        SetUniforms(mCurrentShaderProgram);
    }
    auto& var = mCurrentShaderProgram->variants[mCurrentShaderProgram->active_variant];
    if (var.prim_depth_location >= 0 && var.cached_prim_depth != mCurrentPrimDepth) {
        var.cached_prim_depth = mCurrentPrimDepth;
        glUniform1f(var.prim_depth_location, mCurrentPrimDepth);
    }
    if (var.dyn_enabled_loc >= 0) {
        const int enabled = N64c::DynamicLightEffectiveEnabled() ? 1 : 0;
        if (var.cached_dyn_enabled != enabled) {
            var.cached_dyn_enabled = enabled;
            glUniform1i(var.dyn_enabled_loc, enabled);
        }
        if (enabled) {
            if (var.cached_dyn_serial != N64c::g_dyn_light_serial) {
                var.cached_dyn_serial = N64c::g_dyn_light_serial;
                glUniform1i(var.dyn_light_count_loc, N64c::DynamicLightCount(N64c::g_weapon_pass));
                if (N64c::g_dyn_light_count > 0) {
                    glUniform4fv(var.dyn_light_pos_rad_loc, N64c::g_dyn_light_count, N64c::g_dyn_pos_rad);
                    glUniform4fv(var.dyn_light_col_int_loc, N64c::g_dyn_light_count, N64c::g_dyn_col_int);
                    if (var.dyn_light_params_loc >= 0) {
                        glUniform4fv(var.dyn_light_params_loc, N64c::g_dyn_light_count, N64c::g_dyn_params);
                    }
                }
                glUniform1i(var.dyn_caster_count_loc, N64c::g_dyn_caster_count);
                if (N64c::g_dyn_caster_count > 0) {
                    glUniform4fv(var.dyn_casters_loc, N64c::g_dyn_caster_count, N64c::g_dyn_casters);
                }
                glUniform3fv(var.dyn_camera_pos_loc, 1, N64c::g_active_lights.camera_pos);
            }
            const int weapon = N64c::g_weapon_pass ? 1 : 0;
            if (var.cached_dyn_weapon != weapon) {
                var.cached_dyn_weapon = weapon;
                glUniform1i(var.dyn_weapon_pass_loc, weapon);
                // A viewmodel light (N64C_LIGHT_VIEWMODEL) reaches the first person weapon and nothing else.
                glUniform1i(var.dyn_light_count_loc, N64c::DynamicLightCount(weapon != 0));
            }
        }
    }

    if (var.u2d_uv_clamp_loc >= 0) {
        bool clamp_diff = false;
        for (int ci = 0; ci < 8; ++ci) {
            if (var.cached_2d_uv_clamp[ci] != N64c::g_2d_state.uv_clamp[ci]) {
                var.cached_2d_uv_clamp[ci] = N64c::g_2d_state.uv_clamp[ci];
                clamp_diff = true;
            }
        }
        if (clamp_diff) {
            glUniform4fv(var.u2d_uv_clamp_loc, 2, N64c::g_2d_state.uv_clamp);
        }
    }
    if (var.u2d_shadow_strength_loc >= 0 && var.cached_2d_shadow_strength != N64c::g_2d_state.shadow_strength) {
        var.cached_2d_shadow_strength = N64c::g_2d_state.shadow_strength;
        glUniform1f(var.u2d_shadow_strength_loc, N64c::g_2d_state.shadow_strength);
    }
    if (var.u2d_shadow_offset_loc >= 0 &&
        (var.cached_2d_shadow_offset[0] != N64c::g_2d_state.shadow_offset[0] ||
         var.cached_2d_shadow_offset[1] != N64c::g_2d_state.shadow_offset[1])) {
        var.cached_2d_shadow_offset[0] = N64c::g_2d_state.shadow_offset[0];
        var.cached_2d_shadow_offset[1] = N64c::g_2d_state.shadow_offset[1];
        glUniform2fv(var.u2d_shadow_offset_loc, 1, N64c::g_2d_state.shadow_offset);
    }

    if (mCurrentShaderProgram->usedTextures[0] || mCurrentShaderProgram->usedTextures[1]) {
        const auto& t0 = textures[mCurrentTextureIds[0]];
        const auto& t1 = textures[mCurrentTextureIds[1]];
        if (var.texture_filtering_location >= 0) {
            GLint filtering[2] = { t0.filtering, t1.filtering };
            if (var.cached_tex_filter[0] != filtering[0] || var.cached_tex_filter[1] != filtering[1]) {
                var.cached_tex_filter[0] = filtering[0];
                var.cached_tex_filter[1] = filtering[1];
                glUniform1iv(var.texture_filtering_location, 2, filtering);
            }
        }
        if (var.texture_width_location >= 0) {
            GLint width[2] = { t0.width, t1.width };
            if (var.cached_tex_width[0] != width[0] || var.cached_tex_width[1] != width[1]) {
                var.cached_tex_width[0] = width[0];
                var.cached_tex_width[1] = width[1];
                glUniform1iv(var.texture_width_location, 2, width);
            }
        }
        if (var.texture_height_location >= 0) {
            GLint height[2] = { t0.height, t1.height };
            if (var.cached_tex_height[0] != height[0] || var.cached_tex_height[1] != height[1]) {
                var.cached_tex_height[0] = height[0];
                var.cached_tex_height[1] = height[1];
                glUniform1iv(var.texture_height_location, 2, height);
            }
        }
    }
}

void GfxRenderingAPIOGL::UnloadShader(ShaderProgram* old_prg) {
    if (old_prg != nullptr && old_prg == mLastLoadedShader) {
        if (old_prg->active_variant >= 0) {
            const auto& old_v = old_prg->variants[old_prg->active_variant];
            for (unsigned int i = 0; i < old_v.numAttribs; i++) {
                if (old_v.attribLocations[i] >= 0) {
                    glDisableVertexAttribArray(old_v.attribLocations[i]);
                }
            }
            old_prg->active_variant = -1;
        }
        mLastLoadedShader = nullptr;
    }
    if (old_prg != nullptr && old_prg == mCurrentShaderProgram) {
        mCurrentShaderProgram = nullptr;
    }
}

void GfxRenderingAPIOGL::LoadShader(ShaderProgram* new_prg) {
    mCurrentShaderProgram = new_prg;
    const int want = CurrentVariantIndex();
    if (new_prg != mLastLoadedShader || new_prg->active_variant != want) {
        ActivateShaderVariant(new_prg, want);
    }
    SetUniforms(new_prg);
}
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${create_shader_block}" [=[
void GfxRenderingAPIOGL::ClearShaderCache() {
    for (auto& kv : mShaderProgramPool) {
        for (int i = 0; i < 5; ++i) {
            if (kv.second.variants[i].openglProgramId) {
                glDeleteProgram(kv.second.variants[i].openglProgramId);
                kv.second.variants[i].openglProgramId = 0;
            }
        }
    }
    mLastLoadedShader = nullptr;
    mCurrentShaderProgram = nullptr;
    mShaderProgramPool.clear();
}

void GfxRenderingAPIOGL::CompileShaderVariant(ShaderProgram* prg, int idx) {
    const CCFeatures& cc_features = prg->cc_features;
    const bool with_2d = (idx == 4);
    const bool with_dyn = !with_2d && ((idx & 1) != 0);
    const bool with_3pt = !with_2d && ((idx & 2) != 0);
    const auto fs_buf = BuildFsShader(cc_features, with_dyn, with_3pt, with_2d);
    const auto vs_buf = BuildVsShader(cc_features, with_dyn);
    const GLchar* sources[2] = { vs_buf.data(), fs_buf.data() };
    const GLint lengths[2] = { (GLint)vs_buf.size(), (GLint)fs_buf.size() };
    GLint success;

    GLuint vertex_shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex_shader, 1, &sources[0], &lengths[0]);
    glCompileShader(vertex_shader);

    GLuint fragment_shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment_shader, 1, &sources[1], &lengths[1]);
    glCompileShader(fragment_shader);

    GLuint shader_program = glCreateProgram();
    glAttachShader(shader_program, vertex_shader);
    glAttachShader(shader_program, fragment_shader);
    glLinkProgram(shader_program);

    glGetProgramiv(shader_program, GL_LINK_STATUS, &success);
    if (!success) {
        GLint stage_ok = GL_FALSE;
        char error_log[1024];
        GLint max_length = 0;
        glGetShaderiv(vertex_shader, GL_COMPILE_STATUS, &stage_ok);
        if (!stage_ok) {
            glGetShaderiv(vertex_shader, GL_INFO_LOG_LENGTH, &max_length);
            glGetShaderInfoLog(vertex_shader, (GLsizei)sizeof error_log, &max_length, error_log);
            fprintf(stderr, "Vertex shader compilation failed: %s\n", error_log);
        }
        glGetShaderiv(fragment_shader, GL_COMPILE_STATUS, &stage_ok);
        if (!stage_ok) {
            glGetShaderiv(fragment_shader, GL_INFO_LOG_LENGTH, &max_length);
            glGetShaderInfoLog(fragment_shader, (GLsizei)sizeof error_log, &max_length, error_log);
            fprintf(stderr, "Fragment shader compilation failed: %s\n", error_log);
        }
        glGetProgramiv(shader_program, GL_INFO_LOG_LENGTH, &max_length);
        glGetProgramInfoLog(shader_program, (GLsizei)sizeof error_log, &max_length, error_log);
        fprintf(stderr, "Shader program link failed: %s\n", error_log);
        abort();
    }
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    auto& var = prg->variants[idx];
    size_t cnt = 0;
    var.attribLocations[cnt] = glGetAttribLocation(shader_program, "aVtxPos");
    var.attribSizes[cnt] = 4;
    ++cnt;

    for (int i = 0; i < 2; i++) {
        if (cc_features.usedTextures[i]) {
            char name[32];
            snprintf(name, sizeof(name), "aTexCoord%d", i);
            var.attribLocations[cnt] = glGetAttribLocation(shader_program, name);
            var.attribSizes[cnt] = 2;
            ++cnt;

            for (int j = 0; j < 2; j++) {
                if (cc_features.clamp[i][j]) {
                    snprintf(name, sizeof(name), "aTexClamp%s%d", j == 0 ? "S" : "T", i);
                    var.attribLocations[cnt] = glGetAttribLocation(shader_program, name);
                    var.attribSizes[cnt] = 1;
                    ++cnt;
                }
            }
        }
    }

    if (cc_features.opt_fog) {
        var.attribLocations[cnt] = glGetAttribLocation(shader_program, "aFog");
        var.attribSizes[cnt] = 4;
        ++cnt;
    }

    if (cc_features.opt_grayscale) {
        var.attribLocations[cnt] = glGetAttribLocation(shader_program, "aGrayscaleColor");
        var.attribSizes[cnt] = 4;
        ++cnt;
    }

    for (int i = 0; i < cc_features.numInputs; i++) {
        char name[16];
        snprintf(name, sizeof(name), "aInput%d", i + 1);
        var.attribLocations[cnt] = glGetAttribLocation(shader_program, name);
        var.attribSizes[cnt] = cc_features.opt_alpha ? 4 : 3;
        ++cnt;
    }

    if (with_dyn) {
        var.attribLocations[cnt] = glGetAttribLocation(shader_program, "aDynPos");
        var.attribSizes[cnt] = 3;
        ++cnt;
        var.attribLocations[cnt] = glGetAttribLocation(shader_program, "aDynNrm");
        var.attribSizes[cnt] = 3;
        ++cnt;
    }

    var.openglProgramId = shader_program;
    var.numAttribs = (uint8_t)cnt;
    prg->numFloats = (uint8_t)numFloats;

    var.frameCountLocation = glGetUniformLocation(shader_program, "frame_count");
    var.noiseScaleLocation = glGetUniformLocation(shader_program, "noise_scale");
    var.prim_depth_location = glGetUniformLocation(shader_program, "prim_depth");
    var.texture_width_location = glGetUniformLocation(shader_program, "texture_width");
    var.texture_height_location = glGetUniformLocation(shader_program, "texture_height");
    var.texture_filtering_location = glGetUniformLocation(shader_program, "texture_filtering");
    if (with_dyn) {
        var.dyn_enabled_loc = glGetUniformLocation(shader_program, "uDynEnabled");
        var.dyn_light_count_loc = glGetUniformLocation(shader_program, "uDynLightCount");
        var.dyn_light_pos_rad_loc = glGetUniformLocation(shader_program, "uDynLightPosRad");
        var.dyn_light_col_int_loc = glGetUniformLocation(shader_program, "uDynLightColInt");
        var.dyn_light_params_loc = glGetUniformLocation(shader_program, "uDynLightParams");
        var.dyn_caster_count_loc = glGetUniformLocation(shader_program, "uDynCasterCount");
        var.dyn_casters_loc = glGetUniformLocation(shader_program, "uDynCasters");
        var.dyn_camera_pos_loc = glGetUniformLocation(shader_program, "uDynCameraPos");
        var.dyn_weapon_pass_loc = glGetUniformLocation(shader_program, "uDynWeaponPass");
    }
    if (with_2d) {
        var.u2d_uv_clamp_loc = glGetUniformLocation(shader_program, "u2dUvClamp");
        var.u2d_shadow_strength_loc = glGetUniformLocation(shader_program, "u2dShadowStrength");
        var.u2d_shadow_offset_loc = glGetUniformLocation(shader_program, "u2dShadowOffset");
    }

    glUseProgram(shader_program);
    if (cc_features.usedTextures[0]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTex0");
        if (sampler_location >= 0) glUniform1i(sampler_location, 0);
    }
    if (cc_features.usedTextures[1]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTex1");
        if (sampler_location >= 0) glUniform1i(sampler_location, 1);
    }
    if (cc_features.used_masks[0]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexMask0");
        if (sampler_location >= 0) glUniform1i(sampler_location, 2);
    }
    if (cc_features.used_masks[1]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexMask1");
        if (sampler_location >= 0) glUniform1i(sampler_location, 3);
    }
    if (cc_features.used_blend[0]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexBlend0");
        if (sampler_location >= 0) glUniform1i(sampler_location, 4);
    }
    if (cc_features.used_blend[1]) {
        GLint sampler_location = glGetUniformLocation(shader_program, "uTexBlend1");
        if (sampler_location >= 0) glUniform1i(sampler_location, 5);
    }
}

ShaderProgram* GfxRenderingAPIOGL::CreateAndLoadNewShader(uint64_t shader_id0, uint64_t shader_id1) {
    struct ShaderProgram* prg = &mShaderProgramPool[std::make_pair(shader_id0, shader_id1)];
    gfx_cc_get_features(shader_id0, shader_id1, &prg->cc_features);
    prg->numInputs = prg->cc_features.numInputs;
    prg->usedTextures[0] = prg->cc_features.usedTextures[0];
    prg->usedTextures[1] = prg->cc_features.usedTextures[1];
    prg->usedTextures[2] = prg->cc_features.used_masks[0];
    prg->usedTextures[3] = prg->cc_features.used_masks[1];
    prg->usedTextures[4] = prg->cc_features.used_blend[0];
    prg->usedTextures[5] = prg->cc_features.used_blend[1];
    prg->active_variant = -1;

    LoadShader(prg);
    return prg;
}
]=] fast3d_opengl "${fast3d_opengl}")
    # Single sampled images keep a 2D depth texture for the in-place world seal. Multisampled images use
    # GL_TEXTURE_2D_MULTISAMPLE colour and depth textures when GL 3.2 or GLES 3.1 supports them so the seal can run per
    # sample index before resolve, falling back cleanly to multisampled renderbuffers when unsupported or incomplete.
    string(REPLACE "${fb_storage_block}" [=[
    if (fb_id != 0) {
        bool use_msaa_tex = msaa_level > 1 && mMsaaGl.Supported((int)msaa_level);
        bool color_changed = fb.width != width || fb.height != height || fb.msaa_level != msaa_level ||
                             fb.msaa_textures != use_msaa_tex;
        bool depth_changed = has_depth_buffer && (color_changed || !fb.has_depth_buffer);
        if (use_msaa_tex && (color_changed || depth_changed || (fb.has_depth_buffer && !has_depth_buffer))) {
            if (color_changed) {
                if (fb.color_msaa_texture != 0) {
                    glDeleteTextures(1, &fb.color_msaa_texture);
                }
                glGenTextures(1, &fb.color_msaa_texture);
                mMsaaGl.AllocateTexture(fb.color_msaa_texture, (int)msaa_level, GL_RGBA8, (int)width, (int)height);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE,
                                       fb.color_msaa_texture, 0);
            }
            if (depth_changed) {
                if (fb.depth_texture != 0 && !fb.shared_depth) {
                    glDeleteTextures(1, &fb.depth_texture);
                }
                fb.shared_depth = false;
                glGenTextures(1, &fb.depth_texture);
                mMsaaGl.AllocateTexture(fb.depth_texture, (int)msaa_level, GL_DEPTH24_STENCIL8, (int)width,
                                        (int)height);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D_MULTISAMPLE,
                                       fb.depth_texture, 0);
            } else if (fb.has_depth_buffer && !has_depth_buffer) {
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, 0);
                if (fb.shared_depth) {
                    fb.depth_texture = 0;
                    fb.shared_depth = false;
                }
            }
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                if (fb.color_msaa_texture != 0) {
                    glDeleteTextures(1, &fb.color_msaa_texture);
                    fb.color_msaa_texture = 0;
                }
                if (fb.depth_texture != 0 && !fb.shared_depth) {
                    glDeleteTextures(1, &fb.depth_texture);
                }
                fb.depth_texture = 0;
                fb.shared_depth = false;
                use_msaa_tex = false;
                color_changed = true;
                depth_changed = has_depth_buffer;
            } else if (fb.msaa_level > 1 && !fb.msaa_textures) {
                glBindRenderbuffer(GL_RENDERBUFFER, fb.clrbufMsaa);
                glRenderbufferStorage(GL_RENDERBUFFER, GL_RGB8, 1, 1);
                if (fb.has_depth_buffer) {
                    glBindRenderbuffer(GL_RENDERBUFFER, fb.rbo);
                    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 1, 1);
                }
                glBindRenderbuffer(GL_RENDERBUFFER, 0);
            }
        }
        if (!use_msaa_tex) {
            if (color_changed) {
                if (fb.color_msaa_texture != 0) {
                    glDeleteTextures(1, &fb.color_msaa_texture);
                    fb.color_msaa_texture = 0;
                }
                if (msaa_level <= 1) {
                    glBindTexture(GL_TEXTURE_2D, fb.clrbuf);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
                    glBindTexture(GL_TEXTURE_2D, 0);
                    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fb.clrbuf, 0);
                } else {
                    glBindRenderbuffer(GL_RENDERBUFFER, fb.clrbufMsaa);
                    glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa_level, GL_RGB8, width, height);
                    glBindRenderbuffer(GL_RENDERBUFFER, 0);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, fb.clrbufMsaa);
                }
            }
            if (depth_changed) {
                if (msaa_level <= 1) {
                    if (fb.depth_texture != 0 && !fb.shared_depth) {
                        glDeleteTextures(1, &fb.depth_texture);
                    }
                    fb.depth_texture = 0;
                    fb.shared_depth = false;
                    if (fb.has_depth_buffer && fb.msaa_level > 1 && !fb.msaa_textures) {
                        glBindRenderbuffer(GL_RENDERBUFFER, fb.rbo);
                        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 1, 1);
                        glBindRenderbuffer(GL_RENDERBUFFER, 0);
                    }
                    // Share one single-sampled depth texture per (width, height) across triple-buffered surfaces.
                    GLuint shared_tex = 0;
                    for (const auto& entry : mSharedDepthTextures) {
                        if (entry.width == width && entry.height == height) {
                            shared_tex = entry.texture;
                            break;
                        }
                    }
                    if (shared_tex == 0) {
                        glGenTextures(1, &shared_tex);
                        glBindTexture(GL_TEXTURE_2D, shared_tex);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, width, height, 0, GL_DEPTH_STENCIL,
                                     GL_UNSIGNED_INT_24_8, NULL);
                        glBindTexture(GL_TEXTURE_2D, 0);
                        mSharedDepthTextures.push_back({width, height, shared_tex});
                    }
                    fb.depth_texture = shared_tex;
                    fb.shared_depth = true;
                    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, fb.depth_texture,
                                           0);
                } else {
                    if (fb.depth_texture != 0 && !fb.shared_depth) {
                        glDeleteTextures(1, &fb.depth_texture);
                    }
                    fb.depth_texture = 0;
                    fb.shared_depth = false;
                    glBindRenderbuffer(GL_RENDERBUFFER, fb.rbo);
                    glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa_level, GL_DEPTH24_STENCIL8, width, height);
                    glBindRenderbuffer(GL_RENDERBUFFER, 0);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, fb.rbo);
                }
            } else if (fb.has_depth_buffer && !has_depth_buffer) {
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, 0);
                if (fb.shared_depth) {
                    fb.depth_texture = 0;
                    fb.shared_depth = false;
                }
            }
        }
        fb.msaa_textures = use_msaa_tex;
        // Reclaim any shared depth texture no longer attached to any framebuffer (resize, MSAA on, depth off).
        for (size_t s = 0; s < mSharedDepthTextures.size(); ) {
            const GLuint cand = mSharedDepthTextures[s].texture;
            bool in_use = false;
            for (size_t f = 1; f < mFrameBuffers.size(); ++f) {
                if (mFrameBuffers[f].shared_depth && mFrameBuffers[f].depth_texture == cand) {
                    in_use = true;
                    break;
                }
            }
            if (!in_use) {
                glDeleteTextures(1, &cand);
                mSharedDepthTextures.erase(mSharedDepthTextures.begin() + (ptrdiff_t)s);
            } else {
                ++s;
            }
        }
    }
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${color_texture_getter}" [=[
void* GfxRenderingAPIOGL::GetFramebufferTextureId(int fb_id) {
    const FramebufferOGL& fb = mFrameBuffers[fb_id];
    if (fb.msaa_level > 1) {
        return fb.msaa_textures ? (void*)(uintptr_t)fb.color_msaa_texture : nullptr;
    }
    return (void*)(uintptr_t)fb.clrbuf;
}

void* GfxRenderingAPIOGL::GetFramebufferDepthTextureId(int fb_id) {
    const FramebufferOGL& fb = mFrameBuffers[fb_id];
    if (!fb.has_depth_buffer) {
        return nullptr;
    }
    if (fb.msaa_level > 1 && !fb.msaa_textures) {
        return nullptr;
    }
    return (void*)(uintptr_t)fb.depth_texture;
}
]=] fast3d_opengl "${fast3d_opengl}")
    # The resolve must restore the actual GL framebuffer name, not Fast3D's vector index.
    string(REPLACE "${resolve_binding}" [=[
                      GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, mFrameBuffers[mCurrentFrameBuffer].fbo);
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${copy_signature}" [=[
void GfxRenderingAPIOGL::CopyFramebuffer(int fb_dst_id, int fb_src_id, int srcX0, int srcY0, int srcX1, int srcY1,
                                         int dstX0, int dstY0, int dstX1, int dstY1, bool filtered) {
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${scanout_blit}" [=[
    const GLenum filter = filtered ? GL_LINEAR : GL_NEAREST;
    glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, GL_COLOR_BUFFER_BIT, filter);
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${dyn_fs_ret}" [=[
    auto result = processor.process();
    if (with_dyn && !N64c::PatchFragmentShaderDynamicLights(result)) N64c::DynamicLightAnchorMissing("fragment");
    if (with_2d && !N64c::PatchFragmentShader2DEnhance(result, cc_features.usedTextures[0], cc_features.opt_alpha, cc_features.opt_texture_edge)) N64c::Enhance2DAnchorMissing("fragment");
    // SPDLOG_INFO("=========== FRAGMENT SHADER ============");
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${dyn_vs_ret}" [=[
    auto result = processor.process();
    if (with_dyn && !N64c::PatchVertexShaderDynamicLights(result)) N64c::DynamicLightAnchorMissing("vertex");
    numFloats += 6;
    // SPDLOG_INFO("=========== VERTEX SHADER ============");
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "${draw_vbo_block}" [=[
    const size_t bytes = sizeof(float) * buf_vbo_len;
    const size_t stride = (size_t)mCurrentShaderProgram->numFloats * sizeof(float);
    constexpr size_t kMinVboRingBytes = 1024 * 1024;
    size_t aligned = stride ? ((mVboOffset + stride - 1) / stride) * stride : mVboOffset;
    if (mVboCapacity < bytes || aligned + bytes > mVboCapacity) {
        mVboCapacity = std::max(std::max(mVboCapacity, kMinVboRingBytes), bytes);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)mVboCapacity, nullptr, GL_STREAM_DRAW);
        aligned = 0;
    }
    glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)aligned, (GLsizeiptr)bytes, buf_vbo);
    const GLint first_vertex = stride ? (GLint)(aligned / stride) : 0;
    glDrawArrays(GL_TRIANGLES, first_vertex, (GLsizei)(3 * buf_vbo_num_tris));
    mVboOffset = aligned + bytes;
]=] fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "void GfxRenderingAPIOGL::SetViewport(int x, int y, int width, int height) {\n    glViewport(x, y, width, height);\n}"
        "void GfxRenderingAPIOGL::SetViewport(int x, int y, int width, int height) {\n    mTrackedViewport[0] = x;\n    mTrackedViewport[1] = y;\n    mTrackedViewport[2] = width;\n    mTrackedViewport[3] = height;\n    glViewport(x, y, width, height);\n}"
        fast3d_opengl "${fast3d_opengl}")
    string(REPLACE "void GfxRenderingAPIOGL::SetScissor(int x, int y, int width, int height) {\n    glScissor(x, y, width, height);\n}"
        "void GfxRenderingAPIOGL::SetScissor(int x, int y, int width, int height) {\n    mTrackedScissor[0] = x;\n    mTrackedScissor[1] = y;\n    mTrackedScissor[2] = width;\n    mTrackedScissor[3] = height;\n    glScissor(x, y, width, height);\n}\n\nGfxRenderingAPIOGL::TrackedGlState GfxRenderingAPIOGL::GetTrackedGlState() const {\n    TrackedGlState s = {};\n    s.draw_fbo = mCurrentFrameBuffer < mFrameBuffers.size() ? mFrameBuffers[mCurrentFrameBuffer].fbo : 0;\n    if (mLastLoadedShader && mLastLoadedShader->active_variant >= 0) {\n        s.program = mLastLoadedShader->variants[mLastLoadedShader->active_variant].openglProgramId;\n    } else if (mCurrentShaderProgram) {\n        s.program = mCurrentShaderProgram->openglProgramId;\n    }\n#if defined(__APPLE__) || defined(USE_OPENGLES)\n    s.vao = mOpenglVao;\n#else\n    s.vao = 0;\n#endif\n    s.tex0 = mLastBoundTextures[0];\n    s.tex1 = mLastBoundTextures[1];\n    const int unit = mLastActiveTexture >= 0 ? mLastActiveTexture : (int)mCurrentTile;\n    s.active_unit = (GLenum)(GL_TEXTURE0 + unit);\n    for (int i = 0; i < 4; ++i) {\n        s.viewport[i] = mTrackedViewport[i];\n        s.scissor[i] = mTrackedScissor[i];\n    }\n    s.blend = mLastBlendEnabled == 1;\n    s.depth = mLastDepthTest == 1 || mLastDepthMask == 1;\n    s.scissor_enabled = mLastScissorEnabled == 1;\n    s.samples = mCurrentFrameBuffer < mFrameBuffers.size() ? (int)mFrameBuffers[mCurrentFrameBuffer].msaa_level : 1;\n    return s;\n}\n\nbool GfxRenderingAPIOGL::SwapFramebufferColorTexture(GLuint fbo, GLuint old_tex, GLuint new_tex, int samples) {\n    if (!fbo || !old_tex || !new_tex || old_tex == new_tex) return false;\n    for (size_t i = 1; i < mFrameBuffers.size(); ++i) {\n        auto& fb = mFrameBuffers[i];\n        if (fb.fbo != fbo) continue;\n        if (samples > 1) {\n            if (!fb.msaa_textures || fb.color_msaa_texture != old_tex) return false;\n            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb.fbo);\n            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, new_tex, 0);\n            fb.color_msaa_texture = new_tex;\n            return true;\n        }\n        if (fb.msaa_level > 1 || fb.clrbuf != old_tex) return false;\n        glBindTexture(GL_TEXTURE_2D, new_tex);\n        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);\n        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);\n        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);\n        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);\n        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb.fbo);\n        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, new_tex, 0);\n        fb.clrbuf = new_tex;\n        return true;\n    }\n    return false;\n}"
        fast3d_opengl "${fast3d_opengl}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${fast3d_opengl_source}")
    list(REMOVE_ITEM fast3d_sources "${fast3d_opengl_source}")
    set(fast3d_opengl_source "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/gfx_opengl.cpp")
    file(WRITE "${fast3d_opengl_source}.in" "#include \"${fast3d_dir}/f3d_scanout_blit.h\"\n#include \"${fast3d_dir}/f3d_dynamic_lights.h\"\n#include \"${fast3d_dir}/f3d_2d_enhance.h\"\n${fast3d_opengl}")
    configure_file("${fast3d_opengl_source}.in" "${fast3d_opengl_source}" COPYONLY)
    list(APPEND fast3d_sources "${fast3d_opengl_source}")
configure_file("${lus_src}/ship/install_config.h.in" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-config/ship/install_config.h" @ONLY)
include("${lus_SOURCE_DIR}/cmake/cvars.cmake")
add_library(rage_fast3d STATIC ${fast3d_sources})
target_include_directories(rage_fast3d BEFORE PUBLIC "${fast3d_dir}/include" "${fast3d_headers}" "${fast3d_guard}")
target_include_directories(rage_fast3d PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
if(WIN32)
    # The crash handler includes <DbgHelp.h> (mingw-w64's header is lower case); the forwarding header is on this path only.
    target_include_directories(rage_fast3d BEFORE PRIVATE "${N64C_SHIM_DIR}/cmake/win/include")
    target_link_libraries(rage_fast3d PUBLIC dbghelp ole32 oleaut32 uuid ksuser)
endif()
# Third-party headers: consumers compile with their own warnings, not LUS's.
target_include_directories(rage_fast3d SYSTEM PUBLIC
    "${lus_SOURCE_DIR}/include" "${lus_SOURCE_DIR}/include/libultraship" "${lus_src}"
    "${CMAKE_CURRENT_BINARY_DIR}/fast3d-config" "${lus_threadpool_SOURCE_DIR}/include")
if(ANDROID)
    target_compile_definitions(rage_fast3d PUBLIC USE_OPENGLES)
    set_source_files_properties("${fast3d_opengl_source}" PROPERTIES
        COMPILE_OPTIONS "-include;${fast3d_dir}/f3d_gles_rgba.h")
endif()
target_compile_definitions(rage_fast3d PUBLIC ENABLE_OPENGL F3DEX_GBI_2
    LUS_VERSION_EPOCH=2 LUS_VERSION_MAJOR=0 LUS_VERSION_MINOR=0 LUS_VERSION_PATCH=0)
target_compile_options(rage_fast3d PRIVATE -w)
target_link_libraries(rage_fast3d PUBLIC fast3d_imgui prism fast3d_monocypher nlohmann_json::nlohmann_json
    tinyxml2::tinyxml2 spdlog::spdlog SDL3::SDL3-static ${FAST3D_OPENGL_TARGET} Threads::Threads
    PRIVATE fast3d_stb libzip::zip)
if(WIN32)
    # The renderer loads OpenGL 3 entry points through GLEW on Windows (opengl32.dll exports only GL 1.1).
    target_link_libraries(rage_fast3d PUBLIC fast3d_glew)
endif()

# Replay: a captured display list through the port's DL boundary into Fast3D, gated by the same
# Fast3D replay executable (renders captured display lists to PPM).
# The OpenGL ES vertex stage scales z with a compound assignment to a swizzle of gl_Position (gl_Position.z *= 0.3f); the
# Android emulator's GLES translator drops every triangle that shader draws, so the frame stays black. The same scale
# written as a plain assignment draws.
file(READ "${lus_src}/fast/shaders/opengl/default.shader.glsl" fast3d_shader)
string(REPLACE "gl_Position.z *= 0.3f;" "gl_Position.z = aVtxPos.z * 0.3;" fast3d_shader_fixed "${fast3d_shader}")
if(fast3d_shader_fixed STREQUAL fast3d_shader)
    message(FATAL_ERROR "Fast3D vertex shader contract changed; review the pinned source")
endif()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/shaders/opengl/default.shader.glsl" "${fast3d_shader_fixed}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${lus_src}/fast/shaders/opengl/default.shader.glsl")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r"
    COMMAND ${CMAKE_COMMAND} -E tar cf "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r" --format=zip
        shaders/opengl/default.shader.glsl
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated"
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/fast3d-generated/shaders/opengl/default.shader.glsl"
    VERBATIM)
# The side assets for the metallic menu frames, embedded as PNG bytes (decoded once at the first widescreen menu).
set(menu_side_header "${CMAKE_CURRENT_BINARY_DIR}/fast3d-sides/menu_frame_sides.h")
set(menu_side_text "/* Generated from shim/assets/menu_frame. */\n")
foreach(side left right_wide right_narrow)
    string(REPLACE "_" "-" side_file "${side}")
    set(side_png "${N64C_SHIM_DIR}/assets/menu_frame/side-${side_file}.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${side_png}")
    file(READ "${side_png}" side_bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," side_bytes "${side_bytes}")
    string(APPEND menu_side_text "static const unsigned char menu_side_${side}[] = {${side_bytes}};\n")
endforeach()
file(WRITE "${menu_side_header}" "${menu_side_text}")
add_library(n64c_fast3d STATIC "${fast3d_dir}/f3d_window.cpp" "${fast3d_dir}/f3d_frame_layer.cpp" "${fast3d_dir}/n64c_f3d.cpp")
# The renderer registry (Vulkan found by loading the loader at run time) and the SDL monitor list.
target_sources(n64c_fast3d PRIVATE "${fast3d_dir}/f3d_gpu_registry.c" "${fast3d_dir}/f3d_display_sdl.c")
target_link_libraries(n64c_fast3d PRIVATE ${CMAKE_DL_LIBS})
target_include_directories(n64c_fast3d PUBLIC "${fast3d_dir}")
target_include_directories(n64c_fast3d PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/fast3d-sides")
target_link_libraries(n64c_fast3d PRIVATE fast3d_stb)
target_link_libraries(n64c_fast3d PUBLIC rage_fast3d n64compat)
if(TARGET rw_renderer)
    target_link_libraries(n64c_fast3d PUBLIC rw_renderer)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/fast3d_native_shadow.cmake")
if(FAST3D_EGL_LIBRARY)
    target_link_libraries(n64c_fast3d PRIVATE ${FAST3D_EGL_LIBRARY})
else()
    target_compile_definitions(n64c_fast3d PRIVATE N64C_F3D_NO_EGL)
endif()
target_compile_options(n64c_fast3d PRIVATE -Wall -Wextra -Werror)
if(TARGET fast3d_gl_import)
    # The window opens the system OpenGL and falls back to software\opengl32.dll (fast3d/f3d_mesa_bundle.h).
    target_compile_definitions(n64c_fast3d PRIVATE RAGE_GL_RUNTIME_IMPORT=1)
endif()
add_executable(n64c_f3d_replay "${fast3d_dir}/f3d_replay.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_link_libraries(n64c_f3d_replay PRIVATE n64c_fast3d)
target_compile_options(n64c_f3d_replay PRIVATE -Wall -Wextra -Werror)
if(BUILD_TESTING)
    if(WIN32)
        # Inspect the cross-built archive on the build host; no Windows runner is needed.
        add_test(NAME n64c_windows_gl_loader COMMAND "${CMAKE_COMMAND}"
            "-DNM=${CMAKE_NM}" "-DARCHIVE=$<TARGET_FILE:n64c_fast3d>"
            -P "${N64C_SHIM_DIR}/tests/test_windows_gl_loader.cmake")
        set_tests_properties(n64c_windows_gl_loader PROPERTIES LABELS iface)
    endif()
endif()

# Context ownership is tested with SDL calls mocked; no renderer or display required.
add_executable(n64c_test_f3d_context "${fast3d_dir}/../tests/test_f3d_context.cpp")
target_include_directories(n64c_test_f3d_context PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_link_libraries(n64c_test_f3d_context PRIVATE SDL3::SDL3-static)
target_compile_options(n64c_test_f3d_context PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_context COMMAND n64c_test_f3d_context)
set_tests_properties(n64c_f3d_context PROPERTIES LABELS unit)

# Mobile lifecycle transitions and GL pause gating with SDL calls mocked.
add_executable(n64c_test_f3d_lifecycle "${fast3d_dir}/../tests/test_f3d_lifecycle.cpp")
target_include_directories(n64c_test_f3d_lifecycle PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_link_libraries(n64c_test_f3d_lifecycle PRIVATE SDL3::SDL3-static)
target_compile_options(n64c_test_f3d_lifecycle PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_lifecycle COMMAND n64c_test_f3d_lifecycle)
set_tests_properties(n64c_f3d_lifecycle PROPERTIES LABELS unit)

# Window teardown order is tested with SDL calls mocked (host-only: it forks).
if(NOT WIN32)
    add_executable(n64c_test_f3d_teardown "${fast3d_dir}/../tests/test_f3d_teardown.cpp")
    target_include_directories(n64c_test_f3d_teardown PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
    target_link_libraries(n64c_test_f3d_teardown PRIVATE SDL3::SDL3-static)
    target_compile_options(n64c_test_f3d_teardown PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_teardown COMMAND n64c_test_f3d_teardown)
    set_tests_properties(n64c_f3d_teardown PROPERTIES LABELS unit)
endif()

# The display apply on a real window and render target (SDL's offscreen video driver, software GL): a change resizes both,
# a refused one rolls both back with its reason, and the options screen shows that reason. Fast3D's shader archive sits
# beside the executable as for the replay tool.
add_executable(n64c_test_display "${fast3d_dir}/../tests/test_display.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_display PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_display PRIVATE n64c_fast3d)
target_compile_options(n64c_test_display PRIVATE -Wall -Wextra -Werror)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(n64c_test_display PRIVATE N64C_TEST_WINDOW_PLACEMENT)
    target_link_options(n64c_test_display PRIVATE -Wl,--wrap=SDL_SetWindowPosition -Wl,--wrap=SDL_SetWindowSize)
endif()
add_test(NAME n64c_display COMMAND n64c_test_display "${CMAKE_CURRENT_BINARY_DIR}/f3d-display.json")
set_tests_properties(n64c_display PROPERTIES LABELS image)
set_tests_properties(n64c_display PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)

add_executable(n64c_test_f3d_tracked_gl_state "${fast3d_dir}/../tests/test_f3d_tracked_gl_state.cpp")
target_include_directories(n64c_test_f3d_tracked_gl_state PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_tracked_gl_state PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_tracked_gl_state PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_tracked_gl_state COMMAND n64c_test_f3d_tracked_gl_state)
set_tests_properties(n64c_f3d_tracked_gl_state PROPERTIES LABELS unit TIMEOUT 30)

add_executable(n64c_test_f3d_interp64 "${fast3d_dir}/../tests/test_f3d_interp64.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_f3d_interp64 PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_interp64 PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_interp64 PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_interp64 COMMAND n64c_test_f3d_interp64 "${CMAKE_CURRENT_BINARY_DIR}/f3d-interp64.json")
set_tests_properties(n64c_f3d_interp64 PROPERTIES LABELS image)
set_tests_properties(n64c_f3d_interp64 PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)

add_executable(n64c_test_f3d_native_seam "${fast3d_dir}/../tests/test_f3d_native_seam.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_f3d_native_seam PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_native_seam PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_native_seam PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_native_seam COMMAND n64c_test_f3d_native_seam "${CMAKE_CURRENT_BINARY_DIR}/f3d-native-seam.json")
set_tests_properties(n64c_f3d_native_seam PROPERTIES LABELS "unit;image")
set_tests_properties(n64c_f3d_native_seam PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)
add_executable(n64c_test_f3d_modify_runs "${fast3d_dir}/../tests/test_f3d_modify_runs.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_f3d_modify_runs PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_modify_runs PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_modify_runs PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_modify_runs COMMAND n64c_test_f3d_modify_runs "${CMAKE_CURRENT_BINARY_DIR}/f3d-modify-runs.json")
set_tests_properties(n64c_f3d_modify_runs PROPERTIES LABELS "unit;image")
set_tests_properties(n64c_f3d_modify_runs PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)
add_executable(n64c_test_f3d_texture_batches "${fast3d_dir}/../tests/test_f3d_texture_batches.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_f3d_texture_batches PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_texture_batches PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_texture_batches PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_texture_batches COMMAND n64c_test_f3d_texture_batches "${CMAKE_CURRENT_BINARY_DIR}/f3d-texture-batches.json")
set_tests_properties(n64c_f3d_texture_batches PROPERTIES LABELS "unit;image")
set_tests_properties(n64c_f3d_texture_batches PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)
add_executable(n64c_test_f3d_tex_import "${fast3d_dir}/../tests/test_f3d_tex_import.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_f3d_tex_import PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_tex_import PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_tex_import PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_tex_import COMMAND n64c_test_f3d_tex_import "${CMAKE_CURRENT_BINARY_DIR}/f3d-tex-import.json")
set_tests_properties(n64c_f3d_tex_import PROPERTIES LABELS "unit;image")
set_tests_properties(n64c_f3d_tex_import PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)
add_test(NAME n64c_f3d_native_seam_wide COMMAND n64c_test_f3d_native_seam "${CMAKE_CURRENT_BINARY_DIR}/f3d-native-seam-wide.json" wide)
set_tests_properties(n64c_f3d_native_seam_wide PROPERTIES LABELS "unit;image")
set_tests_properties(n64c_f3d_native_seam_wide PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)
add_executable(n64c_test_f3d_native_mesh "${fast3d_dir}/../tests/test_f3d_native_mesh.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
target_include_directories(n64c_test_f3d_native_mesh PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_f3d_native_mesh PRIVATE n64c_fast3d)
target_compile_options(n64c_test_f3d_native_mesh PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_native_mesh COMMAND n64c_test_f3d_native_mesh "${CMAKE_CURRENT_BINARY_DIR}/f3d-native-mesh.json")
set_tests_properties(n64c_f3d_native_mesh PROPERTIES LABELS "unit;image")
set_tests_properties(n64c_f3d_native_mesh PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID AND NOT CMAKE_CROSSCOMPILING)
    add_executable(n64c_test_f3d_clean_render "${fast3d_dir}/../tests/test_f3d_clean_render.cpp" "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
    target_include_directories(n64c_test_f3d_clean_render PRIVATE "${fast3d_dir}/..")
    target_link_libraries(n64c_test_f3d_clean_render PRIVATE n64c_fast3d)
    target_compile_options(n64c_test_f3d_clean_render PRIVATE -Wall -Wextra -Werror)
    target_link_options(n64c_test_f3d_clean_render PRIVATE
        -Wl,--wrap=SDL_GL_MakeCurrent
        -Wl,--wrap=glGetIntegerv
        -Wl,--wrap=glIsEnabled
        -Wl,--wrap=glGetFloatv
        -Wl,--wrap=glBlitFramebuffer
        -Wl,--wrap=glDrawArrays
        -Wl,--wrap=glTexImage2D
        -Wl,--wrap=glActiveTexture
        -Wl,--wrap=glBindTexture
        -Wl,--wrap=n64c_dl_translate)
    add_test(NAME n64c_f3d_clean_render COMMAND n64c_test_f3d_clean_render "${CMAKE_CURRENT_BINARY_DIR}/f3d-clean-render.json")
    set_tests_properties(n64c_f3d_clean_render PROPERTIES LABELS "unit;image")
    set_tests_properties(n64c_f3d_clean_render PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)

    add_executable(n64c_test_capture_composed
        "${fast3d_dir}/../tests/test_capture_composed.cpp"
        "${fast3d_dir}/../boot/frame.c"
        "${fast3d_dir}/../boot/frame_rig_off.c"
        "${fast3d_dir}/../boot/missing.c"
        "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
    target_include_directories(n64c_test_capture_composed PRIVATE "${fast3d_dir}/.." "${fast3d_dir}")
    target_link_libraries(n64c_test_capture_composed PRIVATE n64c_fast3d Threads::Threads)
    target_compile_definitions(n64c_test_capture_composed PRIVATE RAGE_NO_SDK_AUDIO=1)
    target_compile_options(n64c_test_capture_composed PRIVATE -Wall -Wextra -Werror)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT N64C_M32)
        target_link_options(n64c_test_capture_composed PRIVATE -no-pie -Wl,-Ttext-segment=0x08048000)
    endif()
    add_test(NAME n64c_capture_composed COMMAND n64c_test_capture_composed "${CMAKE_CURRENT_BINARY_DIR}/capture-composed")
    set_tests_properties(n64c_capture_composed PROPERTIES LABELS "unit;image")
    set_tests_properties(n64c_capture_composed PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 60)
endif()

# The frame layer drawn into a real desktop-GL and a real OpenGL ES context on SDL's offscreen video driver
# (software GL), pixels read back and GL state checked.
add_executable(n64c_test_frame_layer "${fast3d_dir}/../tests/test_frame_layer.cpp" "${fast3d_dir}/f3d_frame_layer.cpp")
target_include_directories(n64c_test_frame_layer PRIVATE "${fast3d_dir}/..")
target_link_libraries(n64c_test_frame_layer PRIVATE n64compat SDL3::SDL3-static)
target_compile_options(n64c_test_frame_layer PRIVATE -Wall -Wextra -Werror)
foreach(api gl es)
    add_test(NAME n64c_frame_layer_${api} COMMAND n64c_test_frame_layer ${api})
    set_tests_properties(n64c_frame_layer_${api} PROPERTIES LABELS image)
    set_tests_properties(n64c_frame_layer_${api} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 30)
endforeach()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(n64c_test_f3d_gles3_model "${fast3d_dir}/../tests/test_f3d_gles3_model.cpp")
    target_include_directories(n64c_test_f3d_gles3_model PRIVATE "${N64C_SHIM_DIR}")
    target_link_libraries(n64c_test_f3d_gles3_model PRIVATE n64compat SDL3::SDL3-static)
    target_compile_definitions(n64c_test_f3d_gles3_model PRIVATE USE_OPENGLES=1)
    target_compile_options(n64c_test_f3d_gles3_model PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_gles3_model COMMAND n64c_test_f3d_gles3_model)
    set_tests_properties(n64c_f3d_gles3_model PROPERTIES LABELS image)
    set_tests_properties(n64c_f3d_gles3_model PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 30)

    add_executable(n64c_test_f3d_dynamic_lights_gl "${fast3d_dir}/../tests/test_f3d_dynamic_lights.cpp")
    target_include_directories(n64c_test_f3d_dynamic_lights_gl PRIVATE "${N64C_SHIM_DIR}")
    target_link_libraries(n64c_test_f3d_dynamic_lights_gl PRIVATE n64compat SDL3::SDL3-static)
    target_compile_options(n64c_test_f3d_dynamic_lights_gl PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_dynamic_lights_gl COMMAND n64c_test_f3d_dynamic_lights_gl)
    set_tests_properties(n64c_f3d_dynamic_lights_gl PROPERTIES LABELS unit)
    set_tests_properties(n64c_f3d_dynamic_lights_gl PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 30)

    add_executable(n64c_test_f3d_dynamic_lights_gles3 "${fast3d_dir}/../tests/test_f3d_dynamic_lights.cpp")
    target_include_directories(n64c_test_f3d_dynamic_lights_gles3 PRIVATE "${N64C_SHIM_DIR}")
    target_link_libraries(n64c_test_f3d_dynamic_lights_gles3 PRIVATE n64compat SDL3::SDL3-static)
    target_compile_definitions(n64c_test_f3d_dynamic_lights_gles3 PRIVATE USE_OPENGLES=1)
    target_compile_options(n64c_test_f3d_dynamic_lights_gles3 PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_dynamic_lights_gles3 COMMAND n64c_test_f3d_dynamic_lights_gles3)
    set_tests_properties(n64c_f3d_dynamic_lights_gles3 PROPERTIES LABELS unit)
    set_tests_properties(n64c_f3d_dynamic_lights_gles3 PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 30)
endif()

# Color-image resolution changes use a mocked backend; no renderer or display required.
add_executable(n64c_test_f3d_surface "${fast3d_dir}/../tests/test_f3d_surface.cpp")
target_compile_options(n64c_test_f3d_surface PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_surface COMMAND n64c_test_f3d_surface)
set_tests_properties(n64c_f3d_surface PROPERTIES LABELS unit)

# One menu frame through the size math at 1920x1080 and 3840x2160; no renderer or display required.
add_executable(n64c_test_f3d_menu_size "${fast3d_dir}/../tests/test_f3d_menu_size.cpp")
target_include_directories(n64c_test_f3d_menu_size PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_menu_size PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_menu_size COMMAND n64c_test_f3d_menu_size)
set_tests_properties(n64c_f3d_menu_size PROPERTIES LABELS unit)

# The Controller Pak page placed for a wide window; no renderer or display required.
add_executable(n64c_test_f3d_pak_wide "${fast3d_dir}/../tests/test_f3d_pak_wide.cpp")
target_include_directories(n64c_test_f3d_pak_wide PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_pak_wide PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_pak_wide COMMAND n64c_test_f3d_pak_wide)
set_tests_properties(n64c_f3d_pak_wide PROPERTIES LABELS unit)

# The render-target sync backend forwards to a recorder; no renderer or display required.
add_executable(n64c_test_f3d_target_sync "${fast3d_dir}/../tests/test_f3d_target_sync.cpp")
target_link_libraries(n64c_test_f3d_target_sync PRIVATE rage_fast3d)
target_compile_options(n64c_test_f3d_target_sync PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_target_sync COMMAND n64c_test_f3d_target_sync)
set_tests_properties(n64c_f3d_target_sync PROPERTIES LABELS unit)

# The pass timer adds GPU stamps per pass kind and falls back to wall time; a fake timestamp source stands in for GL.
add_executable(n64c_test_f3d_pass_timer "${fast3d_dir}/../tests/test_f3d_pass_timer.cpp")
target_link_libraries(n64c_test_f3d_pass_timer PRIVATE SDL3::SDL3-static)
target_compile_options(n64c_test_f3d_pass_timer PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_pass_timer COMMAND n64c_test_f3d_pass_timer)
set_tests_properties(n64c_f3d_pass_timer PROPERTIES LABELS unit)

# A shader that fails to compile or link is reported, and the lights patch refuses a text without its anchors.
add_executable(n64c_test_f3d_shader_build "${fast3d_dir}/../tests/test_f3d_shader_build.cpp")
target_include_directories(n64c_test_f3d_shader_build PRIVATE "${N64C_SHIM_DIR}")
target_compile_options(n64c_test_f3d_shader_build PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_shader_build COMMAND n64c_test_f3d_shader_build)
set_tests_properties(n64c_f3d_shader_build PROPERTIES LABELS unit)

# The draw state a call reads is put back on every way out; the VI copy picks its blit from the scale it applies.
add_executable(n64c_test_f3d_draw_state "${fast3d_dir}/../tests/test_f3d_draw_state.cpp")
target_compile_options(n64c_test_f3d_draw_state PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_draw_state COMMAND n64c_test_f3d_draw_state)
set_tests_properties(n64c_f3d_draw_state PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_address "${fast3d_dir}/../tests/test_f3d_address.cpp")
target_compile_options(n64c_test_f3d_address PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_address COMMAND n64c_test_f3d_address)
set_tests_properties(n64c_f3d_address PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_area "${fast3d_dir}/../tests/test_f3d_area.cpp")
target_compile_options(n64c_test_f3d_area PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_area COMMAND n64c_test_f3d_area)
set_tests_properties(n64c_f3d_area PROPERTIES LABELS unit)

if(BUILD_TESTING)
    add_executable(n64c_test_f3d_native_raster "${fast3d_dir}/../tests/test_f3d_native_raster.cpp")
    target_compile_options(n64c_test_f3d_native_raster PRIVATE -Wall -Wextra -Werror)
    foreach(destination flat split)
        add_test(NAME n64c_f3d_native_raster_${destination} COMMAND n64c_test_f3d_native_raster ${destination})
        set_tests_properties(n64c_f3d_native_raster_${destination} PROPERTIES LABELS unit)
    endforeach()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_executable(n64c_test_f3d_native_raster_gl "${fast3d_dir}/../tests/test_f3d_native_raster_gl.cpp"
            "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
        target_link_libraries(n64c_test_f3d_native_raster_gl PRIVATE n64c_fast3d)
        target_compile_options(n64c_test_f3d_native_raster_gl PRIVATE -Wall -Wextra -Werror)
        # Every split screen layout on 16:9, 20:9 and 21:9 with both HUD layouts, drawn offscreen by the real renderer,
        # checked by its pixels, with the pictures and their contact sheet left in split-screens/.
        add_executable(n64c_test_f3d_split_screens_gl "${fast3d_dir}/../tests/test_f3d_split_screens_gl.cpp"
            "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
        target_include_directories(n64c_test_f3d_split_screens_gl PRIVATE "${N64C_SHIM_DIR}/../code")
        target_link_libraries(n64c_test_f3d_split_screens_gl PRIVATE n64c_fast3d)
        target_compile_options(n64c_test_f3d_split_screens_gl PRIVATE -Wall -Wextra -Werror)
        add_test(NAME n64c_f3d_split_screens_gl
            COMMAND n64c_test_f3d_split_screens_gl "${CMAKE_CURRENT_BINARY_DIR}/split-screens"
                    "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
        set_tests_properties(n64c_f3d_split_screens_gl PROPERTIES LABELS image
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 300)

        # Split screen wall seams through n64c_f3d_run: every view in 2P and 4P seals cleanly in place over its own
        # clip, and a steady split screen frame's copies, readbacks and allocations are counted at the GL seam.
        add_executable(n64c_test_f3d_split_seam "${fast3d_dir}/../tests/test_f3d_split_seam.cpp"
            "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r")
        target_include_directories(n64c_test_f3d_split_seam PRIVATE "${N64C_SHIM_DIR}/../code")
        target_link_libraries(n64c_test_f3d_split_seam PRIVATE n64c_fast3d)
        target_compile_options(n64c_test_f3d_split_seam PRIVATE -Wall -Wextra -Werror)
        target_link_options(n64c_test_f3d_split_seam PRIVATE -Wl,--wrap=glBlitFramebuffer -Wl,--wrap=glGetIntegerv
            -Wl,--wrap=glIsEnabled -Wl,--wrap=glTexImage2D)
        add_test(NAME n64c_f3d_split_seam
            COMMAND n64c_test_f3d_split_seam "${CMAKE_CURRENT_BINARY_DIR}/fast3d-shaders.o2r"
                    "${CMAKE_CURRENT_BINARY_DIR}/f3d-split-seam.json")
        set_tests_properties(n64c_f3d_split_seam PROPERTIES LABELS "unit;image"
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;LIBGL_ALWAYS_SOFTWARE=1" TIMEOUT 120)
    endif()
endif()

add_executable(n64c_test_f3d_upload_buffer "${fast3d_dir}/../tests/test_f3d_upload_buffer.cpp")
target_include_directories(n64c_test_f3d_upload_buffer PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_upload_buffer PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_upload_buffer COMMAND n64c_test_f3d_upload_buffer)
set_tests_properties(n64c_f3d_upload_buffer PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_widescreen "${fast3d_dir}/../tests/test_f3d_widescreen.cpp")
target_include_directories(n64c_test_f3d_widescreen PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_widescreen PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_widescreen COMMAND n64c_test_f3d_widescreen)
set_tests_properties(n64c_f3d_widescreen PROPERTIES LABELS unit)

# The native UI placement on 4:3, 16:9, 20:9 and 21:9 targets, from stamp size to 100 thousand pixels wide.
add_executable(n64c_test_native_ui_place "${fast3d_dir}/../tests/test_native_ui_place.cpp")
target_include_directories(n64c_test_native_ui_place PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_native_ui_place PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_native_ui_place COMMAND n64c_test_native_ui_place)
set_tests_properties(n64c_native_ui_place PROPERTIES LABELS unit)

# Split screen panels on 16:9, 20:9 and 21:9 targets: every layout, both HUD layouts.
add_executable(n64c_test_f3d_split_layout "${fast3d_dir}/../tests/test_f3d_split_layout.cpp")
target_compile_options(n64c_test_f3d_split_layout PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_split_layout COMMAND n64c_test_f3d_split_layout)
set_tests_properties(n64c_f3d_split_layout PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_fit "${fast3d_dir}/../tests/test_f3d_fit.cpp")
target_compile_options(n64c_test_f3d_fit PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_fit COMMAND n64c_test_f3d_fit)
set_tests_properties(n64c_f3d_fit PROPERTIES LABELS unit)

# The two flickers of the Galaxy S21 Ultra report: the intro fade in (overlay hold, sprite lift gain) and the live
# Display Aspect Ratio swap (a surface shown under the mode it was drawn under).
add_executable(n64c_test_f3d_s21_flicker "${fast3d_dir}/../tests/test_f3d_s21_flicker.cpp")
target_include_directories(n64c_test_f3d_s21_flicker PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_s21_flicker PRIVATE -Wall -Wextra -Werror)
# The test reads shader and backend sources: it gets their directory as its argument, not from __FILE__, which a
# prefix map (-ffile-prefix-map on release builds) rewrites to a path that does not exist.
add_test(NAME n64c_f3d_s21_flicker COMMAND n64c_test_f3d_s21_flicker "${fast3d_dir}/..")
set_tests_properties(n64c_f3d_s21_flicker PROPERTIES LABELS unit)

# The monitor model and the renderer registry: pure rules, then the live SDL list on the offscreen driver.
add_executable(n64c_test_f3d_display_model "${fast3d_dir}/../tests/test_f3d_display_model.cpp")
target_compile_options(n64c_test_f3d_display_model PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_display_model COMMAND n64c_test_f3d_display_model)
set_tests_properties(n64c_f3d_display_model PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_gpu_registry "${fast3d_dir}/../tests/test_f3d_gpu_registry.cpp"
               "${fast3d_dir}/f3d_gpu_registry.c")
target_include_directories(n64c_test_f3d_gpu_registry PRIVATE "${fast3d_dir}")
target_link_libraries(n64c_test_f3d_gpu_registry PRIVATE ${CMAKE_DL_LIBS})
target_compile_options(n64c_test_f3d_gpu_registry PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_gpu_registry COMMAND n64c_test_f3d_gpu_registry)
set_tests_properties(n64c_f3d_gpu_registry PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_display_sdl "${fast3d_dir}/../tests/test_f3d_display_sdl.cpp"
               "${fast3d_dir}/f3d_display_sdl.c")
target_include_directories(n64c_test_f3d_display_sdl PRIVATE "${fast3d_dir}")
target_link_libraries(n64c_test_f3d_display_sdl PRIVATE SDL3::SDL3-static)
target_compile_options(n64c_test_f3d_display_sdl PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_display_sdl COMMAND n64c_test_f3d_display_sdl)
set_tests_properties(n64c_f3d_display_sdl PROPERTIES LABELS unit ENVIRONMENT "SDL_VIDEODRIVER=offscreen")

add_executable(n64c_test_f3d_tmem "${fast3d_dir}/../tests/test_f3d_tmem.cpp")
target_compile_options(n64c_test_f3d_tmem PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_tmem COMMAND n64c_test_f3d_tmem)
set_tests_properties(n64c_f3d_tmem PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_texture_recycle "${fast3d_dir}/../tests/test_f3d_texture_recycle.cpp")
target_compile_options(n64c_test_f3d_texture_recycle PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_texture_recycle COMMAND n64c_test_f3d_texture_recycle)
set_tests_properties(n64c_f3d_texture_recycle PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_menu_font "${fast3d_dir}/../tests/test_f3d_menu_font.cpp")
target_include_directories(n64c_test_f3d_menu_font PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_menu_font PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_menu_font COMMAND n64c_test_f3d_menu_font)
set_tests_properties(n64c_f3d_menu_font PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_markers "${fast3d_dir}/../tests/test_f3d_markers.cpp")
target_include_directories(n64c_test_f3d_markers PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/../code")
target_compile_options(n64c_test_f3d_markers PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_markers COMMAND n64c_test_f3d_markers)
set_tests_properties(n64c_f3d_markers PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_capture "${fast3d_dir}/../tests/test_f3d_capture.cpp")
target_compile_options(n64c_test_f3d_capture PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_capture_bounded COMMAND n64c_test_f3d_capture)
set_tests_properties(n64c_f3d_capture_bounded PROPERTIES LABELS unit)

add_executable(n64c_test_f3d_brightness "${fast3d_dir}/../tests/test_f3d_brightness.cpp")
target_compile_options(n64c_test_f3d_brightness PRIVATE -Wall -Wextra -Werror)
add_test(NAME n64c_f3d_brightness COMMAND n64c_test_f3d_brightness)
set_tests_properties(n64c_f3d_brightness PROPERTIES LABELS unit)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    add_executable(n64c_test_f3d_title_fade_gl "${fast3d_dir}/../tests/test_f3d_title_fade.cpp")
    target_include_directories(n64c_test_f3d_title_fade_gl PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code")
    target_link_libraries(n64c_test_f3d_title_fade_gl PRIVATE ${FAST3D_OPENGL_TARGET} SDL3::SDL3-static)
    target_compile_options(n64c_test_f3d_title_fade_gl PRIVATE -Wall -Wextra -Werror)
    # The argument is the contact sheet of every aspect the test renders.
    add_test(NAME n64c_f3d_title_fade_gl COMMAND n64c_test_f3d_title_fade_gl
             "${CMAKE_CURRENT_BINARY_DIR}/title_aspects_sheet_gl.png")
    set_tests_properties(n64c_f3d_title_fade_gl PROPERTIES LABELS image ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 120)

    add_executable(n64c_test_f3d_2d_enhance_gl "${fast3d_dir}/../tests/test_f3d_2d_enhance.cpp")
    target_include_directories(n64c_test_f3d_2d_enhance_gl PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code")
    target_link_libraries(n64c_test_f3d_2d_enhance_gl PRIVATE ${FAST3D_OPENGL_TARGET} SDL3::SDL3-static)
    target_compile_options(n64c_test_f3d_2d_enhance_gl PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_2d_enhance_gl COMMAND n64c_test_f3d_2d_enhance_gl)
    set_tests_properties(n64c_f3d_2d_enhance_gl PROPERTIES LABELS image ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 30)

    # Character Select's faded UI frame, drawn as clamped strips and side by side widgets, stays one seamless picture
    # at 2400x1080 and 1920x1080, stretched and pillarboxed, with and without 4x multisampling.
    add_executable(n64c_test_f3d_frame_seams_gl "${fast3d_dir}/../tests/test_f3d_frame_seams.cpp")
    target_include_directories(n64c_test_f3d_frame_seams_gl PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code")
    target_link_libraries(n64c_test_f3d_frame_seams_gl PRIVATE ${FAST3D_OPENGL_TARGET} SDL3::SDL3-static)
    target_compile_options(n64c_test_f3d_frame_seams_gl PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_frame_seams_gl COMMAND n64c_test_f3d_frame_seams_gl)
    set_tests_properties(n64c_f3d_frame_seams_gl PROPERTIES LABELS image ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 120)

    # The rock cover of the Enhanced Menus options pages: plugged rock only beside the panel, and the console pane over
    # the whole lower left opening on Pause Options, at 4:3, 16:9, 20:9 and 21:9.
    add_executable(n64c_test_f3d_menu_cover_gl "${fast3d_dir}/../tests/test_f3d_menu_cover.cpp")
    target_include_directories(n64c_test_f3d_menu_cover_gl PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code")
    target_link_libraries(n64c_test_f3d_menu_cover_gl PRIVATE ${FAST3D_OPENGL_TARGET} SDL3::SDL3-static)
    target_compile_options(n64c_test_f3d_menu_cover_gl PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_menu_cover_gl COMMAND n64c_test_f3d_menu_cover_gl)
    set_tests_properties(n64c_f3d_menu_cover_gl PROPERTIES LABELS "unit;image"
        ENVIRONMENT "SDL_VIDEODRIVER=offscreen;LIBGL_ALWAYS_SOFTWARE=1" TIMEOUT 120)

    # Sub-pixel seams between world meshes show the fog coloured clear on software GL; the world pass seals them.
    add_executable(n64c_test_f3d_world_seal_gl "${fast3d_dir}/../tests/test_f3d_world_seal.cpp")
    target_include_directories(n64c_test_f3d_world_seal_gl PRIVATE "${fast3d_dir}/..")
    target_link_libraries(n64c_test_f3d_world_seal_gl PRIVATE ${FAST3D_OPENGL_TARGET} SDL3::SDL3-static)
    # The test records the seal's copies, clears and draws at the GL seam.
    set(fast3d_world_seal_seam -Wl,--wrap=glBlitFramebuffer -Wl,--wrap=glClear -Wl,--wrap=glDrawArrays)
    target_link_options(n64c_test_f3d_world_seal_gl PRIVATE ${fast3d_world_seal_seam})
    target_compile_options(n64c_test_f3d_world_seal_gl PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_f3d_world_seal_gl COMMAND n64c_test_f3d_world_seal_gl)
    set_tests_properties(n64c_f3d_world_seal_gl PROPERTIES LABELS "unit;image"
        ENVIRONMENT "SDL_VIDEODRIVER=offscreen;LIBGL_ALWAYS_SOFTWARE=1" TIMEOUT 30)

    find_library(FAST3D_GLESV2_LIBRARY GLESv2)
    find_path(FAST3D_GLES3_INCLUDE GLES3/gl3.h)
    if(FAST3D_GLESV2_LIBRARY AND FAST3D_GLES3_INCLUDE)
        add_executable(n64c_test_f3d_title_fade_es "${fast3d_dir}/../tests/test_f3d_title_fade.cpp")
        target_compile_definitions(n64c_test_f3d_title_fade_es PRIVATE USE_OPENGLES=1)
        target_include_directories(n64c_test_f3d_title_fade_es PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code" "${FAST3D_GLES3_INCLUDE}")
        target_link_libraries(n64c_test_f3d_title_fade_es PRIVATE "${FAST3D_GLESV2_LIBRARY}" SDL3::SDL3-static)
        target_compile_options(n64c_test_f3d_title_fade_es PRIVATE -Wall -Wextra -Werror)
        add_test(NAME n64c_f3d_title_fade_es COMMAND n64c_test_f3d_title_fade_es
                 "${CMAKE_CURRENT_BINARY_DIR}/title_aspects_sheet_es.png")
        set_tests_properties(n64c_f3d_title_fade_es PROPERTIES LABELS image ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 120)

        add_executable(n64c_test_f3d_2d_enhance_es "${fast3d_dir}/../tests/test_f3d_2d_enhance.cpp")
        target_compile_definitions(n64c_test_f3d_2d_enhance_es PRIVATE USE_OPENGLES=1)
        target_include_directories(n64c_test_f3d_2d_enhance_es PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code" "${FAST3D_GLES3_INCLUDE}")
        target_link_libraries(n64c_test_f3d_2d_enhance_es PRIVATE "${FAST3D_GLESV2_LIBRARY}" SDL3::SDL3-static)
        target_compile_options(n64c_test_f3d_2d_enhance_es PRIVATE -Wall -Wextra -Werror)
        add_test(NAME n64c_f3d_2d_enhance_es COMMAND n64c_test_f3d_2d_enhance_es)
        set_tests_properties(n64c_f3d_2d_enhance_es PROPERTIES LABELS image ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 30)

        add_executable(n64c_test_f3d_frame_seams_es "${fast3d_dir}/../tests/test_f3d_frame_seams.cpp")
        target_compile_definitions(n64c_test_f3d_frame_seams_es PRIVATE USE_OPENGLES=1)
        target_include_directories(n64c_test_f3d_frame_seams_es PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code" "${FAST3D_GLES3_INCLUDE}")
        target_link_libraries(n64c_test_f3d_frame_seams_es PRIVATE "${FAST3D_GLESV2_LIBRARY}" SDL3::SDL3-static)
        target_compile_options(n64c_test_f3d_frame_seams_es PRIVATE -Wall -Wextra -Werror)
        add_test(NAME n64c_f3d_frame_seams_es COMMAND n64c_test_f3d_frame_seams_es)
        set_tests_properties(n64c_f3d_frame_seams_es PROPERTIES LABELS image ENVIRONMENT "SDL_VIDEODRIVER=offscreen" TIMEOUT 120)

        add_executable(n64c_test_f3d_menu_cover_es "${fast3d_dir}/../tests/test_f3d_menu_cover.cpp")
        target_compile_definitions(n64c_test_f3d_menu_cover_es PRIVATE USE_OPENGLES=1)
        target_include_directories(n64c_test_f3d_menu_cover_es PRIVATE "${fast3d_dir}/.." "${N64C_SHIM_DIR}/../code" "${FAST3D_GLES3_INCLUDE}")
        target_link_libraries(n64c_test_f3d_menu_cover_es PRIVATE "${FAST3D_GLESV2_LIBRARY}" SDL3::SDL3-static)
        target_compile_options(n64c_test_f3d_menu_cover_es PRIVATE -Wall -Wextra -Werror)
        add_test(NAME n64c_f3d_menu_cover_es COMMAND n64c_test_f3d_menu_cover_es)
        set_tests_properties(n64c_f3d_menu_cover_es PROPERTIES LABELS "unit;image"
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;LIBGL_ALWAYS_SOFTWARE=1" TIMEOUT 120)

        add_executable(n64c_test_f3d_world_seal_es "${fast3d_dir}/../tests/test_f3d_world_seal.cpp")
        target_compile_definitions(n64c_test_f3d_world_seal_es PRIVATE USE_OPENGLES=1)
        target_include_directories(n64c_test_f3d_world_seal_es PRIVATE "${fast3d_dir}/.." "${FAST3D_GLES3_INCLUDE}")
        target_link_libraries(n64c_test_f3d_world_seal_es PRIVATE "${FAST3D_GLESV2_LIBRARY}" SDL3::SDL3-static)
        target_link_options(n64c_test_f3d_world_seal_es PRIVATE ${fast3d_world_seal_seam})
        target_compile_options(n64c_test_f3d_world_seal_es PRIVATE -Wall -Wextra -Werror)
        add_test(NAME n64c_f3d_world_seal_es COMMAND n64c_test_f3d_world_seal_es)
        set_tests_properties(n64c_f3d_world_seal_es PROPERTIES LABELS "unit;image"
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;LIBGL_ALWAYS_SOFTWARE=1" TIMEOUT 30)
    endif()
endif()
