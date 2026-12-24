# SPDX-License-Identifier: GPL-3.0-or-later
# The messages of a match intro, over the real game library, which carries the sanitizers of the build.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_results_goal test_results_goal.c)
rw_warnings(test_results_goal)
target_include_directories(test_results_goal PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_results_goal PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_results_goal PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_results_goal PRIVATE rw_engine)
add_test(NAME results_goal COMMAND test_results_goal)
set_tests_properties(results_goal PROPERTIES LABELS unit TIMEOUT 10)
