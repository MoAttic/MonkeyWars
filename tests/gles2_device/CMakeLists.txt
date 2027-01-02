# SPDX-License-Identifier: GPL-3.0-or-later
# The OpenGL ES 2.0 device of the Tiny target. gles2_state proves its rules with no GPU. The picture tests draw the same scenes
# on both OpenGL ES devices and on the desktop device, in SDL's offscreen video driver, and compare them pixel by pixel.
# reaching_lights proves that no lit draw steps through the lights of the whole level. gles3_program proves which program a draw of the phone runs, and device_budget_gles3 what a frame costs there.
# sdl_program proves the same choice of the desktop, and sdl_keeps that its programs for solid walls hold no discard.
# cmake/test_layers.cmake moves the picture tests to the slice layer. A machine without the devices fails them.
add_executable(test_gles2_state test_gles2_state.c)
target_include_directories(test_gles2_state PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_gles2_state PRIVATE rw_engine)
rw_warnings(test_gles2_state)
add_test(NAME gles2_state COMMAND test_gles2_state)
set_tests_properties(gles2_state PROPERTIES LABELS unit TIMEOUT 10)
add_executable(test_reaching_lights test_reaching_lights.c)
target_include_directories(test_reaching_lights PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_reaching_lights PRIVATE rw_engine)
rw_warnings(test_reaching_lights)
add_test(NAME reaching_lights COMMAND test_reaching_lights)
set_tests_properties(reaching_lights PROPERTIES LABELS unit TIMEOUT 10)
add_executable(test_gles3_program test_gles3_program.c)
target_include_directories(test_gles3_program PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_gles3_program PRIVATE rw_engine)
rw_warnings(test_gles3_program)
add_test(NAME gles3_program COMMAND test_gles3_program rules)
set_tests_properties(gles3_program PROPERTIES LABELS unit TIMEOUT 10)
add_executable(test_sdl_program test_sdl_program.c)
target_include_directories(test_sdl_program PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_sdl_program PRIVATE rw_engine)
rw_warnings(test_sdl_program)
add_test(NAME sdl_program COMMAND test_sdl_program)
set_tests_properties(sdl_program PROPERTIES LABELS unit TIMEOUT 10)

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
    # Mesa compiles each shader for the processor, most of the time of these tests. The runs of a tree share the results.
    set(home "${CMAKE_CURRENT_BINARY_DIR}/${device}")
    set(environment "SDL_VIDEODRIVER=offscreen" "SDL_AUDIODRIVER=dummy" "XDG_CONFIG_HOME=${home}/config"
        "XDG_DATA_HOME=${home}/data" "MESA_SHADER_CACHE_DIR=${PROJECT_BINARY_DIR}/mesa-shaders")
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
    target_link_libraries(test_device_pictures_${device} PRIVATE rage_gl_passes "${RAGE_GLESV2_HOST}")
    # clang-tidy reads the device's unit after a build of rage_shaders alone.
    add_custom_target(rage_shaders_pictures_${device} DEPENDS ${headers})
    add_dependencies(rage_shaders rage_shaders_pictures_${device})
    add_test(NAME device_pictures_same_${device} COMMAND test_device_pictures_${device} compare
        "${CMAKE_CURRENT_BINARY_DIR}/desktop.rgb" "${CMAKE_CURRENT_BINARY_DIR}/${device}.rgb")
    set_tests_properties(device_pictures_same_${device} PROPERTIES LABELS unit TIMEOUT 60 FIXTURES_REQUIRED device_pictures)
endforeach()
# The software device draws the same scenes with no driver at all.
rage_device_pictures(soft "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_soft.c" ${RAGE_SOFT_SOURCES})
add_test(NAME device_pictures_same_soft COMMAND test_device_pictures_soft compare
    "${CMAKE_CURRENT_BINARY_DIR}/desktop.rgb" "${CMAKE_CURRENT_BINARY_DIR}/soft.rgb")
set_tests_properties(device_pictures_same_soft PROPERTIES LABELS unit TIMEOUT 60 FIXTURES_REQUIRED device_pictures)
# The texts that Android embeds, held to the rules of GLSL ES 3.00. The driver of the host takes more than a phone does.
set(joined "${CMAKE_CURRENT_BINARY_DIR}/gles3-joined")
file(MAKE_DIRECTORY "${joined}")
add_test(NAME gles3_texts COMMAND test_gles3_program texts "${CMAKE_CURRENT_BINARY_DIR}/gles3-texts" "${joined}")
set_tests_properties(gles3_texts PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP gles3_texts)
foreach(shader triangle_vert shadow_vert shadow_frag plain plain_solid combiner combiner_solid glyph fxaa lit lit_solid
        lit_combiner lit_combiner_solid quiet_wall quiet_wall_solid flat
        lit_wall lit_wall_solid lit_combiner_wall lit_combiner_wall_solid
        lit_body lit_body_solid lit_combiner_body lit_combiner_body_solid
        lit_weapon lit_weapon_solid lit_combiner_weapon lit_combiner_weapon_solid
        lit_preview lit_preview_solid lit_combiner_preview lit_combiner_preview_solid
        lit_rig lit_rig_solid lit_combiner_rig lit_combiner_rig_solid
        lit_rig_weapon lit_rig_weapon_solid lit_combiner_rig_weapon lit_combiner_rig_weapon_solid
        lit_self lit_self_solid lit_combiner_self lit_combiner_self_solid
        lit_thing lit_thing_solid lit_combiner_thing lit_combiner_thing_solid)
    set(stage frag)
    if(shader MATCHES "_vert$")
        set(stage vert)
    endif()
    add_test(NAME gles3_text_${shader} COMMAND "${GLSLANG_VALIDATOR}" -S ${stage} "${joined}/${shader}.glsl")
    set_tests_properties(gles3_text_${shader} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED gles3_texts)
endforeach()
# A phone skips hidden pixels only behind a program that cannot drop one, so these hold no discard once their lines are chosen.
foreach(shader plain_solid combiner_solid lit_solid lit_combiner_solid quiet_wall_solid flat glyph fxaa
        lit_wall_solid lit_combiner_wall_solid lit_body_solid
        lit_combiner_body_solid lit_weapon_solid lit_combiner_weapon_solid
        lit_preview_solid lit_combiner_preview_solid
        lit_rig_solid lit_combiner_rig_solid
        lit_rig_weapon_solid lit_combiner_rig_weapon_solid
        lit_self_solid lit_combiner_self_solid
        lit_thing_solid lit_combiner_thing_solid)
    add_test(NAME gles3_keeps_${shader} COMMAND "${GLSLANG_VALIDATOR}" -E -S frag "${joined}/${shader}.glsl")
    set_tests_properties(gles3_keeps_${shader} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED gles3_texts
        PASS_REGULAR_EXPRESSION "void main" FAIL_REGULAR_EXPRESSION "discard")
endforeach()

# The desktop's programs for solid walls, as CMake joined them for the compiler.
foreach(shader program low medium high)
    add_test(NAME sdl_keeps_wall_${shader}
        COMMAND "${GLSLANG_VALIDATOR}" -E -S frag "${PROJECT_BINARY_DIR}/generated/triangle_wall_${shader}_solid_frag.glsl")
    set_tests_properties(sdl_keeps_wall_${shader} PROPERTIES LABELS unit TIMEOUT 10
        PASS_REGULAR_EXPRESSION "void main" FAIL_REGULAR_EXPRESSION "discard")
endforeach()

# The cost of a frame on the phone's device.The device is a part of the program, so its profiler marks are on in every build,
# the timer of its GPU passes is a part of it too, and its glTexImage2D is the one of the test, which also hands the MoTech device the function that drops a framebuffer.
set(target test_device_budget_gles3)
add_executable(${target} test_device_budget.c "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gl.c"
    "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_gles3.c" "${motech_SOURCE_DIR}/plugins/profiler/src/gl.c" ${headers})
target_include_directories(${target} PRIVATE "${motech_SOURCE_DIR}/plugins/profiler/include")
target_include_directories(${target} BEFORE PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/gles3-texts")
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE glTexImage2D=Test_TexImage2D)
rage_wrap_calls(${target} SDL_GL_GetProcAddress)
target_compile_options(${target} PRIVATE -UMOTECH_PROFILE -DMOTECH_PROFILE=1)
# A build with the profiler has the engine's marks on too, so the draw that shows the picture is counted as well.
target_compile_definitions(${target} PRIVATE TEST_SHOW_DRAWS=$<BOOL:${RAGE_PROFILER}>)
target_link_libraries(${target} PRIVATE rw_engine motech_frame_budget ${RAGE_SDL_TARGET} "${RAGE_GLESV2_HOST}")
rw_warnings(${target})
add_test(NAME device_budget_gles3 COMMAND ${target})
get_test_property(device_pictures_gles3 ENVIRONMENT budget_environment)
set_tests_properties(device_budget_gles3 PROPERTIES LABELS unit TIMEOUT 120 ENVIRONMENT "${budget_environment}")

# The verdict of tools/android/profile_budget.awk on a run inside the budget, on a slow one and on one that was killed.
find_program(RAGE_AWK awk REQUIRED)
set(budget "${PROJECT_SOURCE_DIR}/tools/android/profile_budget.awk")
foreach(run good slow killed)
    add_test(NAME android_profile_budget_${run}
        COMMAND "${RAGE_AWK}" -f "${budget}" "${CMAKE_CURRENT_SOURCE_DIR}/profile/${run}.jsonl"
            "${CMAKE_CURRENT_SOURCE_DIR}/profile/${run}.txt")
    set_tests_properties(android_profile_budget_${run} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
set_tests_properties(android_profile_budget_good PROPERTIES FAIL_REGULAR_EXPRESSION "over budget|no verdict"
    PASS_REGULAR_EXPRESSION "frames=2 fps=60.1 wall_p95_ms=16.7 gpu_p95_ms=9.1 draws_max=131 passes_max=38 readbacks=0")
set_tests_properties(android_profile_budget_slow PROPERTIES
    PASS_REGULAR_EXPRESSION "over budget: gpu_p95_ms 32.1.*over budget: readbacks 1" FAIL_REGULAR_EXPRESSION "over budget: wall")
set_tests_properties(android_profile_budget_killed PROPERTIES PASS_REGULAR_EXPRESSION "no verdict")

# The verdict of tools/android/frame_budget.awk on the log of a release: a fast match, a slow one and one that never started.
foreach(run good slow menu)
    add_test(NAME android_frame_budget_${run}
        COMMAND "${RAGE_AWK}" -f "${PROJECT_SOURCE_DIR}/tools/android/frame_budget.awk"
            "${CMAKE_CURRENT_SOURCE_DIR}/frames/${run}.log")
    set_tests_properties(android_frame_budget_${run} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
set_tests_properties(android_frame_budget_good PROPERTIES FAIL_REGULAR_EXPRESSION "over budget|no verdict"
    PASS_REGULAR_EXPRESSION "seconds=2 pictures=120 frame_mean_ms=16.6 frame_slow_ms=18.1")
set_tests_properties(android_frame_budget_slow PROPERTIES
    PASS_REGULAR_EXPRESSION "over budget: frame_mean_ms 36.0.*over budget: frame_slow_ms 38.1")
set_tests_properties(android_frame_budget_menu PROPERTIES PASS_REGULAR_EXPRESSION "no verdict")
