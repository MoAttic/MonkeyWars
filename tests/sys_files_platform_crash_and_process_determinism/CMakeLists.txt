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
# The sleep is tested on a clock and a wait of the test (test_wake.c).
target_link_options(${target} PRIVATE "LINKER:--wrap=SDL_GetTicksNS" "LINKER:--wrap=ppoll")

foreach(scenario files core ticks wake crash)
    set(name sys_determinism_${scenario})
    set(digests "${CMAKE_CURRENT_BINARY_DIR}/${scenario}.a5" "${CMAKE_CURRENT_BINARY_DIR}/${scenario}.5a")
    foreach(index 0 1)
        set(bytes 0xA5 0x5A)
        list(GET bytes ${index} byte)
        list(GET digests ${index} digest)
        add_test(NAME ${name}_run${index} COMMAND ${target} ${scenario} run ${byte} "${digest}")
        # The core scenario asks for an impossible allocation, which must answer NULL under the sanitizer too.
        set_tests_properties(${name}_run${index} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${name}
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=1:allocator_may_return_null=1;UBSAN_OPTIONS=halt_on_error=1")
    endforeach()
    add_test(NAME ${name} COMMAND ${target} ${scenario} check ${digests})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${name})
endforeach()
