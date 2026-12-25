# SPDX-License-Identifier: GPL-3.0-or-later
# The player pool, combat, ammunition, respawn and Frag Tag units of the real game library give the same bits on every
# run, whatever the memory held before.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_game_player_respawn_and_combat_determinism test_player_determinism.c)
rw_warnings(test_game_player_respawn_and_combat_determinism)
target_include_directories(test_game_player_respawn_and_combat_determinism PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_player_respawn_and_combat_determinism PRIVATE NON_MATCHING VERSION_US_REV1
    _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_player_respawn_and_combat_determinism PRIVATE -w -Werror=incompatible-pointer-types
    -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_player_respawn_and_combat_determinism PRIVATE rw_engine)
# The test stands in for sound, camera, world and draw calls, so its own definitions win over the game's.
target_link_options(test_game_player_respawn_and_combat_determinism PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_player_respawn_and_combat_determinism COMMAND test_game_player_respawn_and_combat_determinism)
set_tests_properties(game_player_respawn_and_combat_determinism PROPERTIES LABELS unit TIMEOUT 10)
