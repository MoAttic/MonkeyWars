# SPDX-License-Identifier: GPL-3.0-or-later
# The player item and profile state menu handlers against short texts, wide scores and absent or out of range players.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_game_menu_misc_and_player_items_fixes test_game_menu_misc_and_player_items_fixes.c)
rw_warnings(test_game_menu_misc_and_player_items_fixes)
target_include_directories(test_game_menu_misc_and_player_items_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_menu_misc_and_player_items_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_menu_misc_and_player_items_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_menu_misc_and_player_items_fixes PRIVATE rw_engine)
# The test stands in for the calls the handlers make, so its own calls win over the game's.
target_link_options(test_game_menu_misc_and_player_items_fixes PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_menu_misc_and_player_items_fixes COMMAND test_game_menu_misc_and_player_items_fixes)
set_tests_properties(game_menu_misc_and_player_items_fixes PROPERTIES LABELS unit TIMEOUT 10)
