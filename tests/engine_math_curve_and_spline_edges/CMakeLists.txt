# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases and hostile inputs of the engine math, list, bit, curve and spline units, over the real game libraries.
if(NOT TARGET rw_engine)
    return()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

function(engine_edges_test name)
    set(target test_engine_edges_${name})
    add_executable(${target} test_${name}.c)
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -UNDEBUG -fno-strict-aliasing
        -idirafter "${root}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    add_test(NAME engine_edges_${name} COMMAND ${target})
    set_tests_properties(engine_edges_${name} PROPERTIES LABELS unit TIMEOUT 30)
endfunction()

engine_edges_test(vectors)
engine_edges_test(matrices)
engine_edges_test(curve_spline)
engine_edges_test(lists_bits_rng)
# The spline builder takes its scratch arrays from the resource cache. The test hands out exact sized heap blocks.
target_link_options(test_engine_edges_curve_spline PRIVATE
    -Wl,--wrap=Cache_AllocateMemory,--wrap=Cache_FreeMemory)
