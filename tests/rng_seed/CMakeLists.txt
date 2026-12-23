# SPDX-License-Identifier: GPL-3.0-or-later
# The match seed over the real game generators (GRAPHU64_BUILDLOOKATMATRIX.c) and the real Quickmatch draw.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageRngSeedTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(generators "${root}/code/game/src/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c")
set_source_files_properties("${generators}" PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(test_rng_seed.c PROPERTIES COMPILE_OPTIONS "-Werror")
set(target test_rng_seed)
add_executable(${target} test_rng_seed.c "${generators}" "${root}/code/client/cl_quick_match.c")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the generators of the game unit are linked: the rest of it is dropped with the sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME rng_seed COMMAND ${target})
set_tests_properties(rng_seed PROPERTIES LABELS unit TIMEOUT 10)
