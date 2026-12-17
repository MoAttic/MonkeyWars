# SPDX-License-Identifier: GPL-3.0-or-later
# The Select Team caption is one centred overlay, so it declares no HUD anchor. The test runs the game's own team wheel
# sprite entry against a model of the HUD spans.
# TEAM_WHEEL_SOURCE names another copy of the unit, to run the test against an older object.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageTeamWheelAnchor64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT TEAM_WHEEL_SOURCE)
    set(TEAM_WHEEL_SOURCE "${root}/code/game/src/AI/CTEAMSELECT/PLAYER_RESETPLAYERFORROUND_DATA.c")
endif()
set(wheel "${TEAM_WHEEL_SOURCE}")
set_source_files_properties("${wheel}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_team_wheel_anchor64.c PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set(target test_team_wheel_anchor64)
add_executable(${target} test_team_wheel_anchor64.c "${wheel}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME team_wheel_anchor64 COMMAND ${target})
set_tests_properties(team_wheel_anchor64 PROPERTIES LABELS unit)
