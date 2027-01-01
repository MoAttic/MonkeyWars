# SPDX-License-Identifier: GPL-3.0-or-later
# Trials screens answer every action without a sound. The game's own G_MenuTrialsAction and the real trials screen trees
# run against a recording screen registry, so a move between Trials menus is a plain open and close.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
add_executable(test_trials_whoosh test_trials_whoosh.c
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RESULTS/RESULTS_MARKLINKEDTRIALSAVAILABLE.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RESULTS/RESULTS_SELECTSUGGESTEDTRIAL.c"
    "${PROJECT_SOURCE_DIR}/code/trials/trials_campaign.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trials_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/map_graph.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/vine_way.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/wire_line.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_tree.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_map.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_drawer.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_drawer_page.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/map_preview.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/mode_words.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/side_window.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_input.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_check.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_type.c")
target_compile_features(test_trials_whoosh PRIVATE c_std_23)
target_include_directories(test_trials_whoosh PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_trials_whoosh PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_trials_whoosh PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trials_whoosh PRIVATE motech_core motech_pointer motech_ui m)
rw_warnings(test_trials_whoosh)
add_test(NAME trials_whoosh COMMAND test_trials_whoosh)
set_tests_properties(trials_whoosh PROPERTIES LABELS unit TIMEOUT 10)
