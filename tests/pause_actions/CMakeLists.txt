# SPDX-License-Identifier: GPL-3.0-or-later
# The game side of the pause menus: OPTIONS keeps the match clock stopped, a skip starts the next match without the
# quit's teardown state and a quit still tears the match down. The real PAUSE_ACTION.c and SETTINGS_ACTION.c run, and
# every unit they call is faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
add_executable(test_pause_actions test_pause_actions.c
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PAUSE/PAUSE_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PAUSE/PAUSE_STATE.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/SETTINGS/SETTINGS_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c")
target_compile_features(test_pause_actions PRIVATE c_std_23)
target_include_directories(test_pause_actions PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_pause_actions PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_pause_actions PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pause_actions PRIVATE rw_modes motech_core motech_pause m)
rw_warnings(test_pause_actions)
add_test(NAME pause_actions COMMAND test_pause_actions)
set_tests_properties(pause_actions PROPERTIES LABELS unit TIMEOUT 10)
