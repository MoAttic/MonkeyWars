# SPDX-License-Identifier: GPL-3.0-or-later
# The rivals of a Trial before its match and the fighters of a Quickmatch, through the real stage code, the real random numbers and the real
# run over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trial_matchup test_trial_matchup.c)
rw_warnings(test_trial_matchup)
target_include_directories(test_trial_matchup PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trial_matchup PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trial_matchup PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trial_matchup PRIVATE rw_engine)
# The test stands in for the screens, the sound and the level data.
target_link_options(test_trial_matchup PRIVATE -Wl,--allow-multiple-definition)
foreach(check drawn back sides rooms entered quickmatch quickmatch_after_room)
    add_test(NAME trial_matchup_${check} COMMAND test_trial_matchup ${check})
    set_tests_properties(trial_matchup_${check} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
