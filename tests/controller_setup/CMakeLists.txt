# SPDX-License-Identifier: GPL-3.0-or-later
# The controller setup kept over the pause menu, on the real game library and its real storage.
add_executable(test_controller_setup test_controller_setup.c)
rw_warnings(test_controller_setup)
target_compile_features(test_controller_setup PRIVATE c_std_23)
target_include_directories(test_controller_setup PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_controller_setup PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_controller_setup PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_controller_setup PRIVATE rw_engine)
add_test(NAME controller_setup COMMAND test_controller_setup)
set_tests_properties(controller_setup PROPERTIES LABELS unit TIMEOUT 10)
