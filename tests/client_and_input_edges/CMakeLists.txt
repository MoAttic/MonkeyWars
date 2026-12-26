# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the input look, tune, keymap, labels and bind grammar, and of the client runner's script player and frame
# statistics. No window, no device, no engine: each test finishes well within 50 ms.

# The test stands in for Sys_Host, so the plugin log goes to stderr and rw_sys is not linked.
add_executable(test_input_look_and_keymap test_input_look_and_keymap.c
    "${PROJECT_SOURCE_DIR}/code/debug/dbg_switches.c")
target_link_libraries(test_input_look_and_keymap PRIVATE rw_input)
target_include_directories(test_input_look_and_keymap PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/code/input" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_input_look_and_keymap)

set(client "${PROJECT_SOURCE_DIR}/code/client")
add_executable(test_client_runner_edges test_client_runner_edges.c "${client}/cl_runner_script.c"
    "${client}/cl_runner_catalog.c" "${client}/cl_runner_stats.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_matchspec.c")
rage_configure_slice_target(test_client_runner_edges)
target_include_directories(test_client_runner_edges PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_client_runner_edges PRIVATE rage_options m)
rw_warnings(test_client_runner_edges)

foreach(name input_look_and_keymap client_runner_edges)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
