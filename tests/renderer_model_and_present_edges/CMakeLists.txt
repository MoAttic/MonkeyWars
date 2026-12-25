# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the native model draws, the pass target resolution and the renderer plugin, on a fake platform.
foreach(module r_model_edges r_present_and_plugin_edges)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_engine)
    target_include_directories(test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
    set_tests_properties(${module} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()