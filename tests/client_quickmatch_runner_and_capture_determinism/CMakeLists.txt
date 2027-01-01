# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the client modules: each scenario runs in two processes whose memory is filled with 0xA5 and 0x5A,
# and both must give the same digest. Fakes stand at the window, game, pad, display, disk and HTTP seams.
# The harness uses POSIX calls, so the suite is for Unix hosts.
if(NOT UNIX)
    return()
endif()

set(client "${PROJECT_SOURCE_DIR}/code/client")
set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

# client_determinism_test(<name> <source file>...): client_determinism_<name> from test_<name>.c plus the listed units.
function(client_determinism_test name)
    set(target test_client_determinism_${name})
    add_executable(${target} test_${name}.c ${ARGN})
    set_source_files_properties(test_${name}.c PROPERTIES COMPILE_DEFINITIONS _POSIX_C_SOURCE=200809L)
    rage_configure_slice_target(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rage_options)
    rw_warnings(${target})
    # Every run is one entry: each cell of each matrix under each poison byte. client_determinism_<name> compares what
    # they wrote, and a cell that is not listed here fails it. A matrix is <key>:<cells>.
    set(test client_determinism_${name})
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(matrix IN LISTS matrices_${name})
        string(REPLACE ":" ";" matrix "${matrix}")
        list(GET matrix 0 key)
        list(GET matrix 1 cells)
        math(EXPR last "${cells} - 1")
        foreach(cell RANGE ${last})
            foreach(byte 0 1)
                set(run ${test}_${key}_${cell}_${byte})
                add_test(NAME ${run} COMMAND ${target} run ${key} ${cell} ${byte} "${folder}")
                # The runs of one program share its folder, so they take turns.
                set_tests_properties(${run} PROPERTIES TIMEOUT 30 LABELS unit FIXTURES_SETUP ${test}
                    RESOURCE_LOCK ${test})
            endforeach()
        endforeach()
    endforeach()
    add_test(NAME ${test} COMMAND ${target} check "${folder}")
    set_tests_properties(${test} PROPERTIES TIMEOUT 30 LABELS unit FIXTURES_REQUIRED ${test})
endfunction()

set(matrices_quick_match scenario:16)
set(matrices_capture scenario:4)
set(matrices_display scenario:16)
set(matrices_runner scenario:16 early_close:4)
set(matrices_update_check scenario:7)

client_determinism_test(quick_match "${client}/cl_quick_match.c" "${qcommon}/com_note.c" "${qcommon}/com_rng.c")
client_determinism_test(capture "${client}/cl_capture.c" "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c")
target_link_libraries(test_client_determinism_capture PRIVATE m)
client_determinism_test(display "${client}/cl_resolution.c" "${client}/cl_framerate.c")

find_package(Threads REQUIRED)
client_determinism_test(runner "${client}/cl_runner.c" "${client}/cl_runner_catalog.c" "${client}/cl_runner_script.c"
    "${client}/cl_runner_stats.c" "${client}/cl_runner_match.c" "${qcommon}/com_matchspec.c"
    "${PROJECT_SOURCE_DIR}/code/input/in_runner.c")
# The runner takes SDL's headers and none of its code.
target_include_directories(test_client_determinism_runner PRIVATE
    "$<TARGET_PROPERTY:${RAGE_SDL_TARGET},INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(test_client_determinism_runner PRIVATE Threads::Threads m)

client_determinism_test(update_check "${client}/cl_update_check.c")
target_link_libraries(test_client_determinism_update_check PRIVATE ${RAGE_SDL_TARGET} Threads::Threads)
