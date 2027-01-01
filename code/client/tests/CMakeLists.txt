# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the client settings modules: window resolution, frame rate, Quickmatch draw and update check.
# cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit. Each test builds
# from the units it names, over the real MoTech engine libraries, with fakes at the window, display, disk and HTTP seams.

# client_test(<name> <source file>...): client_test_<name> from test_<name>.c plus the listed units.
function(client_test name)
    add_executable(client_test_${name} test_${name}.c ${ARGN})
    rage_configure_slice_target(client_test_${name})
    target_include_directories(client_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(client_test_${name} PRIVATE rage_options)
    rw_warnings(client_test_${name})
    add_test(NAME client_test_${name} COMMAND client_test_${name} ${client_test_args})
    set_tests_properties(client_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

set(client "${PROJECT_SOURCE_DIR}/code/client")

set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

client_test(capture "${client}/cl_capture.c" "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c")
target_link_libraries(client_test_capture PRIVATE m)
client_test(runner_stats "${client}/cl_runner_stats.c")
target_link_libraries(client_test_runner_stats PRIVATE m)
client_test(runner_script "${client}/cl_runner_script.c" "${client}/cl_runner_catalog.c" "${qcommon}/com_matchspec.c")
# The runner's program side over fakes of the game, pads and SDL: it takes SDL's headers and none of its code.
find_package(Threads REQUIRED)
set(runner_scratch "${CMAKE_CURRENT_BINARY_DIR}/runner_scratch")
file(MAKE_DIRECTORY "${runner_scratch}")
set(client_test_args "${runner_scratch}")
client_test(runner "${client}/cl_runner.c" "${client}/cl_runner_catalog.c" "${client}/cl_runner_script.c"
    "${client}/cl_runner_stats.c" "${client}/cl_runner_match.c" "${qcommon}/com_matchspec.c"
    "${PROJECT_SOURCE_DIR}/code/input/in_runner.c")
target_include_directories(client_test_runner PRIVATE
    "$<TARGET_PROPERTY:${RAGE_SDL_TARGET},INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(client_test_runner PRIVATE Threads::Threads m)
add_test(NAME client_test_runner_sweep COMMAND client_test_runner "${runner_scratch}" sweep)
set_tests_properties(client_test_runner_sweep PROPERTIES TIMEOUT 10)
unset(client_test_args)

client_test(resolution "${client}/cl_resolution.c")
client_test(framerate "${client}/cl_framerate.c")
client_test(quick_match "${client}/cl_quick_match.c" "${qcommon}/com_note.c" "${qcommon}/com_rng.c")
client_test(update_check "${client}/cl_update_check.c")
target_link_libraries(client_test_update_check PRIVATE ${RAGE_SDL_TARGET} Threads::Threads)
