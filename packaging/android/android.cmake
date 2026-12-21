# SPDX-License-Identifier: GPL-3.0-or-later
# Android shell and standalone installer native libraries, included from the top CMakeLists (RAGE_ANDROID=ON) once
# the engine libraries exist.
#   - main (libmain.so): the game library Shimmy's SDL game Activity loads next to libSDL3.so.
#     The platform seam is the desktop Sys_* layer. code/sys/sys_video.c is the one video body, and its GPU device is
#     code/sys/sys_gpu_gles3.c (OpenGL ES 3.0) in place of code/sys/sys_gpu_sdl.c (SDL_GPU), over the shared shader
#     bodies cmake/shaders.cmake embeds as text. The r_smp render thread takes the GL context through the device's
#     bind_thread, so r_smp 1 runs here as it does on the desktop.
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
# The library already exists (cmake/game.cmake builds the game and every slice into it) and the shell's sources join it;
# the game starts from android_entry.c's main() (Android_RunGame, android_game.c), which boots Sys_Main from the packs the
# first-run setup extracted. The OpenGL ES device (sys_gpu_gles3.c) is a unit of rw_renderer.
target_sources(main PRIVATE code/sys/android/android_game.c code/sys/android/android_entry.c)
target_include_directories(main PRIVATE code code/sys)
target_link_libraries(main PRIVATE GLESv3 log android)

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
