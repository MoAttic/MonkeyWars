# SPDX-License-Identifier: GPL-3.0-or-later
# The HUD scale factors are written against the reference size. Header only, so it
# builds for the 64 bit and the 32 bit lockstep alike.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageHudReferenceTests LANGUAGES C)
    enable_testing()
endif()
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(test_hud_reference test_hud_reference.c)
target_compile_options(test_hud_reference PRIVATE -idirafter "${root}/code/game/include")
include("${root}/cmake/test_source_tree.cmake")
rage_reads_source_tree(test_hud_reference)
set_target_properties(test_hud_reference PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(test_hud_reference PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME hud_reference COMMAND test_hud_reference)
set_tests_properties(hud_reference PROPERTIES LABELS unit)
