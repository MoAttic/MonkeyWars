# SPDX-License-Identifier: GPL-3.0-or-later
# Regression test for 64 bit Create Match score limit and owner 17 results screen confirmation and CONTINUE transition.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCreateMatchResultsGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(player_score "${root}/code/game/src/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c")
set(match_reason "${root}/code/game/src/FRONTEND/MATCH_REASON/MATCH_REASON.c")
set(results_action "${root}/code/game/src/FRONTEND/RESULTS/FRONTEND_ACTIVATERESULTSACTION.c")
set(menu_image "${root}/code/game/src/FRONTEND/MENUIMAGE/MENUIMAGE.c")

set_source_files_properties("${player_score}" "${match_reason}" "${results_action}" "${menu_image}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_creatematch_results_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")

set(target test_creatematch_results_guest64)
add_executable(${target}
    test_creatematch_results_guest64.c
    "${player_score}"
    "${match_reason}"
    "${results_action}"
    "${menu_image}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME creatematch_results_guest64 COMMAND ${target})
set_tests_properties(creatematch_results_guest64 PROPERTIES LABELS unit)
