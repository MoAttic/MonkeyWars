# SPDX-License-Identifier: GPL-3.0-or-later
# Regression test for 64-bit host pointer preservation across weapon wheel drawing,
# team wheel drawing, and pickup collection checks.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageQuickmatchGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(cteamselect "${root}/code/game/src/AI/CTEAMSELECT/CTEAMSELECT.c")
set(teamwheel "${root}/code/game/src/AI/CTEAMSELECT/PLAYER_RESETPLAYERFORROUND_DATA.c")
set(pickup "${root}/code/game/src/PICKUP/PICKUP_CANCOLLECT.c")

foreach(f IN LISTS cteamselect teamwheel pickup)
    set_source_files_properties("${f}" PROPERTIES
        INCLUDE_DIRECTORIES "${root}/code/game/include"
        COMPILE_OPTIONS "-std=gnu89;-Wno-error;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
endforeach()
set_source_files_properties(test_quickmatch_guest64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")

set(target test_quickmatch_guest64)
add_executable(${target}
    test_quickmatch_guest64.c
    "${cteamselect}"
    "${teamwheel}"
    "${pickup}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME quickmatch_guest64 COMMAND ${target})
set_tests_properties(quickmatch_guest64 PROPERTIES LABELS unit)
