# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the debug subsystem: the switch gate and the ammo probe.
# cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit.
# Each test compiles the units itself. rage_options gives them the C standard and the sanitizers of the tree.
function(dbg_add_test name source)
    add_executable(${name} ${source} ../dbg_boot.c ../dbg_switches.c ../dbg_probe.c)
    target_compile_definitions(${name} PRIVATE _POSIX_C_SOURCE=200809L)
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${name} PRIVATE rage_options)
    rw_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

dbg_add_test(dbg_test_boot test_boot.c)
target_compile_definitions(dbg_test_boot PRIVATE RAGE_DEBUG_SWITCHES=1)

# A tree with the switches on defines them for every unit, so the compiled out build is tested only in a product tree.
if(NOT RAGE_DEBUG_SWITCHES)
    dbg_add_test(dbg_test_switches_off test_switches_off.c)
endif()
