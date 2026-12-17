# SPDX-License-Identifier: GPL-3.0-or-later
# Skipping the boot intro must clear the texture effect the data section starts with, so a character preview drawn on Create Match
# Character Select does not recolour every CI palette to green noise.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageSkipIntroEffectGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(mode "${root}/code/game/src/ENGINE/SETN64/SETN64_UPDATEGAMEMODE.c")
set_source_files_properties("${mode}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_skip_intro_effect_guest64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set(target test_skip_intro_effect_guest64)
add_executable(${target} test_skip_intro_effect_guest64.c "${mode}" "${root}/code/renderer/r_interp.c")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
target_link_libraries(${target} PRIVATE m)
add_test(NAME skip_intro_effect_guest64 COMMAND ${target})
set_tests_properties(skip_intro_effect_guest64 PROPERTIES LABELS unit)
