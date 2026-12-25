# SPDX-License-Identifier: GPL-3.0-or-later
# The boss launches and the boss state of the trials, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_boss_trials test_boss_trials.c)
rw_warnings(test_boss_trials)
target_include_directories(test_boss_trials PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_boss_trials PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_boss_trials PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_boss_trials PRIVATE rw_engine)
# The test stands in for the preset pack, the match start and the seating of an opponent.
target_link_options(test_boss_trials PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME boss_trials COMMAND test_boss_trials)
set_tests_properties(boss_trials PROPERTIES LABELS unit TIMEOUT 10)
