# SPDX-License-Identifier: GPL-3.0-or-later
# The profile a one player trial plays with: what a new one holds and the weapons it gives, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trial_weapons test_trial_weapons.c)
rw_warnings(test_trial_weapons)
target_include_directories(test_trial_weapons PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trial_weapons PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trial_weapons PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trial_weapons PRIVATE rw_engine)
add_test(NAME trial_weapons COMMAND test_trial_weapons)
set_tests_properties(trial_weapons PROPERTIES LABELS unit TIMEOUT 10)
