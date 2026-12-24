# SPDX-License-Identifier: GPL-3.0-or-later
# The light of placed models from the real game library to the vertices of a rendered pass.
add_executable(test_arena_lighting test_arena_lighting.c)
rw_warnings(test_arena_lighting)
target_include_directories(test_arena_lighting PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_arena_lighting PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_arena_lighting PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_arena_lighting PRIVATE rw_engine)
add_test(NAME arena_lighting COMMAND test_arena_lighting)
set_tests_properties(arena_lighting PROPERTIES LABELS unit TIMEOUT 10)
