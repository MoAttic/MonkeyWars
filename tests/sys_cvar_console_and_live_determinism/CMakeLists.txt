# SPDX-License-Identifier: GPL-3.0-or-later
# Stateful invariants, hostile inputs and bit identical repeat runs of the cvar table, the console commands, the live
# apply seam, the performance log, the prepack screen and the worker pool of code/sys.
foreach(area cvars commands live_perf prepack_jobs)
    set(test sys_cvar_console_and_live_determinism_${area})
    add_executable(rw_test_${test} test_${area}.c)
    target_include_directories(rw_test_${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(rw_test_${test} PRIVATE rw_engine)
    target_compile_definitions(rw_test_${test} PRIVATE _POSIX_C_SOURCE=200809L)
    rw_warnings(rw_test_${test})
    add_test(NAME ${test} COMMAND rw_test_${test})
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
