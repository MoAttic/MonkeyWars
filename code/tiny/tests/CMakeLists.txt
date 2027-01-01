# SPDX-License-Identifier: GPL-3.0-or-later
# The unit test of the Tiny benchmark. cmake/tiny.cmake makes the library on Linux alone.
if(NOT TARGET rage_tiny)
    return()
endif()
add_executable(test_tiny test_tiny.c)
target_include_directories(test_tiny PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_tiny PRIVATE rage_tiny)
rw_warnings(test_tiny)
add_test(NAME tiny_bench COMMAND test_tiny)
set_tests_properties(tiny_bench PROPERTIES TIMEOUT 10)
