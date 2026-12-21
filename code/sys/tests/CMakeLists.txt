# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the sys layer: the platform lifecycle, the OS thread primitives and the worker pool.
# cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit. The window, audio
# and pipeline tests of the native platform library are declared in the root CMakeLists.txt beside that library.
if(RAGE_N64COMPAT_ONLY)
    return()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(sys_test_platform test_platform.c)
    target_link_libraries(sys_test_platform PRIVATE rw_platform)
    target_include_directories(sys_test_platform PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(sys_test_platform PRIVATE _POSIX_C_SOURCE=200809L)
    rw_warnings(sys_test_platform)
    add_test(NAME sys_test_platform COMMAND sys_test_platform)
endif()
add_executable(sys_test_platform_ticks test_platform_ticks.c)
target_link_libraries(sys_test_platform_ticks PRIVATE rw_platform)
target_include_directories(sys_test_platform_ticks PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(sys_test_platform_ticks)
add_test(NAME sys_test_platform_ticks COMMAND sys_test_platform_ticks)
set_tests_properties(sys_test_platform_ticks PROPERTIES TIMEOUT 5
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/ticks/config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/ticks/data")

# The OS thread primitives and the bounded worker pool (code/sys/sys_thread.c, sys_jobs.c). The stress test floods the
# pool from many threads, so cmake/test_layers.cmake moves it to the slice layer.
foreach(module thread jobs jobs_stress)
    add_executable(sys_test_${module} test_sys_${module}.c)
    target_link_libraries(sys_test_${module} PRIVATE rw_thread)
    target_include_directories(sys_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(sys_test_${module})
    add_test(NAME sys_test_${module} COMMAND sys_test_${module})
endforeach()
set_tests_properties(sys_test_jobs_stress PROPERTIES TIMEOUT 120)
