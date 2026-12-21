# SPDX-License-Identifier: GPL-3.0-or-later
# Canonical co-located unit tests for a code subsystem. cmake/test_discovery.cmake adds this directory because it holds a
# CMakeLists.txt under code/<subsys>/tests, and labels every test declared here unit. Copy this file for a new subsystem.
foreach(module interp draw aspect present pause_freeze)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_renderer)
    target_include_directories(test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${module})
    add_test(NAME renderer_${module} COMMAND test_${module})
endforeach()

# The renderer units of the native build: the frame queue, the image cache and the GPU device targets.
if(NOT RAGE_N64COMPAT_ONLY)
    foreach(module renderer ui_draw interp_camera state)
        add_executable(r_test_${module} test_${module}.c)
        target_link_libraries(r_test_${module} PRIVATE rw_common rw_renderer rw_sound rw_input)
        target_include_directories(r_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        rw_warnings(r_test_${module})
        add_test(NAME r_test_${module} COMMAND r_test_${module})
    endforeach()
    # The MoTech renderer plugin on a fake platform, bound with r_smp 0 and again with r_smp 1 inside one run. No engine is
    # created, so Sys_Host answers nullptr and the plugin logs to stderr.
    add_executable(r_test_plugin test_r_plugin.c)
    target_link_libraries(r_test_plugin PRIVATE rw_renderer rw_platform)
    target_include_directories(r_test_plugin PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(r_test_plugin)
    add_test(NAME r_test_plugin COMMAND r_test_plugin)
    # The immutable frame packet queue between the simulation and present threads. The stress test runs two threads for
    # twenty thousand frames per mode, so cmake/test_layers.cmake moves it to the slice layer.
    foreach(module framequeue framequeue_stress)
        add_executable(r_test_${module} test_${module}.c)
        target_link_libraries(r_test_${module} PRIVATE rw_framequeue)
        target_include_directories(r_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        rw_warnings(r_test_${module})
        add_test(NAME r_test_${module} COMMAND r_test_${module})
    endforeach()
    set_tests_properties(r_test_framequeue_stress PROPERTIES TIMEOUT 120)
    # Async image decoding on the worker pool, as the PNG texture packs load.
    add_executable(r_test_imagecache test_imagecache.c)
    target_link_libraries(r_test_imagecache PRIVATE rw_imagecache)
    target_include_directories(r_test_imagecache PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(r_test_imagecache)
    add_test(NAME r_test_imagecache COMMAND r_test_imagecache)
    # Missing displays fail this separate device target; they never silently skip it.
    add_executable(r_test_gpu test_gpu.c)
    target_link_libraries(r_test_gpu PRIVATE rw_renderer rw_platform)
    rw_warnings(r_test_gpu)
    add_executable(r_test_transition_capture test_transition_capture.c)
    target_link_libraries(r_test_transition_capture PRIVATE rw_renderer rw_platform)
    rw_warnings(r_test_transition_capture)
    add_custom_target(check-gpu
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_gpu.sh"
            "$<TARGET_FILE:r_test_gpu>" "${CMAKE_CURRENT_BINARY_DIR}/gpu"
        DEPENDS r_test_gpu
        VERBATIM)
endif()

# The renderer units that run against the compat library, with the shim's fake host and platform. They are declared here so
# a build without the library skips them.
if(TARGET n64compat)
    foreach(t render model_capture queue list present present_mesh frame_interp pause console
              host sky glyph_digits)
        add_executable(r_test_${t} test_r_${t}.c)
        target_link_libraries(r_test_${t} PRIVATE n64compat m)
        target_compile_options(r_test_${t} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
        add_test(NAME r_test_${t} COMMAND r_test_${t})
    endforeach()
    # A Trials menu frame writes every pixel of the backbuffer on every swap (issue 7).
    add_executable(r_test_trials_present test_r_trials_present.c)
    target_link_libraries(r_test_trials_present PRIVATE n64compat m)
    target_compile_options(r_test_trials_present PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME r_test_trials_present COMMAND r_test_trials_present)
    set_tests_properties(r_test_trials_present PROPERTIES TIMEOUT 5)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
        # The link wraps malloc, calloc and realloc so the test counts the allocations of a steady frame.
        add_executable(r_test_present_reuse test_r_present_reuse.c)
        target_link_libraries(r_test_present_reuse PRIVATE n64compat m)
        target_compile_options(r_test_present_reuse PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
        target_link_options(r_test_present_reuse PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
        add_test(NAME r_test_present_reuse COMMAND r_test_present_reuse)
    endif()
    # r_smp: the host's render thread on a fake platform (renderer/r_smp.c).
    if(TARGET rw_simloop)
        add_executable(r_test_smp test_r_smp.c)
        target_link_libraries(r_test_smp PRIVATE n64compat)
        target_compile_options(r_test_smp PRIVATE -Wall -Wextra -Werror -UNDEBUG)
        add_test(NAME r_test_smp COMMAND r_test_smp)
    endif()
endif()

# The light units build their own sources and need no compat library. The shim include directory serves the fake headers.
if(TARGET n64compat AND NOT RAGE_DECOMP_COVERAGE)
    function(r_test_light name)
        add_executable(r_test_${name} test_r_${name}.c ${ARGN})
        target_include_directories(r_test_${name} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
        target_compile_options(r_test_${name} PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(r_test_${name} PRIVATE Threads::Threads m)
        target_compile_features(r_test_${name} PRIVATE c_std_11)
        if(N64C_M32)
            target_compile_options(r_test_${name} PRIVATE -m32)
            target_link_options(r_test_${name} PRIVATE -m32)
        endif()
        add_test(NAME r_test_${name} COMMAND r_test_${name})
        set_tests_properties(r_test_${name} PROPERTIES TIMEOUT 10)
    endfunction()
    r_test_light(lights ../r_lights.c ../r_lava_lights.c)
    r_test_light(particle_lights ../r_particle_lights.c ../r_lights.c)
endif()

# The gameplay field of view projection against the real lens code.
if(TARGET n64compat)
    add_executable(r_test_fov_projection test_fov_projection.c)
    target_link_libraries(r_test_fov_projection PRIVATE n64compat)
    target_compile_options(r_test_fov_projection PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
        target_link_options(r_test_fov_projection PRIVATE -no-pie)
    endif()
    add_test(NAME r_fov_projection COMMAND r_test_fov_projection)
    set_tests_properties(r_fov_projection PROPERTIES LABELS unit)
endif()
