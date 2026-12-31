# SPDX-License-Identifier: GPL-3.0-or-later
# Who plays a match: every turn of every count a mode allows stays inside its limits, and the screen that asks shows each count. The
# unit is pure, so no game unit and no renderer is linked.
add_executable(test_headcount test_headcount.c
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/action_pair.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount_page.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_square.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/graphic_row.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_input.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_type.c")
target_compile_features(test_headcount PRIVATE c_std_23)
target_include_directories(test_headcount PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_headcount PRIVATE motech_pointer motech_core motech_ui m)
rw_warnings(test_headcount)
add_test(NAME headcount COMMAND test_headcount)
set_tests_properties(headcount PROPERTIES LABELS unit TIMEOUT 10)
