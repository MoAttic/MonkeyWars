# SPDX-License-Identifier: GPL-3.0-or-later
# The OpenGL ES 2.0 device of the Tiny target. gles2_state proves its rules with no GPU. The picture tests draw the same scenes
# on both OpenGL ES devices and on the desktop device, in SDL's offscreen video driver, and compare them pixel by pixel.
# cmake/test_layers.cmake moves the picture tests to the slice layer. A machine without the devices fails them.
add_executable(test_gles2_state test_gles2_state.c)
target_include_directories(test_gles2_state PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_gles2_state PRIVATE rw_engine)
rw_warnings(test_gles2_state)
add_test(NAME gles2_state COMMAND test_gles2_state)
set_tests_properties(gles2_state PROPERTIES LABELS unit TIMEOUT 10)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT RAGE_GPU STREQUAL "sdl")
    return()
endif()
function(rage_device_pictures device)
    set(target test_device_pictures_${device})
    add_executable(${target} test_device_pictures.c ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine ${RAGE_SDL_TARGET})
    rw_warnings(${target})
    add_test(NAME device_pictures_${device} COMMAND ${target} draw "${CMAKE_CURRENT_BINARY_DIR}/${device}.rgb")
    set(home "${CMAKE_CURRENT_BINARY_DIR}/${device}")
    set(environment "SDL_VIDEODRIVER=offscreen" "SDL_AUDIODRIVER=dummy" "XDG_CONFIG_HOME=${home}/config"
        "XDG_DATA_HOME=${home}/data")
    if(RAGE_SANITIZERS)
        list(APPEND environment "LSAN_OPTIONS=suppressions=${PROJECT_SOURCE_DIR}/tests/smp_parity/lsan-driver.txt")
        if(device MATCHES "^gles")
            list(APPEND environment "LD_PRELOAD=libEGL.so.1 libEGL_mesa.so.0 libGLESv2.so.2")
        endif()
    endif()
    set_tests_properties(device_pictures_${device} PROPERTIES LABELS unit TIMEOUT 600 FIXTURES_SETUP device_pictures
        ENVIRONMENT "${environment}")
endfunction()
find_library(RAGE_GLESV2_HOST GLESv2 REQUIRED)
rage_device_pictures(desktop)
foreach(device gles2 gles3)
    set(texts "${CMAKE_CURRENT_BINARY_DIR}/${device}-texts")
    rage_shaders_es(${device} "${texts}" headers)
    # This device's Sys_GpuBackend comes before the desktop one of the renderer library, which is then not linked.
    rage_device_pictures(${device} "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gl.c"
        "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_${device}.c" ${headers})
    target_include_directories(test_device_pictures_${device} BEFORE PRIVATE "${texts}")
    target_link_libraries(test_device_pictures_${device} PRIVATE "${RAGE_GLESV2_HOST}")
    # clang-tidy reads the device's unit after a build of rage_shaders alone.
    add_custom_target(rage_shaders_pictures_${device} DEPENDS ${headers})
    add_dependencies(rage_shaders rage_shaders_pictures_${device})
    add_test(NAME device_pictures_same_${device} COMMAND test_device_pictures_${device} compare
        "${CMAKE_CURRENT_BINARY_DIR}/desktop.rgb" "${CMAKE_CURRENT_BINARY_DIR}/${device}.rgb")
    set_tests_properties(device_pictures_same_${device} PROPERTIES LABELS unit TIMEOUT 60 FIXTURES_REQUIRED device_pictures)
endforeach()
# The texts that Android embeds, held to the rules of GLSL ES 3.00. The driver of the host takes more than a phone does.
foreach(shader triangle_vert triangle_frag shadow_vert shadow_frag)
    string(REGEX REPLACE "^.*_" "" stage "${shader}")
    add_test(NAME gles3_text_${shader}
        COMMAND "${GLSLANG_VALIDATOR}" -S ${stage} "${CMAKE_CURRENT_BINARY_DIR}/gles3-texts/${shader}.glsl")
    set_tests_properties(gles3_text_${shader} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
