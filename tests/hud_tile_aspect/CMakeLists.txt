# SPDX-License-Identifier: GPL-3.0-or-later
# HUD tiles and digits keep square pixels on a wide target. Header only, so it builds for
# the 64 bit and the 32 bit lockstep alike.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageHudTileAspectTests LANGUAGES C)
    enable_testing()
endif()
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(test_hud_tile_aspect test_hud_tile_aspect.c)
target_compile_options(test_hud_tile_aspect PRIVATE -idirafter "${root}/code/game/include")
include("${root}/cmake/test_source_tree.cmake")
rage_reads_source_tree(test_hud_tile_aspect)
set_target_properties(test_hud_tile_aspect PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(test_hud_tile_aspect PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(test_hud_tile_aspect PRIVATE m)
add_test(NAME hud_tile_aspect COMMAND test_hud_tile_aspect)
set_tests_properties(hud_tile_aspect PROPERTIES LABELS unit)
