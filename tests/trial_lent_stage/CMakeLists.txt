# SPDX-License-Identifier: GPL-3.0-or-later
# A one player Trial on a stage outside the tree of the character, through the real stage start over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trial_lent_stage test_trial_lent_stage.c)
rw_warnings(test_trial_lent_stage)
target_include_directories(test_trial_lent_stage PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trial_lent_stage PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trial_lent_stage PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trial_lent_stage PRIVATE rw_engine)
# The test stands in for the screens, the sound, the level data and the wound of a hit.
target_link_options(test_trial_lent_stage PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME trial_lent_stage COMMAND test_trial_lent_stage)
set_tests_properties(trial_lent_stage PROPERTIES LABELS unit TIMEOUT 10)
