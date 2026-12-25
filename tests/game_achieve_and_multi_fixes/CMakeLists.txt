# SPDX-License-Identifier: GPL-3.0-or-later
# Edges of the achievement, match result and multiplayer name entry rules of the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_game_achieve_and_multi_fixes test_game_achieve_and_multi_fixes.c)
rw_warnings(test_game_achieve_and_multi_fixes)
target_include_directories(test_game_achieve_and_multi_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_achieve_and_multi_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_achieve_and_multi_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_achieve_and_multi_fixes PRIVATE rw_engine)
# The test stands in for the level data, so its own call wins over the game's.
target_link_options(test_game_achieve_and_multi_fixes PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_achieve_and_multi_fixes COMMAND test_game_achieve_and_multi_fixes)
set_tests_properties(game_achieve_and_multi_fixes PROPERTIES LABELS unit TIMEOUT 10)
