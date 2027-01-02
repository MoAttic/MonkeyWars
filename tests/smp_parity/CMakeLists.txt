# SPDX-License-Identifier: GPL-3.0-or-later
# r_smp 0 against r_smp 1 on a real GPU device: the renderer plugin over the real platform layer, in SDL's offscreen video
# driver. smp_parity compares every picture of the scenes, smp_switch turns the render thread on and off between frames, and
# smp_shown finds each picture in what the MoTech device shows. OpenGL ES 2.0 shows its picture without that device.
# The GLES programs run the OpenGL ES devices on the host's EGL, the ones whose context moves between the threads. The scenes
# are drawn without lights and with one sample on a device that has no more.
# cmake/test_layers.cmake moves the tests to the slice layer. A machine without the device fails them.
function(rage_smp_parity device renderer)
    set(target test_smp_parity_${device})
    add_executable(${target} test_smp_parity.c ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine ${RAGE_SDL_TARGET})
    target_compile_definitions(${target} PRIVATE "SMP_TEST_RENDERER=\"${renderer}\"")
    rw_warnings(${target})
    target_link_options(${target} PRIVATE "LINKER:--wrap=Sys_ThreadStart" "LINKER:--wrap=Sys_ThreadJoin")
    # Mesa compiles each shader for the processor, most of the time of these tests. The runs of a tree share the results.
    set(home "${CMAKE_CURRENT_BINARY_DIR}/${device}")
    set(environment "SDL_VIDEODRIVER=offscreen" "SDL_AUDIODRIVER=dummy" "XDG_CONFIG_HOME=${home}/config"
        "XDG_DATA_HOME=${home}/data" "MESA_SHADER_CACHE_DIR=${PROJECT_BINARY_DIR}/mesa-shaders")
    if(RAGE_THREAD_SANITIZER)
        list(APPEND environment "TSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/tsan-driver.txt")
    elseif(RAGE_SANITIZERS)
        list(APPEND environment "LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan-driver.txt")
        if(device MATCHES "^gles")
            list(APPEND environment "LD_PRELOAD=libEGL.so.1 libEGL_mesa.so.0 libGLESv2.so.2")
        endif()
    endif()
    set(modes parity switch)
    set(presenter_vulkan motech_sdl3_gpu_api)
    set(presenter_gles motech_gpu_gl_api)
    if(DEFINED presenter_${device})
        list(APPEND modes shown)
        target_compile_definitions(${target} PRIVATE "SMP_TEST_PRESENTER=\"${presenter_${device}}\"")
        target_link_options(${target} PRIVATE "LINKER:--wrap=${presenter_${device}}")
    endif()
    foreach(mode ${modes})
        add_test(NAME smp_${mode}_${device} COMMAND ${target} ${mode})
        set_tests_properties(smp_${mode}_${device} PROPERTIES LABELS "unit;threads" TIMEOUT 600
            ENVIRONMENT "${environment}")
    endforeach()
    set_property(GLOBAL APPEND PROPERTY RAGE_THREAD_TESTS ${target})
endfunction()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return() # the test watches the render thread through GNU linker wraps
endif()
rage_smp_parity(vulkan vulkan)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    find_library(RAGE_GLESV2_HOST GLESv2 REQUIRED)
    set(es3_dir "${CMAKE_CURRENT_BINARY_DIR}/es3")
    rage_shaders_es(gles3 "${es3_dir}" es3_headers)
    # This device's Sys_GpuBackend comes before the desktop one of the renderer library, which is then not linked.
    rage_smp_parity(gles opengl "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gl.c" "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gles3.c"
        ${es3_headers})
    target_include_directories(test_smp_parity_gles BEFORE PRIVATE "${es3_dir}")
    target_link_libraries(test_smp_parity_gles PRIVATE rage_gl_passes "${RAGE_GLESV2_HOST}")
    set(es2_dir "${CMAKE_CURRENT_BINARY_DIR}/es2")
    rage_shaders_es(gles2 "${es2_dir}" es2_headers)
    # clang-tidy reads the units of both devices after a build of rage_shaders alone.
    add_custom_target(rage_shaders_es DEPENDS ${es3_headers} ${es2_headers})
    add_dependencies(rage_shaders rage_shaders_es)
    rage_smp_parity(gles2 opengl "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gl.c" "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gles2.c"
        ${es2_headers})
    target_include_directories(test_smp_parity_gles2 BEFORE PRIVATE "${es2_dir}")
    target_link_libraries(test_smp_parity_gles2 PRIVATE rage_gl_passes "${RAGE_GLESV2_HOST}")
endif()

# The programs of the label threads, which a thread sanitizer tree builds and runs.
get_property(parity_targets GLOBAL PROPERTY RAGE_THREAD_TESTS)
add_custom_target(thread_tests DEPENDS ${parity_targets} r_test_r_smp r_test_framequeue r_test_framequeue_stress
    r_test_r_model r_test_plugin sys_test_thread sys_test_jobs sys_test_jobs_stress)
set_property(TEST r_test_r_smp r_test_framequeue r_test_framequeue_stress r_test_r_model r_test_plugin r_test_plugin_smp
    DIRECTORY "${PROJECT_SOURCE_DIR}/code/renderer/tests" APPEND PROPERTY LABELS threads)
set_property(TEST sys_test_thread sys_test_jobs sys_test_jobs_stress
    DIRECTORY "${PROJECT_SOURCE_DIR}/code/sys/tests" APPEND PROPERTY LABELS threads)
