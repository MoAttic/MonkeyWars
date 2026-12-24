# SPDX-License-Identifier: GPL-3.0-or-later
# The red marker of a player, from the view's own model draw to the rendered passes.
add_executable(test_red_marker test_red_marker.c)
rw_warnings(test_red_marker)
target_link_libraries(test_red_marker PRIVATE rw_engine)
target_include_directories(test_red_marker PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_red_marker PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_red_marker PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME red_marker COMMAND test_red_marker)
set_tests_properties(red_marker PROPERTIES LABELS unit TIMEOUT 10)
