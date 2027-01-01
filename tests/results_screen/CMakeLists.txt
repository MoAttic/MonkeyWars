# SPDX-License-Identifier: GPL-3.0-or-later
# The results slice screens are pure trees: the test builds screen 17 and the arena page after it from the screen files,
# the layout and the shared theme with a capturing registry. One program fakes the game snapshot. The other reads the real
# snapshot and match record over a faked game state, to show the demo's match of bots alone, also as the game seats it.
function(add_results_screen_program name)
    add_executable(${name} test_results_screen.c
        "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/results_screens.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/cover_screens.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/action_pair.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/map_graph.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/vine_way.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/wire_line.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/map_preview.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/match_screens.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/side_window.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/graphic_row.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/mode_words.c"
        "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c"
        "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
        "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
        "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_type.c"
        "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c"
        "${PROJECT_SOURCE_DIR}/code/qcommon/com_seat.c"
        "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c"
        "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c"
        ${ARGN})
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    rage_reads_source_tree(${name})
    target_link_libraries(${name} PRIVATE motech_viewport motech_pointer motech_core motech_ui m)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    if(RAGE_SANITIZERS)
        target_compile_options(${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${name} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

add_results_screen_program(test_results_screen)
set(results_cases seats_matrix crowd score_table goal_columns action_row save_line arena_page sweep refusals no_countdown
    split_combos medals uniform_height column_lines level_name plain_glass trial_lines
    lost_pair width_shares)
foreach(test_case IN LISTS results_cases)
    add_test(NAME "results_screen_${test_case}" COMMAND test_results_screen "${test_case}")
    set_tests_properties("results_screen_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

# The row actions of the game unit are not reached and the linker drops them.
add_results_screen_program(test_results_screen_game "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RESULTS/RESULTS_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c")
# The demo seating is a unit of the game with the warnings of the cartridge. Only its seating functions are linked.
set_source_files_properties("${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c"
    PROPERTIES COMPILE_OPTIONS "-w")
target_compile_definitions(test_results_screen_game PRIVATE RESULTS_GAME_SNAPSHOT NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_results_screen_game PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_results_screen_game PRIVATE -Wl,--gc-sections)
target_link_libraries(test_results_screen_game PRIVATE rw_modes)
foreach(test_case IN ITEMS bots_only demo_seating trial_snapshot)
    add_test(NAME "results_screen_${test_case}" COMMAND test_results_screen_game "${test_case}")
    set_tests_properties("results_screen_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
