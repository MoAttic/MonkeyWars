# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the common subsystem: the config, the console, the commands, the cvars, the simulation loop and
# the net rollback. cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit.

# The code root names the units under test, the tests root holds the shared check header and the console host stubs.
function(com_test_paths target)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
endfunction()

# One test of the common library: com_test_<name> from test_<name>.c, linked against the libraries given after the name.
function(com_test_exe name)
    add_executable(com_test_${name} test_${name}.c)
    target_link_libraries(com_test_${name} PRIVATE ${ARGN})
    com_test_paths(com_test_${name})
    rw_warnings(com_test_${name})
endfunction()
function(com_test name)
    com_test_exe(${name} ${ARGN})
    add_test(NAME com_test_${name} COMMAND com_test_${name})
endfunction()

com_test(expansion_pak rw_common)
com_test(config_core rw_common)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(com_test_config_io "${PROJECT_SOURCE_DIR}/code/sys/tests/test_config_io.c" "${PROJECT_SOURCE_DIR}/code/sys/sys_file.c")
    target_include_directories(com_test_config_io PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(com_test_config_io PRIVATE SDL3::SDL3-static)
    target_link_options(com_test_config_io PRIVATE
        -Wl,--wrap=SDL_IOFromFile -Wl,--wrap=SDL_WriteIO
        -Wl,--wrap=SDL_CloseIO -Wl,--wrap=SDL_RenamePath)
    rw_warnings(com_test_config_io)
    add_test(NAME com_test_config_io COMMAND com_test_config_io)
endif()
com_test(quit rw_common rw_crash rw_cpu_budget SDL3::SDL3-static)
target_include_directories(com_test_quit PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/shim"
    "${PROJECT_SOURCE_DIR}/shim/boot" "${PROJECT_SOURCE_DIR}/code/sys/n64")
# This unit includes the entry for dispatch; discard its unused game main.
if(NOT MSVC)
    target_compile_options(com_test_quit PRIVATE -ffunction-sections -fdata-sections)
    target_link_options(com_test_quit PRIVATE -Wl,--gc-sections)
endif()
com_test_exe(cpu_budget rw_cpu_budget)
# The budget test reads the repository's sources, so it takes the repository root.
add_test(NAME com_test_cpu_budget COMMAND com_test_cpu_budget "${CMAKE_SOURCE_DIR}")
com_test(runline rw_common)
add_executable(com_test_update test_update.c "${PROJECT_SOURCE_DIR}/code/client/cl_update_check.c"
    "${PROJECT_SOURCE_DIR}/code/client/cl_update_http.c")
target_include_directories(com_test_update PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/sys/n64"
    "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(com_test_update PRIVATE rw_common SDL3::SDL3-static)
if(WIN32)
    target_link_libraries(com_test_update PRIVATE ws2_32)
endif()
rw_warnings(com_test_update)
add_test(NAME com_test_update COMMAND com_test_update)
set_tests_properties(com_test_update PROPERTIES TIMEOUT 60)
com_test_exe(crash_report rw_crash rw_common SDL3::SDL3-static)
add_test(NAME com_test_crash_report COMMAND com_test_crash_report "${CMAKE_SOURCE_DIR}")
set_tests_properties(com_test_crash_report PROPERTIES LABELS crash TIMEOUT 60)
com_test(sim_determinism rw_common)
add_test(NAME com_test_sim_determinism_sweep COMMAND com_test_sim_determinism --sweep)
set_tests_properties(com_test_sim_determinism_sweep PROPERTIES LABELS slice TIMEOUT 60)
com_test(cmdstream rw_common)
com_test(rollback rw_common)
add_executable(com_test_net_snapshot test_snapshot.c)
target_link_libraries(com_test_net_snapshot PRIVATE rw_common)
com_test_paths(com_test_net_snapshot)
rw_warnings(com_test_net_snapshot)
add_test(NAME com_test_net_snapshot COMMAND com_test_net_snapshot)
com_test(inputlatch rw_common)
add_test(NAME com_test_inputlatch_sweep COMMAND com_test_inputlatch --sweep)
set_tests_properties(com_test_inputlatch_sweep PROPERTIES LABELS slice TIMEOUT 60)
foreach(module commands plugin_commands)
    com_test(${module} rw_common)
    set_tests_properties(com_test_${module} PROPERTIES TIMEOUT 10)
endforeach()
# The fixed tick simulation coordinator and the threading cvars (code/qcommon/com_simloop.c). The stress test runs
# the simulation against a present thread for twenty thousand frames per mode, so cmake/test_layers.cmake moves it
# to the slice layer.
if(TARGET rw_simloop)
    foreach(module simloop simloop_stress)
        com_test(${module} rw_simloop)
        set_tests_properties(com_test_${module} PROPERTIES TIMEOUT 120)
    endforeach()
endif()
# The match seed, the console commands over it, and the runner's console scenarios checked against those commands.
find_package(Threads REQUIRED)
add_executable(com_test_matchspec test_matchspec.c "${PROJECT_SOURCE_DIR}/code/sys/n64/runner/runner_catalog.c"
    "${PROJECT_SOURCE_DIR}/code/client/cl_match_bridge.c")
target_link_libraries(com_test_matchspec PRIVATE rw_common Threads::Threads)
target_include_directories(com_test_matchspec PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/sys/n64"
    "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(com_test_matchspec)
add_test(NAME com_test_matchspec COMMAND com_test_matchspec)
set_tests_properties(com_test_matchspec PROPERTIES TIMEOUT 10)
# The controls store as the command lines config.cfg keeps it in.
com_test(config_controls rw_config_controls)
set_tests_properties(com_test_config_controls PROPERTIES TIMEOUT 10)
# The award, cheat and settings consoles and the match limit commands, over fake game calls.
com_test(console_commands rw_common)
set_tests_properties(com_test_console_commands PROPERTIES TIMEOUT 10)
add_executable(com_test_console test_console.c "${PROJECT_SOURCE_DIR}/code/ui/console.c")
target_link_libraries(com_test_console PRIVATE rw_common Threads::Threads)
com_test_paths(com_test_console)
rw_warnings(com_test_console)
add_test(NAME com_test_console COMMAND com_test_console)
set_tests_properties(com_test_console PROPERTIES TIMEOUT 10)
add_executable(com_test_console_input test_console_input.c "${PROJECT_SOURCE_DIR}/code/client/cl_console_input.c"
    "${PROJECT_SOURCE_DIR}/code/ui/console.c")
target_link_libraries(com_test_console_input PRIVATE rw_common Threads::Threads SDL3::SDL3-static)
com_test_paths(com_test_console_input)
rw_warnings(com_test_console_input)
add_test(NAME com_test_console_input COMMAND com_test_console_input)
set_tests_properties(com_test_console_input PROPERTIES TIMEOUT 10)
if(NOT RAGE_N64COMPAT_ONLY)
    foreach(module cvars file math memory ticks library_random)
        com_test(${module} rw_common rw_renderer rw_sound rw_input)
    endforeach()
endif()
