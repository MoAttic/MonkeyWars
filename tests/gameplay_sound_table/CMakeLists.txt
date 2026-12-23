# SPDX-License-Identifier: GPL-3.0-or-later
# Gameplay sound table lookup: valid entries, null entry refusal and out of range refusal.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageGameplaySoundTableTests LANGUAGES C)
    enable_testing()
endif()
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(test_gameplay_sound_table test_gameplay_sound_table.c)
target_compile_options(test_gameplay_sound_table PRIVATE -idirafter "${root}/code/game/include")
set_target_properties(test_gameplay_sound_table PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(test_gameplay_sound_table PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME gameplay_sound_table COMMAND test_gameplay_sound_table)
set_tests_properties(gameplay_sound_table PROPERTIES LABELS unit)
