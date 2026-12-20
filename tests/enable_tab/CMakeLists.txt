# SPDX-License-Identifier: GPL-3.0-or-later
# Proves ENABLE ALL CHEATS and ENABLE ALL UNLOCKS expose every cheat option and unlock while leaving saves untouched.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageEnableTabTests LANGUAGES C)
    enable_testing()
endif()
if(NOT ENABLE_TAB_BITS)
    set(ENABLE_TAB_BITS 64)
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_src "${root}/code/game/src")
set(game_files
    "${game_src}/MENU/EXTRAOPTIONS/MENU_REFRESHEXTRAOPTIONLOCKS.c"
    "${game_src}/MENU/ITEMS/OPTION/OPTION.c"
    "${game_src}/MENU/OPTION/MENU_UPDATEUNLOCKEDOPTIONLABEL.c"
    "${game_src}/MENU/ENCODED/ENCODED_FINDUNLOCKEDLEVEL.c"
    "${game_src}/AI/PLAYERPROFILE/PLAYERPROFILE.c"
    "${game_src}/MENU/CHARACTER_UNLOCKS/CHARACTER_UNLOCKS.c"
    "${game_src}/FRONTEND/RESULTS/RESULTS_RENDERRESULTSOPTIONSPREVIEW.c"
    "${game_src}/ENGINE/DEFS/DEFS.c"
)
set_source_files_properties(${game_files} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include;${root}/code"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_enable_tab.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_enable_tab_${ENABLE_TAB_BITS})
add_executable(${target} test_enable_tab.c ${game_files})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot" "${root}/code")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(${target} PRIVATE -Wl,--gc-sections)
if(ENABLE_TAB_BITS EQUAL 32)
    target_compile_options(${target} PRIVATE -m32)
    target_link_options(${target} PRIVATE -m32)
elseif(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    set_property(SOURCE ${game_files} APPEND PROPERTY COMPILE_OPTIONS "-fno-sanitize=bounds")
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME enable_tab_${ENABLE_TAB_BITS} COMMAND ${target})
set_tests_properties(enable_tab_${ENABLE_TAB_BITS} PROPERTIES LABELS unit)
