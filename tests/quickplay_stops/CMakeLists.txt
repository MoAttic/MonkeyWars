# SPDX-License-Identifier: GPL-3.0-or-later
# Quickplay's range checks stop with a name instead of clamping (PORT/QUICKPLAY.H).
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageQuickplayStopTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(target test_quickplay_stops)
add_executable(${target} test_quickplay.c)
target_include_directories(${target} PRIVATE "${root}/code/game/include")
target_compile_options(${target} PRIVATE -Werror -UNDEBUG)
add_test(NAME quickplay_stops COMMAND ${target})
set_tests_properties(quickplay_stops PROPERTIES LABELS unit)
