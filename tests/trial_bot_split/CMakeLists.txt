# SPDX-License-Identifier: GPL-3.0-or-later
# The split screen of the bot chosen for Player 2 of a Trial, over the real game library and option table.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trial_bot_split test_trial_bot_split.c)
rw_warnings(test_trial_bot_split)
target_include_directories(test_trial_bot_split PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trial_bot_split PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trial_bot_split PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trial_bot_split PRIVATE rw_engine)
add_test(NAME trial_bot_split COMMAND test_trial_bot_split)
set_tests_properties(trial_bot_split PROPERTIES LABELS unit TIMEOUT 10)
