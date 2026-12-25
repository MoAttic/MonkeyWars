# SPDX-License-Identifier: GPL-3.0-or-later
# Android toolchain: Clang 23 and lld 23 (the same LLVM release as Linux and Windows, tools/ci/install-llvm.sh) against the
# Android NDK r29 (29.0.14206865) sysroot, the way cmake/toolchains/mingw-w64-x86_64.cmake builds against the mingw-w64
# runtime. The NDK contributes its sysroot (bionic headers, libc++, libs) and the Android compiler runtime libraries only:
# its bundled Clang, host GCC and any other LLVM are never used. Pass -DANDROID_ABI=arm64-v8a|armeabi-v7a|x86_64|x86 and set
# ANDROID_NDK_HOME (or -DANDROID_NDK=...). Android 8.0 (API 26) is the floor; GLES 3.0 is required at run time.
set(RAGE_ANDROID_NDK_REVISION 29.0.14206865)
set(RAGE_ANDROID_LLVM_MAJOR 23)
if(NOT DEFINED ANDROID_NDK AND DEFINED ENV{ANDROID_NDK_HOME})
    set(ANDROID_NDK "$ENV{ANDROID_NDK_HOME}")
endif()
if(NOT ANDROID_NDK)
    message(FATAL_ERROR "set ANDROID_NDK_HOME or -DANDROID_NDK")
endif()
file(READ "${ANDROID_NDK}/source.properties" rage_ndk_properties)
if(NOT rage_ndk_properties MATCHES "Pkg\\.Revision = ${RAGE_ANDROID_NDK_REVISION}\n")
    message(FATAL_ERROR "Android builds need NDK ${RAGE_ANDROID_NDK_REVISION}: ${ANDROID_NDK} is another revision")
endif()
if(NOT ANDROID_ABI)
    set(ANDROID_ABI arm64-v8a)
endif()
# The compiler is the LLVM release on PATH (or beside RAGE_LLVM_BIN_DIR), never the NDK's bundled one.
find_program(rage_android_clang NAMES clang-${RAGE_ANDROID_LLVM_MAJOR} clang HINTS "${RAGE_LLVM_BIN_DIR}"
    "/usr/lib/llvm-${RAGE_ANDROID_LLVM_MAJOR}/bin" NO_CACHE)
find_program(rage_android_clangxx NAMES clang++-${RAGE_ANDROID_LLVM_MAJOR} clang++ HINTS "${RAGE_LLVM_BIN_DIR}"
    "/usr/lib/llvm-${RAGE_ANDROID_LLVM_MAJOR}/bin" NO_CACHE)
find_program(rage_android_ar NAMES llvm-ar-${RAGE_ANDROID_LLVM_MAJOR} llvm-ar HINTS "${RAGE_LLVM_BIN_DIR}"
    "/usr/lib/llvm-${RAGE_ANDROID_LLVM_MAJOR}/bin" NO_CACHE)
find_program(rage_android_ranlib NAMES llvm-ranlib-${RAGE_ANDROID_LLVM_MAJOR} llvm-ranlib HINTS "${RAGE_LLVM_BIN_DIR}"
    "/usr/lib/llvm-${RAGE_ANDROID_LLVM_MAJOR}/bin" NO_CACHE)
if(NOT rage_android_clang OR NOT rage_android_clangxx OR NOT rage_android_ar OR NOT rage_android_ranlib)
    message(FATAL_ERROR "Android builds need clang, clang++, llvm-ar and llvm-ranlib ${RAGE_ANDROID_LLVM_MAJOR} (tools/ci/install-llvm.sh)")
endif()
set(CMAKE_C_COMPILER "${rage_android_clang}")
set(CMAKE_CXX_COMPILER "${rage_android_clangxx}")
set(CMAKE_AR "${rage_android_ar}" CACHE FILEPATH "")
set(CMAKE_RANLIB "${rage_android_ranlib}" CACHE FILEPATH "")
# Clang 23 finds its own headers in its resource directory, which has no Android runtime libraries. This overlay keeps
# Clang 23's headers and takes the NDK's libclang_rt (builtins) for the target.
set(rage_ndk_prebuilt "${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64")
file(GLOB rage_ndk_resource_lib "${rage_ndk_prebuilt}/lib/clang/*/lib")
list(LENGTH rage_ndk_resource_lib rage_ndk_resource_lib_count)
if(NOT rage_ndk_resource_lib_count EQUAL 1 OR NOT IS_DIRECTORY "${rage_ndk_resource_lib}")
    message(FATAL_ERROR "need one directory ${rage_ndk_prebuilt}/lib/clang/*/lib, found: '${rage_ndk_resource_lib}'")
endif()
execute_process(COMMAND "${rage_android_clang}" -print-resource-dir OUTPUT_VARIABLE rage_llvm_resource
    OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE rage_llvm_resource_result)
if(NOT rage_llvm_resource_result EQUAL 0 OR NOT IS_DIRECTORY "${rage_llvm_resource}/include")
    message(FATAL_ERROR "${rage_android_clang} -print-resource-dir gave no headers: result "
        "'${rage_llvm_resource_result}', directory '${rage_llvm_resource}'")
endif()
set(rage_android_resource "${CMAKE_BINARY_DIR}/android-clang-resource")
file(MAKE_DIRECTORY "${rage_android_resource}")
file(CREATE_LINK "${rage_llvm_resource}/include" "${rage_android_resource}/include" SYMBOLIC)
file(CREATE_LINK "${rage_ndk_resource_lib}" "${rage_android_resource}/lib" SYMBOLIC)
set(ANDROID_PLATFORM android-26 CACHE STRING "")
# armeabi-v7a in A32 (not Thumb) state: the game's register-page faults are decoded from the A32 instruction word.
set(ANDROID_ARM_MODE arm CACHE STRING "")
# SDL3 compiles its hidapi bridge as C++, so it needs the static C++ runtime.
set(ANDROID_STL c++_static CACHE STRING "")
include("${ANDROID_NDK}/build/cmake/android.toolchain.cmake")
# The NDK's own Clang defaults to compiler-rt, libunwind and libc++; Clang 23 defaults to the host's libgcc, so say it.
# Only the link names the overlay: a compile flag with a build tree path would key every ccache entry to that tree.
set(rage_android_driver "-resource-dir=\"${rage_android_resource}\" --rtlib=compiler-rt --unwindlib=libunwind -fuse-ld=lld -Qunused-arguments")
string(APPEND CMAKE_C_FLAGS " -Qunused-arguments")
string(APPEND CMAKE_CXX_FLAGS " -Qunused-arguments -stdlib=libc++")
string(APPEND CMAKE_EXE_LINKER_FLAGS " ${rage_android_driver}")
string(APPEND CMAKE_SHARED_LINKER_FLAGS " ${rage_android_driver}")
string(APPEND CMAKE_MODULE_LINKER_FLAGS " ${rage_android_driver}")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ANDROID_NDK RAGE_LLVM_BIN_DIR)
# Android 15 devices page at 16 KiB: align every segment so the libraries load there.
string(APPEND CMAKE_SHARED_LINKER_FLAGS " -Wl,-z,max-page-size=16384")
