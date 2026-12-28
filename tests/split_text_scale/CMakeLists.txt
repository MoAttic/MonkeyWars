# SPDX-License-Identifier: GPL-3.0-or-later
# Split screen text keeps the full screen glyph aspect. Header only, so it builds for
# the 64 bit and the 32 bit lockstep alike.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageSplitTextScaleTests LANGUAGES C)
    enable_testing()
endif()
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(test_split_text_scale test_split_text_scale.c)
target_compile_options(test_split_text_scale PRIVATE -idirafter "${root}/code/game/include")
include("${root}/cmake/test_source_tree.cmake")
rage_reads_source_tree(test_split_text_scale)
set_target_properties(test_split_text_scale PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(test_split_text_scale PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(test_split_text_scale PRIVATE m)
add_test(NAME split_text_scale COMMAND test_split_text_scale)
set_tests_properties(split_text_scale PROPERTIES LABELS unit)
