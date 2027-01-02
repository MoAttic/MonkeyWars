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
        if(test_LABELS)
            set_tests_properties(${name} PROPERTIES LABELS "${test_LABELS}")
        else()
            set_tests_properties(${name} PROPERTIES LABELS unit)
        endif()
        if(test_TIMEOUT)
            set_tests_properties(${name} PROPERTIES TIMEOUT ${test_TIMEOUT})
        endif()
        if(test_ENVIRONMENT)
            set_tests_properties(${name} PROPERTIES ENVIRONMENT "${test_ENVIRONMENT}")
        endif()
    endif()
endfunction()

rage_engine_test(sys_test_hooks code/sys/tests/test_sys_hooks.c)
rage_engine_test(sys_test_display code/sys/tests/test_sys_display.c)
# The D3D12 descriptor functions of SDL3 as cmake/sdl3_d3d12.cmake patched them, over a faked device.
if(NOT RAGE_ANDROID)
    add_executable(sys_test_gpu_d3d12_heap code/sys/tests/test_sys_gpu_d3d12_heap.c)
    target_include_directories(sys_test_gpu_d3d12_heap PRIVATE "${CMAKE_BINARY_DIR}/rage-sdl3"
        "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(sys_test_gpu_d3d12_heap)
    add_test(NAME sys_test_gpu_d3d12_heap COMMAND sys_test_gpu_d3d12_heap)
    set_tests_properties(sys_test_gpu_d3d12_heap PROPERTIES LABELS unit TIMEOUT 10)
endif()

# Both run over a faked SDL, so no video, audio or input driver starts.
function(rage_wrap_calls target)
    foreach(symbol IN LISTS ARGN)
        target_link_options(${target} PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
endfunction()
rage_wrap_calls(sys_test_hooks SDL_Init SDL_Quit SDL_PollEvent SDL_GetKeyboardFocus SDL_GetWindowFlags SDL_HasMouse
    SDL_ShowCursor SDL_HideCursor SDL_SetWindowRelativeMouseMode Sys_PathsInit Sys_PathsShutdown Sys_UserPath
    Sys_VideoInit Sys_VideoShutdown Sys_InputShutdown SDL_GetMouseState SDL_GetMouseFocus SDL_GetWindowSize
    SDL_SetCursor SDL_CreateColorCursor SDL_DestroyCursor SDL_GetDefaultCursor
    Sys_RenderTargetSize Sys_Engine motech_engine_cvars UI_ScreenTop UI_ScenePointerRest)
rage_reads_source_tree(sys_test_hooks)
rage_wrap_calls(sys_test_display SDL_Init SDL_Quit SDL_GetCurrentVideoDriver SDL_GetPrimaryDisplay
    SDL_GetDisplayForWindow SDL_GetDisplays SDL_GetDisplayUsableBounds SDL_GetDesktopDisplayMode
    SDL_GetCurrentDisplayMode SDL_GetClosestFullscreenDisplayMode SDL_GetFullscreenDisplayModes SDL_CreateWindow SDL_DestroyWindow SDL_SyncWindow
    SDL_SetWindowSize SDL_GetWindowSize SDL_GetWindowSizeInPixels SDL_SetWindowFullscreen SDL_SetWindowFullscreenMode
    SDL_GetWindowFullscreenMode SDL_GetWindowFlags SDL_AddEventWatch SDL_RemoveEventWatch Sys_GpuBackend
    Sys_GpuWindowFlags Sys_PathsInit Sys_PathsShutdown Sys_UserPath Sys_InputShutdown)
rage_engine_test(sys_test_probe_frames code/sys/tests/probe_sys_frames.c NO_TEST)
rage_wrap_calls(sys_test_probe_frames Sys_Nanoseconds SDL_CreateGPUGraphicsPipeline fopen fopen64)
# Fake displays and device limits: the sizing, present, HUD fit and cull rules with no window and no GPU.
rage_engine_test(sys_test_fake_display code/sys/tests/test_sys_fake_display.c)
target_compile_options(sys_test_fake_display PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The first start of a new player: every run has an empty shader cache of its own.
add_test(NAME sys_test_pipeline_prewarm COMMAND sys_test_probe_frames "${CMAKE_CURRENT_BINARY_DIR}/cold-prewarm")
set_tests_properties(sys_test_pipeline_prewarm PROPERTIES LABELS unit TIMEOUT 120 RUN_SERIAL TRUE
    SKIP_REGULAR_EXPRESSION "probe: no Vulkan device, skipped"
    ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy")
foreach(name progress_bar boot_bar noise_seed menu_fire present_fit prewarm_budget pipeline_states frame_ring video_window perf gpu_upload)
    rage_engine_test(sys_test_${name} code/sys/tests/test_sys_${name}.c)
endforeach()
# The show of the picture on the software device of MoTech, with the clock of the filter faked.
rage_engine_test(sys_test_video_show code/sys/tests/test_sys_video_show.c TIMEOUT 10)
rage_wrap_calls(sys_test_video_show Sys_Nanoseconds)
# The copies of new textures over a faked GPU that counts every submit, every wait and every byte of staging memory.
rage_wrap_calls(sys_test_gpu_upload SDL_CreateGPUTransferBuffer SDL_MapGPUTransferBuffer SDL_UnmapGPUTransferBuffer
    SDL_ReleaseGPUTransferBuffer SDL_BeginGPUCopyPass SDL_EndGPUCopyPass SDL_UploadToGPUTexture
    SDL_AcquireGPUCommandBuffer SDL_CancelGPUCommandBuffer SDL_SubmitGPUCommandBufferAndAcquireFence
    SDL_WaitForGPUFences SDL_ReleaseGPUFence)

# The Android game launcher on the host: SDL events only, a stand-in engine entry and the NDK log of
# packaging/android/tests/host. The launcher's SDL_GetBasePath takes a private name beside the static SDL.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    add_executable(sys_test_android_game packaging/android/tests/android_game_test.c code/sys/android/android_game.c
        packaging/native/inst_paths.c packaging/native/inst_manifest.c code/sys/sys_options.c)
    target_include_directories(sys_test_android_game PRIVATE packaging/android/tests/host
        "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code")
    target_compile_definitions(sys_test_android_game PRIVATE _DEFAULT_SOURCE SDL_GetBasePath=AndroidTest_GetBasePath)
    # The test checks with assert, in a release build too.
    target_compile_options(sys_test_android_game PRIVATE -UNDEBUG)
    target_link_libraries(sys_test_android_game PRIVATE motech_core shimmy ${RAGE_SDL_TARGET} Threads::Threads)
    rw_warnings(sys_test_android_game)
    add_test(NAME sys_test_android_game COMMAND sys_test_android_game "${CMAKE_CURRENT_BINARY_DIR}/android-game")
    set_tests_properties(sys_test_android_game PROPERTIES LABELS unit TIMEOUT 10)
endif()

# Native draws through the GPU backend, read back from the frame. It needs a Vulkan device, so it
# carries the image label and not the unit one. SDL's offscreen video driver gives it a window without a display.
rage_engine_test(r_test_draw_gpu code/renderer/tests/test_draw_gpu.c LABELS image
    ENVIRONMENT SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
    ARGS "${CMAKE_CURRENT_BINARY_DIR}/native-gpu")
# Frame time of the backend for one to four players. A measurement tool, not a test.
rage_engine_test(bench_draw_frames code/renderer/tests/bench_draw_frames.c NO_TEST)
