# SPDX-License-Identifier: GPL-3.0-or-later
# interp, native, aspect, present and pause_freeze live in code/renderer/tests, which cmake/test_discovery.cmake adds.
foreach(module renderer ui_draw interp_camera state)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_common rw_renderer rw_sound rw_input)
    rw_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
endforeach()
# The immutable frame packet queue between the simulation and present threads. The stress test runs two threads for
# twenty thousand frames per mode, so cmake/test_layers.cmake moves it to the slice layer.
foreach(module framequeue framequeue_stress)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_framequeue)
    rw_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
endforeach()
set_tests_properties(framequeue_stress PROPERTIES TIMEOUT 120)
# Async image decoding on the worker pool, as the PNG texture packs load.
add_executable(test_imagecache test_imagecache.c)
target_link_libraries(test_imagecache PRIVATE rw_imagecache)
rw_warnings(test_imagecache)
add_test(NAME imagecache COMMAND test_imagecache)
# Missing displays fail this separate device target; they never silently skip it.
add_executable(test_gpu test_gpu.c)
target_link_libraries(test_gpu PRIVATE rw_renderer rw_platform)
rw_warnings(test_gpu)
add_executable(test_transition_capture test_transition_capture.c)
target_link_libraries(test_transition_capture PRIVATE rw_renderer rw_platform)
rw_warnings(test_transition_capture)
add_custom_target(check-gpu
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_gpu.sh"
        "$<TARGET_FILE:test_gpu>" "${CMAKE_CURRENT_BINARY_DIR}/gpu"
    DEPENDS test_gpu
    VERBATIM)
get_property(module_tests DIRECTORY PROPERTY TESTS)
if(module_tests)
    set_tests_properties(${module_tests} PROPERTIES LABELS unit)
endif()
