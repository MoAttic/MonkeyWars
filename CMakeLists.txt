# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
# FetchContent populates in this configure run, not in one nested configure+build per dependency (seven of them:
# about a third of a fresh tree configure CPU). CMake before 3.30 has no such mode and keeps the sub-build.
if(POLICY CMP0168)
    cmake_policy(SET CMP0168 NEW)
endif()
option(RAGE_DEBUG_SWITCHES "Enable diagnostic environment switches" OFF)
option(RAGE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
option(RAGE_THREAD_SANITIZER "Build everything, dependencies too, with the thread sanitizer" OFF)
option(RAGE_ANDROID "Build the Android alpha shell library" OFF)
set(RAGE_GPU "" CACHE STRING "GPU device of the game: sdl, gles3 or gles2, empty for the one of the platform")
set(RAGE_DECOMP_ROM "" CACHE FILEPATH "Optional user ROM for the importer and scenario runner checks")
set(RAGE_RUN_ROOT "" CACHE PATH "Folder of the shared read only packs and run folders, required with RAGE_DECOMP_ROM")
include(cmake/source_view.cmake)
project(MonkeyWars VERSION 1.1.0 LANGUAGES C CXX)
# One LLVM major builds every platform: Linux, Windows (mingw-w64 runtime) and Android (NDK sysroot). No other compiler
# family and no other Clang major is accepted. tools/ci/install-llvm.sh, CMakePresets.json and the toolchain files name it too.
set(RAGE_REQUIRED_CLANG_MAJOR 23)
foreach(rage_lang C CXX)
    set(rage_compiler_id "${CMAKE_${rage_lang}_COMPILER_ID}")
    string(REGEX MATCH "^[0-9]+" rage_compiler_major "${CMAKE_${rage_lang}_COMPILER_VERSION}")
    if(NOT rage_compiler_id STREQUAL "Clang" OR NOT rage_compiler_major STREQUAL RAGE_REQUIRED_CLANG_MAJOR)
        message(FATAL_ERROR "MonkeyWars builds only with Clang ${RAGE_REQUIRED_CLANG_MAJOR}: the ${rage_lang} compiler "
            "${CMAKE_${rage_lang}_COMPILER} is ${rage_compiler_id} ${CMAKE_${rage_lang}_COMPILER_VERSION}. "
            "Run tools/ci/install-llvm.sh and put /usr/lib/llvm-${RAGE_REQUIRED_CLANG_MAJOR}/bin first on PATH.")
    endif()
endforeach()
include(cmake/linker.cmake)
# A lock or an atomic of a dependency that is not instrumented hides the order it makes, and every use of it would read as
# a race. So the flag reaches every target, the pinned sources included.
if(RAGE_THREAD_SANITIZER)
    if(RAGE_SANITIZERS)
        message(FATAL_ERROR "RAGE_THREAD_SANITIZER and RAGE_SANITIZERS cannot share a program: use two build trees")
    endif()
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # 32-bit Linux needs 64-bit file offsets in every target, third-party code included.
    string(APPEND CMAKE_C_FLAGS " -D_FILE_OFFSET_BITS=64")
    string(APPEND CMAKE_CXX_FLAGS " -D_FILE_OFFSET_BITS=64")
endif()
# Empty since the v1.0.0 release: builds after a release tag read <version>+<count>.g<sha7> and rank above it.
set(RAGE_VERSION_PRERELEASE "")
set(RAGE_VERSION "${PROJECT_VERSION}")
if(RAGE_VERSION_PRERELEASE)
    string(APPEND RAGE_VERSION "-${RAGE_VERSION_PRERELEASE}")
endif()
if(CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT MSVC)
    # Include the real roots for builds reached through symlinks. The build
    # maps come last so they win for builds nested under the source root.
    # A compiler cache names the sources from the build directory (base_dir), so that form maps to the same place.
    # It comes first: every map below is the more specific one.
    cmake_path(RELATIVE_PATH CMAKE_SOURCE_DIR BASE_DIRECTORY "${CMAKE_BINARY_DIR}" OUTPUT_VARIABLE rage_relative_source)
    set(rage_release_path_maps "-ffile-prefix-map=${rage_relative_source}=/src/monkeywars")
    foreach(kind SOURCE BINARY)
        set(root "${CMAKE_${kind}_DIR}")
        file(REAL_PATH "${root}" physical_root)
        set(roots "${root}" "${physical_root}")
        list(REMOVE_DUPLICATES roots)
        if(kind STREQUAL "SOURCE")
            foreach(path IN LISTS roots)
                list(APPEND rage_release_path_maps "-ffile-prefix-map=${path}=/src/monkeywars")
            endforeach()
        else()
            # Map binary-dir files to build-dir-relative paths so a compiler cache (base_dir
            # relativization) and a build without one emit identical __FILE__ strings.
            foreach(path IN LISTS roots)
                list(APPEND rage_release_path_maps "-ffile-prefix-map=${path}=.")
                list(APPEND rage_release_path_maps "-ffile-prefix-map=${path}/=")
            endforeach()
        endif()
    endforeach()
    list(APPEND rage_release_path_maps ${RAGE_SOURCE_VIEW_MAPS})
    foreach(map IN LISTS rage_release_path_maps)
        add_compile_options("$<$<COMPILE_LANG_AND_ID:C,GNU,Clang,AppleClang>:${map}>"
                            "$<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang,AppleClang>:${map}>")
    endforeach()
endif()
include(CTest)
# The test layers (slow tests leave unit) apply after every add_test, at the end of this directory.
cmake_language(DEFER CALL include "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_layers.cmake")
include(FetchContent)
include(cmake/gpu.cmake)
include(cmake/build_env.cmake)
include(cmake/deps.cmake)
# The directory of the manifest that holds the install facts and the dump table (cmake/install.cmake reads it).
set(RAGE_PORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/code/sys")
include(cmake/profile.cmake)
include(cmake/warnings.cmake)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT TARGET SDL3::SDL3 AND NOT TARGET SDL3::SDL3-static)
    include(cmake/sdl3.cmake)
endif()
if(RAGE_ANDROID)
    # The one SDL is the shared libSDL3.so the activity loads.
    set(RAGE_SDL_TARGET SDL3::SDL3)
else()
    set(RAGE_SDL_TARGET SDL3::SDL3-static)
endif()
if(BUILD_TESTING)
    set(RAGE_INSTALL_TEST_DEFAULT ON)
else()
    set(RAGE_INSTALL_TEST_DEFAULT OFF)
endif()
option(RAGE_INSTALL_TEST "Also build the installer test variants (fixture dump rows and test hooks)"
    ${RAGE_INSTALL_TEST_DEFAULT})
# MoTech is the engine core: its targets exist before the installer and every slice.
include(cmake/motech.cmake)
include(cmake/safety.cmake)
include(cmake/fighter.cmake)
include(cmake/install.cmake)

# Every target created from here on is C23, so nullptr and constexpr compile in each test and tool target too.
set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# The mesh shaders, compiled from shared bodies via cmake/shaders.cmake.
include(cmake/shaders.cmake)
include(cmake/overlays.cmake)

# The gate trees link some 800 programs on a shared disk, and full debug information was half of those bytes. Line tables,
# compressed, still give the file and line of a sanitizer or crash trace. Shipped builds leave the option off.
option(RAGE_SMALL_DEBUG_INFO "Release debug information as compressed line tables only, for the gate trees" OFF)
if(RAGE_SMALL_DEBUG_INFO AND NOT MSVC)
    set(RAGE_DEBUG_INFO_FLAG -gline-tables-only)
    add_link_options(LINKER:--compress-debug-sections=zstd)
else()
    set(RAGE_DEBUG_INFO_FLAG -g)
endif()

add_library(rage_options INTERFACE)
target_compile_features(rage_options INTERFACE c_std_23)
if(NOT MSVC)
    target_compile_options(rage_options INTERFACE $<$<CONFIG:Release>:${RAGE_DEBUG_INFO_FLAG}>)
endif()
if(RAGE_SANITIZERS AND NOT MSVC)
    target_compile_options(rage_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie)
    target_link_options(rage_options INTERFACE -fsanitize=address,undefined -no-pie)
endif()
if(RAGE_DEBUG_SWITCHES)
    target_compile_definitions(rage_options INTERFACE RAGE_DEBUG_SWITCHES=1)
endif()
if(RAGE_GPU STREQUAL "gles2")
    target_compile_definitions(rage_options INTERFACE RAGE_TINY=1)
endif()

include(cmake/slices.cmake)
rage_define_slices(${RAGE_SDL_TARGET})
foreach(slice rw_sys rw_assets rw_renderer rw_ui rw_input rw_audio rw_game rw_level rw_fighter rw_trials rw_modes rw_net)
    target_link_libraries(${slice} PUBLIC rage_options)
endforeach()
# stb_vorbis decodes the Ogg audio of mod packs (code/qcommon/pack_mods.c). It is a third party file, so the strict
# warning gate leaves its warnings alone.
rage_dep(lus_stb https://github.com/nothings/stb.git 0bc88af4de5fb022db643c2d8e549a0927749354
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR fetch-only)
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
FetchContent_MakeAvailable(lus_stb)
unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
add_library(rage_mod_vorbis STATIC "${lus_stb_SOURCE_DIR}/stb_vorbis.c")
target_compile_definitions(rage_mod_vorbis PRIVATE STB_VORBIS_NO_STDIO)
target_include_directories(rage_mod_vorbis SYSTEM PUBLIC "${lus_stb_SOURCE_DIR}")
set_target_properties(rage_mod_vorbis PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
target_link_libraries(rw_assets PUBLIC rage_mod_vorbis)
if(UNIX)
    foreach(slice rw_sys rw_renderer rw_audio rw_game rw_level rw_fighter)
        target_link_libraries(${slice} PUBLIC m)
    endforeach()
endif()
include(cmake/game.cmake)
include(cmake/server.cmake)

if(RAGE_ANDROID)
    include(packaging/android/android.cmake)
    return()
endif()

# A fuzz tree (MOTECH_FUZZ) builds the fuzz programs and no test.
if(MOTECH_FUZZ)
    add_subdirectory(tests/fuzz)
    return()
endif()

if(BUILD_TESTING)
    include(cmake/test_source_tree.cmake)
    include(cmake/test_discovery.cmake)
    include(cmake/sys_tests.cmake)
    include(cmake/tool_tests.cmake)
    add_subdirectory(packaging/native/tests)
    add_subdirectory(code/game/src/ENGINE/CACHE/tests)
    add_subdirectory(code/game/src/ENGINE/GEOMETRY/tests)
    add_subdirectory(code/game/src/ENGINE/RUMBLE/tests)
    add_subdirectory(code/game/src/FIGHTER/tests)
    add_subdirectory(code/game/src/ENGINE/SCENE/tests)
    add_subdirectory(code/game/src/WEAPONS/TESTS)
    rw_discover_tests()
    rw_discover_suites()
    rw_discover_loose_tests()
    rw_discover_folder_tests()
    rw_discover_e2e()
    # Last: it reads every test program declared above.
    add_subdirectory(cmake/shared_units)
endif()
