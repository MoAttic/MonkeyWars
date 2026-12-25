# SPDX-License-Identifier: GPL-3.0-or-later
# Level triggers, match objectives, scores and pickup refusals of the real game library at and past their edges.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_game_level_edges test_game_level_edges.c)
rw_warnings(test_game_level_edges)
target_include_directories(test_game_level_edges PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_level_edges PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_level_edges PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_level_edges PRIVATE rw_engine)
# The test counts trigger activations and round ends, so its own calls win over the game's.
target_link_options(test_game_level_edges PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_level_triggers_and_objectives_edges COMMAND test_game_level_edges)
set_tests_properties(game_level_triggers_and_objectives_edges PROPERTIES LABELS unit TIMEOUT 10)
