# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the platform policy headers and of the renderer's light pools and tables.
foreach(name sys_policy_edges renderer_lights_edges)
    add_executable(test_${name} test_${name}.c)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    rw_warnings(test_${name})
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
