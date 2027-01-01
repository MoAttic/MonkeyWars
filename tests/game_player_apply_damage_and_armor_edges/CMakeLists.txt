# SPDX-License-Identifier: GPL-3.0-or-later
# Player damage, protection, death, healing, hazard and respawn edges of the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_player_damage_edges harness.c test_main.c test_protection.c test_lethal.c test_hazards.c
    test_determinism.c test_teleport.c)
rw_warnings(test_player_damage_edges)
target_include_directories(test_player_damage_edges PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_damage_edges PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(test_player_damage_edges PRIVATE -w -Werror=incompatible-pointer-types
    -Werror=implicit-function-declaration -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_player_damage_edges PRIVATE rw_engine)
# The harness hears the cues, state changes and draws of the damage units, so its own calls win over the game's.
target_link_options(test_player_damage_edges PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_player_apply_damage_and_armor_edges COMMAND test_player_damage_edges)
set_tests_properties(game_player_apply_damage_and_armor_edges PROPERTIES LABELS unit TIMEOUT 10)
