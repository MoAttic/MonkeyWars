# SPDX-License-Identifier: GPL-3.0-or-later
# The pause slice screens are pure trees: the test builds them from the screen file, the layout and the shared theme with a
# capturing registry and a fake game snapshot, so it needs no game unit and no renderer.
add_executable(test_pause_options test_pause_options.c
    "${PROJECT_SOURCE_DIR}/code/ui/screens/pause_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_check.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_type.c")
target_include_directories(test_pause_options PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_pause_options PRIVATE motech_pointer motech_core motech_ui m)
target_compile_options(test_pause_options PRIVATE -Wall -Wextra -Werror -UNDEBUG)
# The options rows over the real cvar table: direct levels, reverse turns, cvar backing and no touch rows.
add_executable(test_options_levels test_options_levels.c
    "${PROJECT_SOURCE_DIR}/code/sys/sys_cvars.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/options_rows.c")
target_include_directories(test_options_levels PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_options_levels PRIVATE rw_engine m)
target_compile_options(test_options_levels PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME pause_options_levels COMMAND test_options_levels)
set_tests_properties(pause_options_levels PROPERTIES LABELS unit)
set(pause_cases registry panel_rows no_header root_skip confirm_focus match_rows rules_locked words_and_ids layout_fits match_entry cartridge_words rom_ids_audit panel_centred pause_theme)
foreach(test_case IN LISTS pause_cases)
    add_test(NAME "pause_options_${test_case}" COMMAND test_pause_options "${test_case}")
    set_tests_properties("pause_options_${test_case}" PROPERTIES LABELS unit)
endforeach()
