# SPDX-License-Identifier: GPL-3.0-or-later
# Regression test for 64 bit guest pointer reads in Scene_ShowResultsGoal and Results_UpdateResultsHeading (US and EU).
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageResultsGoalGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(scene_src "${root}/code/game/src/ENGINE/SCENE/SCENE_SAMPLEVOLUMELIGHTING.c")
set(heading_src "${root}/code/game/src/FRONTEND/RESULTS/RESULTS_UPDATERESULTSHEADING.c")
set(achieve_src "${root}/code/game/src/ACHIEVE/RESULTS/ACHIEVE_CREATERESULTSSCREEN.c")

set_source_files_properties("${scene_src}" "${heading_src}" "${achieve_src}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;$<$<C_COMPILER_ID:GNU>:-Wno-discarded-array-qualifiers;-Wno-stringop-overflow>;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_results_goal_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")

set(target_us test_results_goal_guest64)
add_executable(${target_us} test_results_goal_guest64.c "${scene_src}" "${heading_src}" "${achieve_src}")
target_include_directories(${target_us} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target_us} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target_us} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target_us} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target_us} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target_us} PRIVATE -Wl,--gc-sections)
add_test(NAME results_goal_guest64 COMMAND ${target_us})
set_tests_properties(results_goal_guest64 PROPERTIES LABELS unit)

set(target_eu test_results_goal_eu_guest64)
add_executable(${target_eu} test_results_goal_guest64.c "${scene_src}" "${heading_src}" "${achieve_src}")
target_include_directories(${target_eu} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target_eu} PRIVATE NON_MATCHING VERSION_EU _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target_eu} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target_eu} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target_eu} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target_eu} PRIVATE -Wl,--gc-sections)
add_test(NAME results_goal_eu_guest64 COMMAND ${target_eu})
set_tests_properties(results_goal_eu_guest64 PROPERTIES LABELS unit)
