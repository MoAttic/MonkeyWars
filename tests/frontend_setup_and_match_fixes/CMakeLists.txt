# SPDX-License-Identifier: GPL-3.0-or-later
# Rows, node ids and turn steps outside the pages of match setup, trials, loadout and bot configuration, over the real game
# library.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_frontend_setup_and_match_fixes)
add_executable(${target} test_frontend_setup_and_match_fixes.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
add_test(NAME frontend_setup_and_match_fixes COMMAND ${target})
# A sanitized build reports an overflow and runs on, so the report itself fails the test.
set_tests_properties(frontend_setup_and_match_fixes PROPERTIES LABELS unit TIMEOUT 10
    FAIL_REGULAR_EXPRESSION "runtime error:")
