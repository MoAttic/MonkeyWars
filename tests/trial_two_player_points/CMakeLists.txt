# SPDX-License-Identifier: GPL-3.0-or-later
# The points of every Trial with two players, from the start of the stage to the record of the win, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trial_two_player_points test_trial_two_player_points.c)
rw_warnings(test_trial_two_player_points)
target_include_directories(test_trial_two_player_points PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trial_two_player_points PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trial_two_player_points PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trial_two_player_points PRIVATE rw_engine)
# The test stands in for the screens, the sound, the level data and the wound of a hit.
target_link_options(test_trial_two_player_points PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME trial_two_player_points COMMAND test_trial_two_player_points)
set_tests_properties(trial_two_player_points PROPERTIES LABELS unit TIMEOUT 10)
