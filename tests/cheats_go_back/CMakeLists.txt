# SPDX-License-Identifier: GPL-3.0-or-later
# Cheats (Screen 28) GO BACK and Back-key return across all five ROM versions (US, US-REV1, EU, EU-X, DE):
# clicking GO BACK or pressing Back plays the canonical panel close fade and returns to the parent screen
# (Options / Game Options) instead of jumping straight to Main Menu.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCheatsGoBackTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_sources
    "${root}/code/game/src/MENU/EXTRAOPTIONS/MENU_UPDATEEXTRAOPTIONSMENU.c"
    "${root}/code/game/src/MENU/EXTRAOPTIONS/MENU_HANDLEEXTRAOPTIONSCHOICE.c"
    "${root}/code/game/src/MENU/EXTRAOPTIONS/MENU_CONFIRMEXTRAOPTIONS.c"
    "${root}/code/game/src/MENU/MENU/MENU.c")

set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_cheats_go_back.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")

foreach(ver IN ITEMS US US_REV1 EU EU_X DE)
    string(TOLOWER "${ver}" ver_lower)
    set(target "test_cheats_go_back_${ver_lower}")
    add_executable(${target} test_cheats_go_back.c ${game_sources})
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
    target_compile_definitions(${target} PRIVATE
        NON_MATCHING "VERSION_${ver}" _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        -Werror -UNDEBUG -idirafter "${root}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
    add_test(NAME "cheats_go_back_${ver_lower}" COMMAND ${target})
    set_tests_properties("cheats_go_back_${ver_lower}" PROPERTIES LABELS unit)
endforeach()
