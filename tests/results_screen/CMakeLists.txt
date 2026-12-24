# SPDX-License-Identifier: GPL-3.0-or-later
# The results slice screens are pure trees: the test builds screen 17 and the arena page after it from the screen files,
# the layout and the shared theme with a capturing registry and a fake game snapshot, so it needs no game unit and no renderer.
add_executable(test_results_screen test_results_screen.c
    "${PROJECT_SOURCE_DIR}/code/ui/screens/results_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/match_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_seat.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_viewport.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c")
target_include_directories(test_results_screen PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_results_screen PRIVATE RESULTS_SOURCE_ROOT="${PROJECT_SOURCE_DIR}")
target_link_libraries(test_results_screen PRIVATE motech_pointer motech_core m)
target_compile_options(test_results_screen PRIVATE -Wall -Wextra -Werror -UNDEBUG)
set(results_cases seats_matrix score_table goal_columns action_row save_line arena_page sweep refusals no_countdown
    split_combos medals uniform_height column_lines level_name)
foreach(test_case IN LISTS results_cases)
    add_test(NAME "results_screen_${test_case}" COMMAND test_results_screen "${test_case}")
    set_tests_properties("results_screen_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
