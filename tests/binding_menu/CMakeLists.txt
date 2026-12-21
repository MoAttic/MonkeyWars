# SPDX-License-Identifier: GPL-3.0-or-later
# The Game Bindings editor over the binds of config.cfg, on the real Input plugin and a MoTech engine over an in memory
# file system. It needs no window and no device and finishes within 100 ms.
add_executable(test_binding_menu test_binding_menu.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_link_libraries(test_binding_menu PRIVATE rw_input)
target_include_directories(test_binding_menu PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_binding_menu)
add_test(NAME binding_menu COMMAND test_binding_menu)
set_tests_properties(binding_menu PROPERTIES LABELS unit TIMEOUT 10)
