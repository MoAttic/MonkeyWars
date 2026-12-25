# SPDX-License-Identifier: GPL-3.0-or-later
# A turret keeps finite aim, a finite heading and a sound health count whatever numbers reach it, and the weapon state
# request is forwarded as given. The real units run from the game library, the calls that leave them are recorded.
add_executable(test_game_turret_and_weapon_entry_fixes test_game_turret_and_weapon_entry_fixes.c)
rw_warnings(test_game_turret_and_weapon_entry_fixes)
target_include_directories(test_game_turret_and_weapon_entry_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_turret_and_weapon_entry_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_turret_and_weapon_entry_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_turret_and_weapon_entry_fixes PRIVATE rw_engine)
add_test(NAME game_turret_and_weapon_entry_fixes COMMAND test_game_turret_and_weapon_entry_fixes)
set_tests_properties(game_turret_and_weapon_entry_fixes PROPERTIES LABELS unit TIMEOUT 10)
