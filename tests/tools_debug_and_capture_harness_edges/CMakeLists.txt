# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases and hostile input of the capture, runner, debug and platform helper units: extreme sizes and rates, the ends
# of the integer and float ranges, truncated text, missing pointers and rapid reset cycles. No window, device or network.
if(NOT TARGET rw_engine)
    return()
endif()

foreach(name client qcommon sys)
    set(target test_harness_edges_${name})
    add_executable(${target} test_${name}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    target_compile_options(${target} PRIVATE -UNDEBUG)
    rw_warnings(${target})
    add_test(NAME harness_edges_${name} COMMAND ${target})
    set_tests_properties(harness_edges_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
