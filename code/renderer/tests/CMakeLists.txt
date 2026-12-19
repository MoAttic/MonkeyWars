# SPDX-License-Identifier: GPL-3.0-or-later
# Canonical co-located unit tests for a code subsystem. cmake/test_discovery.cmake adds this directory because it holds a
# CMakeLists.txt under code/<subsys>/tests, and labels every test declared here unit. Copy this file for a new subsystem.
foreach(module interp native aspect present pause_freeze)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_renderer)
    target_include_directories(test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${module})
    add_test(NAME renderer_${module} COMMAND test_${module})
endforeach()
