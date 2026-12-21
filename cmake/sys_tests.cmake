# SPDX-License-Identifier: GPL-3.0-or-later
# The platform and renderer tests that need the whole engine group (the window, audio, video and pipeline paths with no
# display, and the GPU draw readback). Their sources sit in code/sys/tests and code/renderer/tests.
function(rage_engine_test name source)
    cmake_parse_arguments(PARSE_ARGV 2 test "NO_TEST" "TIMEOUT;LABELS" "ENVIRONMENT;ARGS")
    add_executable(${name} "${source}")
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
        "${PROJECT_SOURCE_DIR}/tests/glyph_reference")
    target_link_libraries(${name} PRIVATE rw_engine ${RAGE_SDL_TARGET})
    rw_warnings(${name})
    if(NOT test_NO_TEST)
        add_test(NAME ${name} COMMAND ${name} ${test_ARGS})
        if(NOT test_LABELS)
            set(test_LABELS unit)
        endif()
        set_tests_properties(${name} PROPERTIES LABELS "${test_LABELS}")
        if(test_TIMEOUT)
            set_tests_properties(${name} PROPERTIES TIMEOUT ${test_TIMEOUT})
        endif()
        if(test_ENVIRONMENT)
            set_tests_properties(${name} PROPERTIES ENVIRONMENT "${test_ENVIRONMENT}")
        endif()
    endif()
endfunction()

set(dummy_env "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
rage_engine_test(sys_test_hooks code/sys/tests/test_sys_hooks.c ENVIRONMENT "${dummy_env}")
rage_engine_test(sys_test_audio_exit code/sys/tests/test_sys_audio_exit.c TIMEOUT 30 ENVIRONMENT "${dummy_env}")
rage_engine_test(sys_test_probe_frames code/sys/tests/probe_sys_frames.c NO_TEST)
add_test(NAME sys_test_pipeline_prewarm COMMAND sys_test_probe_frames)
set_tests_properties(sys_test_pipeline_prewarm PROPERTIES LABELS unit TIMEOUT 120 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE
    ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy")
foreach(name progress_bar prewarm_pace prewarm_budget pipeline_states frame_ring video_window)
    rage_engine_test(sys_test_${name} code/sys/tests/test_sys_${name}.c)
endforeach()

# Native draws through the GPU backend, read back from the frame. It needs a Vulkan device, so it
# carries the image label and not the unit one. SDL's offscreen video driver gives it a window without a display.
set(gpu_env "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy")
rage_engine_test(r_test_draw_gpu code/renderer/tests/test_draw_gpu.c LABELS image ENVIRONMENT "${gpu_env}"
    ARGS "${CMAKE_CURRENT_BINARY_DIR}/native-gpu")
rage_engine_test(r_test_draw_modes code/renderer/tests/test_draw_modes.c LABELS image ENVIRONMENT "${gpu_env}")
# Frame time of the backend for one to four players. A measurement tool, not a test.
rage_engine_test(bench_draw_frames code/renderer/tests/bench_draw_frames.c NO_TEST)
