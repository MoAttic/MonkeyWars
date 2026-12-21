# SPDX-License-Identifier: GPL-3.0-or-later
# Android shell and standalone installer native libraries, included from the top CMakeLists (RAGE_ANDROID=ON) once
# the engine libraries exist.
#   - main (libmain.so): the game library Shimmy's SDL game Activity loads next to libSDL3.so.
#     The platform seam is the desktop Sys_* layer with code/sys/android/sys_video_gles.c (OpenGL ES 3.0)
#     replacing sys_video.c (SDL_GPU). The rw-iface test (tests/iface/rw_iface.c) joins the same library.
#   - mwinstaller (libmwinstaller.so): the N64 ROM callbacks of Shimmy's Android installer (shimmy/android_jni.h),
#     linking only rage_install to verify ROMs, lay the packs and decode Sprite 507.
# packaging/android/build.sh hands SDL's Java sources and the pinned Shimmy recorded here to packaging/android/apk.cmake.
#
# The libraries are built by Clang 23 and lld 23 against the NDK r29 sysroot (cmake/toolchains/android-ndk.cmake), the same
# LLVM release as Linux and Windows. The NDK's bundled Clang is refused here, whatever toolchain file was passed.
file(REAL_PATH "${CMAKE_C_COMPILER}" rage_android_compiler)
string(FIND "${rage_android_compiler}" "/toolchains/llvm/prebuilt/" rage_android_ndk_clang)
if(NOT rage_android_ndk_clang EQUAL -1)
    message(FATAL_ERROR "Android builds use Clang ${RAGE_REQUIRED_CLANG_MAJOR} from tools/ci/install-llvm.sh, not the NDK's bundled ${CMAKE_C_COMPILER}")
endif()
file(WRITE "${CMAKE_BINARY_DIR}/sdl3-source-dir.txt" "${sdl3_SOURCE_DIR}")
# Shimmy's Android packaging (cmake/ShimmyAndroidApk.cmake and its Activities) comes from the same pinned source
# cmake/install.cmake declares.
file(WRITE "${CMAKE_BINARY_DIR}/shimmy-source-dir.txt" "${shimmy_SOURCE_DIR}")
# With RAGE_DECOMP_SRC the library already exists (cmake/decomp.cmake builds the original C, the shim and Fast3D into it)
# and the shell's sources join it; the game starts from the shell's main() (rage_game_main, android_main.c).
if(TARGET main)
    set_source_files_properties(code/sys/android/android_main.c PROPERTIES COMPILE_DEFINITIONS RAGE_ANDROID_GAME=1)
    target_sources(main PRIVATE code/sys/android/android_game.c)
else()
    add_library(main SHARED)
    rage_release_lto(main)
endif()
target_sources(main PRIVATE
    code/sys/android/android_main.c code/sys/android/rom_pick.c
    code/sys/android/sys_video_gles.c code/sys/sys_world_seal.c
    code/sys/sys_core.c code/sys/sys_file.c code/sys/sys_input.c code/sys/sys_audio.c
    tests/iface/rw_iface.c tests/iface/core_clock.c)
# The embedded test uses its own copy of the core with a deterministic clock.
set(iface_core_definitions RW_IFACE_EMBEDDED=1)
foreach(symbol Init Shutdown StartTicks WaitTick Alloc Free Log Error Assert AssertFailed Nanoseconds Sleep
        SetBrightness GetBrightness SetTextureFilter GetTextureFilter SetWorldSmooth GetWorldSmooth)
    list(APPEND iface_core_definitions "Sys_${symbol}=Iface_Sys_${symbol}")
endforeach()
foreach(variable brightness texture_filter world_smooth)
    list(APPEND iface_core_definitions "sys_${variable}=iface_sys_${variable}")
endforeach()
set_source_files_properties(tests/iface/rw_iface.c tests/iface/core_clock.c PROPERTIES
    COMPILE_DEFINITIONS "${iface_core_definitions}")
set_property(SOURCE tests/iface/rw_iface.c APPEND PROPERTY COMPILE_DEFINITIONS
    main=rw_iface_main "IFACE_DATA_DIR=\"\"")
target_include_directories(main PRIVATE code code/sys)
target_link_libraries(main PRIVATE rage_options rage_install rw_input rw_sound rw_renderer rw_common rw_crash
    rw_cpu_budget SDL3::SDL3 GLESv3 log android)
rw_warnings(main)
target_link_options(main PRIVATE -Wl,--no-undefined)

add_library(mwinstaller SHARED
    code/sys/android/android_installer.c
    code/sys/android/android_installer_jni.c)
target_include_directories(mwinstaller PRIVATE code code/sys)
target_link_libraries(mwinstaller PRIVATE rage_options rage_install log)
rage_release_lto(mwinstaller)
# monkeywars_glow_icon.png beside the library: apk.cmake gives it to Shimmy as the header logo and game icon.
add_dependencies(mwinstaller rage_glow_icon)
rw_warnings(mwinstaller)
target_link_options(mwinstaller PRIVATE -Wl,--no-undefined)
