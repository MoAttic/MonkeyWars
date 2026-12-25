# SPDX-License-Identifier: GPL-3.0-or-later
# Controller Pak state after a refused path and a failed file system init, on the real Input plugin and a MoTech engine
# over an in memory file system. The test takes IN_Log itself to count the error lines. It needs no window and no device.
add_executable(test_pak_pfs_state_fixes test_pak_pfs_state_fixes.c
    "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_link_libraries(test_pak_pfs_state_fixes PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
target_include_directories(test_pak_pfs_state_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests")
rw_warnings(test_pak_pfs_state_fixes)
add_test(NAME pak_pfs_state_fixes COMMAND test_pak_pfs_state_fixes)
set_tests_properties(pak_pfs_state_fixes PROPERTIES LABELS unit TIMEOUT 10)
