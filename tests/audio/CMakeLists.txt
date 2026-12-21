# SPDX-License-Identifier: GPL-3.0-or-later
# The lock-free OS audio thread seam (code/audio/s_thread.c). The stress test pushes a million records across two
# threads and runs the seam against its 1 ms thread, so cmake/test_layers.cmake moves it to the slice layer.
foreach(module s_thread s_thread_stress)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_sthread)
    rw_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
endforeach()
set_tests_properties(s_thread_stress PROPERTIES TIMEOUT 120)
get_property(module_tests DIRECTORY PROPERTY TESTS)
if(module_tests)
    set_tests_properties(${module_tests} PROPERTIES LABELS unit)
endif()
