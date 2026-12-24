# SPDX-License-Identifier: GPL-3.0-or-later
# What a finished match leaves in the profiles of its players when the match results open, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_results_record test_results_record.c)
rw_warnings(test_results_record)
target_include_directories(test_results_record PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_results_record PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_results_record PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_results_record PRIVATE rw_engine)
# The test stands in for the card and the screen stack, so its own calls win over the game's.
target_link_options(test_results_record PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME results_record COMMAND test_results_record)
set_tests_properties(results_record PROPERTIES LABELS unit TIMEOUT 10)
