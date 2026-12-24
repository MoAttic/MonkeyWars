# SPDX-License-Identifier: GPL-3.0-or-later
# The match seed over the real random layers (com_rng.c) and the real Quickmatch draw.
if(NOT TARGET motech_core)
    return()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(target test_rng_seed)
add_executable(${target} test_rng_seed.c "${root}/code/qcommon/com_rng.c" "${root}/code/client/cl_quick_match.c")
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_link_libraries(${target} PRIVATE motech_core)
target_compile_options(${target} PRIVATE -Werror -UNDEBUG)
add_test(NAME rng_seed COMMAND ${target})
set_tests_properties(rng_seed PROPERTIES LABELS unit TIMEOUT 10)
