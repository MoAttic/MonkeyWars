# SPDX-License-Identifier: GPL-3.0-or-later
# The OS thread primitives and the bounded worker pool (code/sys/sys_thread.c, sys_jobs.c). The stress test floods the
# pool from many threads, so cmake/test_layers.cmake moves it to the slice layer.
foreach(module sys_thread sys_jobs sys_jobs_stress)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_thread)
    rw_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
endforeach()
set_tests_properties(sys_jobs_stress PROPERTIES TIMEOUT 120)
get_property(module_tests DIRECTORY PROPERTY TESTS)
if(module_tests)
    set_tests_properties(${module_tests} PROPERTIES LABELS unit)
endif()
