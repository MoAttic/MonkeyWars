# SPDX-License-Identifier: GPL-3.0-or-later
# The cached polygon normal of the collision regions, run in the real game library.
add_executable(test_region_normal test_region_normal.c)
rw_warnings(test_region_normal)
target_link_libraries(test_region_normal PRIVATE rw_engine)
target_include_directories(test_region_normal PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_region_normal PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_region_normal PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME region_normal COMMAND test_region_normal)
set_tests_properties(region_normal PROPERTIES LABELS unit TIMEOUT 10)
