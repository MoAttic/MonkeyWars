# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input, parser and lifecycle stress of code/client: the runner script and its catalog, the match spec and
# Quickmatch draw, the still capture, the video settings, the runner statistics and the update check. No display and no
# network beyond a server on the loopback address. The loopback server is POSIX sockets.
if(WIN32 OR ANDROID)
    return()
endif()

find_package(Threads REQUIRED)
set(client "${PROJECT_SOURCE_DIR}/code/client")
set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

# stress_test(<name> <unit>...): client_stress_<name> from test_<name>.c plus the listed units.
function(stress_test name)
    set(target client_stress_${name})
    add_executable(${target} test_${name}.c ${ARGN})
    rage_configure_slice_target(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rage_options Threads::Threads m)
    rw_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS unit TIMEOUT 60)
endfunction()

stress_test(runner_script "${client}/cl_runner_script.c" "${client}/cl_runner_catalog.c" "${qcommon}/com_matchspec.c")
stress_test(match "${client}/cl_runner_match.c" "${client}/cl_runner_catalog.c" "${client}/cl_quick_match.c"
    "${qcommon}/com_matchspec.c" "${qcommon}/com_rng.c")
stress_test(capture_video "${client}/cl_capture.c" "${client}/cl_resolution.c" "${client}/cl_framerate.c"
    "${client}/cl_runner_stats.c" "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c")
stress_test(update "${client}/cl_update_check.c" "${client}/cl_update_http.c")
target_link_libraries(client_stress_update PRIVATE ${RAGE_SDL_TARGET})
# The loopback server needs the POSIX socket declarations under strict C23.
target_compile_definitions(client_stress_update PRIVATE _POSIX_C_SOURCE=200809L)
