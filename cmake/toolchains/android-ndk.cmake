# SPDX-License-Identifier: GPL-3.0-or-later
# Android toolchain: the NDK's own file with the alpha's defaults. Pass -DANDROID_ABI=arm64-v8a|x86_64 and set
# ANDROID_NDK_HOME (or -DANDROID_NDK=...). Android 8.0 (API 26) is the floor; GLES 3.0 is required at run time.
if(NOT DEFINED ANDROID_NDK AND DEFINED ENV{ANDROID_NDK_HOME})
    set(ANDROID_NDK "$ENV{ANDROID_NDK_HOME}")
endif()
if(NOT ANDROID_NDK)
    message(FATAL_ERROR "set ANDROID_NDK_HOME or -DANDROID_NDK")
endif()
if(NOT ANDROID_ABI)
    set(ANDROID_ABI arm64-v8a)
endif()
set(ANDROID_PLATFORM android-26 CACHE STRING "")
# armeabi-v7a in A32 (not Thumb) state: the game's register-page faults are decoded from the A32 instruction word.
set(ANDROID_ARM_MODE arm CACHE STRING "")
# SDL3 compiles its hidapi bridge as C++, so it needs the static C++ runtime.
set(ANDROID_STL c++_static CACHE STRING "")
# Android 15 devices page at 16 KiB: align every segment so the libraries load there.
include("${ANDROID_NDK}/build/cmake/android.toolchain.cmake")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ANDROID_NDK)
string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,-z,max-page-size=16384")
