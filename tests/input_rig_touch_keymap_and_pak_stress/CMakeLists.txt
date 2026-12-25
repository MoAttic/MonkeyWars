# SPDX-License-Identifier: GPL-3.0-or-later
# Stateful sequences, hostile inputs and boundary sizes of the input rig, the touch bridge, the bind grammar and the
# Controller Pak, on the real Input plugin units. They need no window server and no device and finish within 100 ms each.
foreach(module rig touch keymap pak)
    set(target input_stress_test_${module})
    add_executable(${target} test_${module}_stress.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_link_libraries(${target} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    add_test(NAME input_stress_${module} COMMAND ${target})
    set_tests_properties(input_stress_${module} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# Both start a real SDL subsystem.
set_tests_properties(input_stress_rig input_stress_touch PROPERTIES LABELS slice)
