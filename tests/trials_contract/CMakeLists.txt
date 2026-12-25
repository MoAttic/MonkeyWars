# SPDX-License-Identifier: GPL-3.0-or-later
# The headers of the Trials contract read together with the game headers they join.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trials_contract test_trials_contract.c)
rw_warnings(test_trials_contract)
target_include_directories(test_trials_contract PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trials_contract PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trials_contract PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trials_contract PRIVATE rw_engine)
add_test(NAME trials_contract COMMAND test_trials_contract)
set_tests_properties(trials_contract PROPERTIES LABELS unit TIMEOUT 10)
