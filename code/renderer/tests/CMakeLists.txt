# SPDX-License-Identifier: GPL-3.0-or-later
# Canonical co-located unit tests for a code subsystem. cmake/test_discovery.cmake adds this directory because it holds a
# CMakeLists.txt under code/<subsys>/tests, and labels every test declared here unit. Copy this file for a new subsystem.
foreach(module interp draw coalesce r_fog r_fog_range aspect present pause_freeze r_decals r_outline r_smoke fog_depth
        soft_depth eviction gpu_share)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_renderer)
    target_include_directories(test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${module})
    add_test(NAME renderer_${module} COMMAND test_${module})
endforeach()

# The lists of lights that the devices with lights plan (sys_gpu_plan.h). The OpenGL ES 2.0 device draws none.
if(NOT RAGE_GPU STREQUAL "gles2")
    add_executable(test_gpu_plans test_gpu_plans.c)
    target_link_libraries(test_gpu_plans PRIVATE rw_renderer)
    target_include_directories(test_gpu_plans PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_gpu_plans)
    add_test(NAME renderer_gpu_plans COMMAND test_gpu_plans)
    # The order in which the walls of a view draw (sys_gpu_order.h).
    add_executable(test_gpu_order test_gpu_order.c)
    target_link_libraries(test_gpu_order PRIVATE rw_renderer)
    target_include_directories(test_gpu_order PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_gpu_order)
    add_test(NAME renderer_gpu_order COMMAND test_gpu_order)
endif()

# The renderer units of the native build: the frame queue, the image cache and the GPU device targets.
foreach(module renderer interp_camera)
    add_executable(r_test_${module} test_${module}.c)
    target_link_libraries(r_test_${module} PRIVATE rw_engine)
    target_include_directories(r_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(r_test_${module})
    add_test(NAME r_test_${module} COMMAND r_test_${module})
endforeach()
# The world target and the UI over it under a fixed render resolution, on a fake platform.
add_executable(r_test_composite test_r_composite.c)
target_link_libraries(r_test_composite PRIVATE rw_engine)
target_include_directories(r_test_composite PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(r_test_composite)
add_test(NAME r_test_composite COMMAND r_test_composite)
# The MoTech renderer plugin on a fake platform: r_test_plugin binds with r_smp 0. r_test_plugin_smp binds with r_smp 1 and
# starts real render threads, so cmake/test_layers.cmake moves it to the slice layer.
add_executable(r_test_plugin test_r_plugin.c)
target_link_libraries(r_test_plugin PRIVATE rw_engine)
target_include_directories(r_test_plugin PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(r_test_plugin)
add_test(NAME r_test_plugin COMMAND r_test_plugin inline)
add_test(NAME r_test_plugin_smp COMMAND r_test_plugin smp)
# The immutable frame packet queue between the simulation and present threads. The stress test runs two threads for
# twenty thousand frames per mode, so cmake/test_layers.cmake moves it to the slice layer.
foreach(module framequeue framequeue_stress)
    add_executable(r_test_${module} test_${module}.c)
    target_link_libraries(r_test_${module} PRIVATE rw_engine)
    target_include_directories(r_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(r_test_${module})
    add_test(NAME r_test_${module} COMMAND r_test_${module})
endforeach()
set_tests_properties(r_test_framequeue_stress PROPERTIES TIMEOUT 120)
# Async image decoding on the worker pool, as the PNG texture packs load.
add_executable(r_test_imagecache test_imagecache.c)
target_link_libraries(r_test_imagecache PRIVATE rw_engine)
target_include_directories(r_test_imagecache PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(r_test_imagecache)
add_test(NAME r_test_imagecache COMMAND r_test_imagecache)
# Missing displays fail this separate device target; they never silently skip it.
add_executable(r_test_gpu test_gpu.c)
target_link_libraries(r_test_gpu PRIVATE rw_engine)
rw_warnings(r_test_gpu)
# Native models, ribbons and sky on a fake platform. Each binary binds the plugin with r_smp 0 and again with r_smp 1.
# The host on a fake platform: events, lifecycle, display, present and capture.
# The HUD text path: glyph advances through r_font, r_glyph and r_hud, run at r_smp 0 and 1 inside the binary.
foreach(module r_model r_host r_smp hud_text r_world)
    add_executable(r_test_${module} test_${module}.c)
    target_link_libraries(r_test_${module} PRIVATE rw_engine)
    target_include_directories(r_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(r_test_${module})
    add_test(NAME r_test_${module} COMMAND r_test_${module})
endforeach()
# The dynamic light sidecar with the lava glow, the walls of the level light and its floating platforms, the particle light tables, the prop lights,
# the prop glow and the digit layout.
foreach(module r_lights r_level_light r_level_hang r_particle_lights r_prop_lights r_prop_glow r_glyph_digits)
    add_executable(r_test_${module} test_${module}.c)
    target_link_libraries(r_test_${module} PRIVATE rw_engine)
    target_include_directories(r_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(r_test_${module})
    add_test(NAME r_test_${module} COMMAND r_test_${module})
endforeach()
# The gpu_check tool of cmake/tool_tests.cmake runs the device binary and judges its frame.
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    add_custom_target(check-gpu
        COMMAND gpu_check "$<TARGET_FILE:r_test_gpu>" "${CMAKE_CURRENT_BINARY_DIR}/gpu"
        DEPENDS r_test_gpu
        VERBATIM)
endif()
