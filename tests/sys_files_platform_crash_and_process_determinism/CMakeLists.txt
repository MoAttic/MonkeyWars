# SPDX-License-Identifier: GPL-3.0-or-later
# Bit identical digests of the sys layer across fresh processes with differently poisoned memory: files and paths, core and
# noise seed, the quit wake and command line, and the crash report text. No display is needed.
if(NOT TARGET rw_engine OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(target test_sys_determinism)
add_executable(${target} test_main.c test_harness.c test_files.c test_core.c test_wake.c test_crash.c)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
target_link_libraries(${target} PRIVATE rw_engine)
rw_warnings(${target})

foreach(scenario files core ticks wake crash)
    add_test(NAME sys_determinism_${scenario} COMMAND ${target} ${scenario})
    # The core scenario asks for an impossible allocation, which must answer NULL under the sanitizer too.
    set_tests_properties(sys_determinism_${scenario} PROPERTIES LABELS unit TIMEOUT 10
        ENVIRONMENT "ASAN_OPTIONS=detect_leaks=1:allocator_may_return_null=1;UBSAN_OPTIONS=halt_on_error=1")
endforeach()
