# SPDX-License-Identifier: GPL-3.0-or-later
# Weapon wheel (CONTPAD.c + CTEAMSELECT.c), Dpad weapon cycling and the mouse look of a held view (in_look.c) unit test.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageWeaponWheelTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(contpad "${root}/code/game/src/ENGINE/CONTPAD/CONTPAD.c")
set(teamselect "${root}/code/game/src/AI/CTEAMSELECT/CTEAMSELECT.c")
set_source_files_properties("${contpad}" "${teamselect}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w")
set_source_files_properties(test_weapon_wheel.c PROPERTIES COMPILE_OPTIONS "-Werror")
set(target test_weapon_wheel)
add_executable(${target} test_weapon_wheel.c "${contpad}" "${teamselect}" "${root}/code/input/in_look.c")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/code/game/src/ENGINE/CONTPAD")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${target} PRIVATE motech_core motech_render motech_look rw_modes Threads::Threads m)
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME weapon_wheel COMMAND ${target})
set_tests_properties(weapon_wheel PROPERTIES LABELS unit)
