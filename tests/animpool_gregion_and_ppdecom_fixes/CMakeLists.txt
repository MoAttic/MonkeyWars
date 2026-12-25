# SPDX-License-Identifier: GPL-3.0-or-later
# The scene effect pool release paths, the horizontal region bounds and the unpack callback, in the real game library.
add_executable(test_animpool_gregion_and_ppdecom_fixes test_animpool_gregion_and_ppdecom_fixes.c)
rw_warnings(test_animpool_gregion_and_ppdecom_fixes)
target_link_libraries(test_animpool_gregion_and_ppdecom_fixes PRIVATE rw_engine)
target_include_directories(test_animpool_gregion_and_ppdecom_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_animpool_gregion_and_ppdecom_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_animpool_gregion_and_ppdecom_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME animpool_gregion_and_ppdecom_fixes COMMAND test_animpool_gregion_and_ppdecom_fixes)
set_tests_properties(animpool_gregion_and_ppdecom_fixes PROPERTIES LABELS unit TIMEOUT 10)
