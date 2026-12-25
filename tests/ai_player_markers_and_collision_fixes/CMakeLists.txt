# SPDX-License-Identifier: GPL-3.0-or-later
# Edge inputs of the player markers, the ammo counters, the cinema reset and the collision helpers, on the real units.
set(target test_ai_player_markers_and_collision_fixes)
add_executable(${target} test_ai_player_markers_and_collision_fixes.c)
rw_warnings(${target})
target_link_libraries(${target} PRIVATE rw_engine)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME ai_player_markers_and_collision_fixes COMMAND ${target})
set_tests_properties(ai_player_markers_and_collision_fixes PROPERTIES LABELS unit TIMEOUT 10)
