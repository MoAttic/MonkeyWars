# SPDX-License-Identifier: GPL-3.0-or-later
# A rebuilt pause or match page keeps the row under the cursor. The test builds the trees from the screen files with a
# capturing registry and a fake game snapshot, so it needs no game unit and no renderer.
add_executable(test_pause_and_match_focus_fixes test_pause_and_match_focus_fixes.c
    "${PROJECT_SOURCE_DIR}/code/ui/screens/pause_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/action_pair.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount_page.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_square.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/graphic_row.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/mode_words.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_check.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_type.c")
target_include_directories(test_pause_and_match_focus_fixes PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_pause_and_match_focus_fixes PRIVATE motech_pointer motech_core motech_ui m)
target_compile_options(test_pause_and_match_focus_fixes PRIVATE -Wall -Wextra -Werror -UNDEBUG)
foreach(test_case IN ITEMS match rules players)
    add_test(NAME "pause_and_match_focus_${test_case}" COMMAND test_pause_and_match_focus_fixes "${test_case}")
    set_tests_properties("pause_and_match_focus_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
