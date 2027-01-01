# SPDX-License-Identifier: GPL-3.0-or-later
# Focus, bounds and bad input checks of the menu assets, the results screens and the mission tree. The screen files are
# compiled here so that the test stands in for the screen registry and the game snapshot.
if(NOT TARGET rw_ui)
    return()
endif()
set(name test_ui_assets_results_and_trials_fixes)
add_executable(${name} ${name}.c
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/results_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/map_graph.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/vine_way.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_drawer.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_tree.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/ui_screens.c"
    "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
rw_warnings(${name})
target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
    "${PROJECT_SOURCE_DIR}/code/input" "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
rage_reads_source_tree(${name})
target_link_libraries(${name} PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>" motech_core motech_pack
    motech_ui motech_render motech_input Threads::Threads m)
add_test(NAME ui_assets_results_and_trials_fixes COMMAND ${name})
set_tests_properties(ui_assets_results_and_trials_fixes PROPERTIES LABELS unit TIMEOUT 10)
