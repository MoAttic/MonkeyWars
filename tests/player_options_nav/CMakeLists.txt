# SPDX-License-Identifier: GPL-3.0-or-later
# Player Options reached by its rows from the main menu's Options page and from the Pause Menu, through the real registry, the
# real router and the real slice handlers, on the real Input plugin over a memory file system. It needs no window, no device
# and no cartridge.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_player_options_nav test_player_options_nav.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_compile_features(test_player_options_nav PRIVATE c_std_23)
target_include_directories(test_player_options_nav PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_player_options_nav PRIVATE rw_engine)
# The test stands in for the engine binding, the paused match and its snapshot, so those win over the ones of the slices.
target_link_options(test_player_options_nav PRIVATE -Wl,--allow-multiple-definition)
rw_warnings(test_player_options_nav)
add_test(NAME player_options_nav COMMAND test_player_options_nav)
set_tests_properties(player_options_nav PROPERTIES TIMEOUT 10 LABELS unit)
