# SPDX-License-Identifier: GPL-3.0-or-later
# Regressions of the input rig script contract and hostile input checks of the capture, the log, the pack repairs, the
# renderer host table and the portable Android installer code. No window and no device.
add_executable(test_input_rig_assets_and_installer_fixes test_input_rig_assets_and_installer_fixes.c
    "${PROJECT_SOURCE_DIR}/code/sys/android/android_installer.c")
target_link_libraries(test_input_rig_assets_and_installer_fixes PRIVATE rw_engine rage_install)
target_include_directories(test_input_rig_assets_and_installer_fixes PRIVATE "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_input_rig_assets_and_installer_fixes)
add_test(NAME input_rig_assets_and_installer_fixes COMMAND test_input_rig_assets_and_installer_fixes
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(input_rig_assets_and_installer_fixes PROPERTIES LABELS unit TIMEOUT 10)

# The pad lines plug a virtual pad into SDL's own joystick subsystem, so they are a slice test.
add_executable(test_input_rig_pads test_input_rig_pads.c)
target_link_libraries(test_input_rig_pads PRIVATE rw_engine)
target_include_directories(test_input_rig_pads PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_input_rig_pads)
add_test(NAME input_rig_pads COMMAND test_input_rig_pads WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(input_rig_pads PROPERTIES LABELS slice TIMEOUT 10)
