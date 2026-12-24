# SPDX-License-Identifier: GPL-3.0-or-later
# The Controller Pak presence of the four ports, on the real game library and its real storage.
add_executable(test_controller_pak_present test_controller_pak_present.c)
rw_warnings(test_controller_pak_present)
target_link_libraries(test_controller_pak_present PRIVATE rw_engine)
target_include_directories(test_controller_pak_present PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_controller_pak_present PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_controller_pak_present PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME controller_pak_present COMMAND test_controller_pak_present)
set_tests_properties(controller_pak_present PROPERTIES LABELS unit TIMEOUT 10)
