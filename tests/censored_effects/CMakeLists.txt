# SPDX-License-Identifier: GPL-3.0-or-later
# The censored effect ids are named once in PORT/CENSORED_EFFECTS.H and read from there.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCensoredEffectsTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(target test_censored_effects)
add_executable(${target} test_censored_effects.c)
target_include_directories(${target} PRIVATE "${root}/code/game/include")
target_compile_options(${target} PRIVATE -Werror -UNDEBUG)
add_test(NAME censored_effects COMMAND ${target})
set_tests_properties(censored_effects PROPERTIES LABELS unit)
