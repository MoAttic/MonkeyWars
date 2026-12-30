# SPDX-License-Identifier: GPL-3.0-or-later
# The map of a Trials run in the real game library: the way from a room into its match, and the weapon chooser and the items that
# open from the steel bar and come back to the map.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trials_run_menu test_trials_run_menu.c)
rw_warnings(test_trials_run_menu)
target_include_directories(test_trials_run_menu PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trials_run_menu PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trials_run_menu PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trials_run_menu PRIVATE rw_engine)
# The test keeps the stack of the screens, the heap and the world, so its own calls win over the game's.
target_link_options(test_trials_run_menu PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME trials_run_menu COMMAND test_trials_run_menu)
set_tests_properties(trials_run_menu PROPERTIES LABELS unit TIMEOUT 10)
