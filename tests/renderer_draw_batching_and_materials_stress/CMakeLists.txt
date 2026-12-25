# SPDX-License-Identifier: GPL-3.0-or-later
# Draw list batching, material registration, large batch counts, split views and the frame's lights in code/renderer.
foreach(name batching materials views lights)
    set(target test_renderer_stress_${name})
    add_executable(${target} test_${name}.c)
    target_link_libraries(${target} PRIVATE rw_renderer)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    add_test(NAME renderer_stress_${name} COMMAND ${target})
    set_tests_properties(renderer_stress_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
