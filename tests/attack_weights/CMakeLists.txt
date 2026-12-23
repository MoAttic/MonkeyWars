# SPDX-License-Identifier: GPL-3.0-or-later
# The weighted attack choice (ATTACK.c + RESELECT.c) reads the actor definition through a native pointer. The test places
# the definition above the 4 GiB line with mmap, so it runs on Linux.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageAttackWeightsTests LANGUAGES C)
    enable_testing()
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(attack "${root}/code/game/src/AI/NAV/ATTACK/ATTACK.c")
set(reselect "${root}/code/game/src/AI/NAV/RESELECT/RESELECT.c")
set_source_files_properties("${attack}" "${reselect}" PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(test_attack_weights.c PROPERTIES COMPILE_OPTIONS "-Werror")
set(target test_attack_weights)
add_executable(${target} test_attack_weights.c "${attack}" "${reselect}")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _GNU_SOURCE)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME attack_weights COMMAND ${target})
set_tests_properties(attack_weights PROPERTIES LABELS unit TIMEOUT 10)
