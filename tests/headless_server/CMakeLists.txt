# SPDX-License-Identifier: GPL-3.0-or-later
# The dedicated server: its loop over a fake clock, its command input over a pipe, the answers of its null seams, the
# libraries and functions in its program file, and the program itself on a generated pack.
if(NOT TARGET monkeywars_server)
    return()
endif()

# headless_server_test(<name> <source>...): one test program over the server's own units.
function(headless_server_test name)
    add_executable(test_${name} "test_${name}.c" ${ARGN})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rage_server_options(test_${name})
endfunction()

headless_server_test(server_loop "${PROJECT_SOURCE_DIR}/code/server/sv_loop.c")
headless_server_test(server_console "${PROJECT_SOURCE_DIR}/code/server/sv_console.c")
headless_server_test(server_null
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_audio.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_input.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_menus.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_renderer.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_screens.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_results.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c")
headless_server_test(server_bot_arms "${PROJECT_SOURCE_DIR}/code/server/sv_bot_arms.c")
headless_server_test(server_bot_spread "${PROJECT_SOURCE_DIR}/code/server/sv_bot_spread.c")
headless_server_test(server_bot_track "${PROJECT_SOURCE_DIR}/code/server/sv_bot_track.c")
headless_server_test(server_links)
headless_server_test(server_boot)
target_link_libraries(test_server_bot_spread PRIVATE m)
target_link_libraries(test_server_boot PRIVATE rage_install)
set_source_files_properties(
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_audio.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_input.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_menus.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_renderer.c"
    "${PROJECT_SOURCE_DIR}/code/server/sv_null_screens.c"
    PROPERTIES COMPILE_OPTIONS -Wno-unused-parameter)

foreach(name server_bot_arms server_bot_spread server_bot_track server_loop server_console server_null)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 10 LABELS unit)
endforeach()
# These run or read the linked program.
add_test(NAME server_links COMMAND test_server_links "$<TARGET_FILE:monkeywars_server>")
rage_test_scratch(scratch)
add_test(NAME server_boot COMMAND test_server_boot "$<TARGET_FILE:monkeywars_server>" "${scratch}/server_boot")
set_tests_properties(server_links server_boot PROPERTIES TIMEOUT 60 LABELS slice)
