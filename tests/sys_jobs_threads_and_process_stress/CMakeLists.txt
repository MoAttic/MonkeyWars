# SPDX-License-Identifier: GPL-3.0-or-later
# Lifecycle, concurrency and hostile input edges of code/sys: the job pool, the thread and timing primitives, the
# process, command, cvar and live helpers and the prepack screen. Every test stays in the fast unit layer.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

foreach(module jobs timing host prepack)
    set(test sys_job_edges_${module})
    add_executable(${test} test_${module}.c)
    target_include_directories(${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${test} PRIVATE _POSIX_C_SOURCE=200809L)
    target_link_libraries(${test} PRIVATE rw_engine)
    rw_warnings(${test})
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The wake test shrinks its pipe, a Linux call.
target_compile_definitions(sys_job_edges_host PRIVATE _GNU_SOURCE)
# The platform lifecycle of the tick test writes its user folders inside the build tree.
set_tests_properties(sys_job_edges_timing PROPERTIES
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/data")
