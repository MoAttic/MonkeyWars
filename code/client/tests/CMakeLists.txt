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
    add_test(NAME client_test_${name} COMMAND client_test_${name})
    set_tests_properties(client_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

set(client "${PROJECT_SOURCE_DIR}/code/client")

client_test(resolution "${client}/cl_resolution.c")
client_test(framerate "${client}/cl_framerate.c")
client_test(quick_match "${client}/cl_quick_match.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c")
client_test(update_check "${client}/cl_update_check.c")
target_link_libraries(client_test_update_check PRIVATE ${RAGE_SDL_TARGET} Threads::Threads)
