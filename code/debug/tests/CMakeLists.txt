# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the debug subsystem: the switch gate, the quick match seed and the ammo probe.
# cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit.
add_executable(dbg_test_boot test_boot.c ../dbg_boot.c ../dbg_switches.c ../dbg_probe.c)
target_compile_definitions(dbg_test_boot PRIVATE RAGE_DEBUG_SWITCHES=1)
target_include_directories(dbg_test_boot PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(dbg_test_boot)
add_test(NAME dbg_test_boot COMMAND dbg_test_boot)
