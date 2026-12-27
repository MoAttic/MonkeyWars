# SPDX-License-Identifier: GPL-3.0-or-later
# The failure and lifecycle paths of code/sys/sys_video.c and code/renderer over a fake GPU device (harness.c). The seams
# are GNU linker wraps, so the suite is Linux only. SDL's offscreen video driver is real, so these are slice tests.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(wrapped malloc calloc realloc fopen fopen64 SDL_calloc SDL_CreateWindow SDL_SetWindowFullscreen
    SDL_SetWindowPosition SDL_GetWindowSizeInPixels SDL_GetClosestFullscreenDisplayMode SDL_GetDisplays SDL_GetCurrentVideoDriver SDL_Delay
    Sys_Nanoseconds Sys_GpuBackend Sys_GpuWindowFlags Sys_ThreadStart Sys_FenceInit)

foreach(module video_lifecycle prewarm renderer_failures determinism)
    set(target video_edges_${module})
    add_executable(${target} test_${module}.c harness.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code")
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_link_libraries(${target} PRIVATE rw_engine)
    foreach(symbol IN LISTS wrapped)
        target_link_options(${target} PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
    rw_warnings(${target})
endforeach()

foreach(module video_lifecycle prewarm renderer_failures)
    add_test(NAME video_edges_${module} COMMAND video_edges_${module})
    set_tests_properties(video_edges_${module} PROPERTIES LABELS slice TIMEOUT 10)
endforeach()
set(folder "${CMAKE_CURRENT_BINARY_DIR}/lives")
file(MAKE_DIRECTORY "${folder}")
foreach(hz 37 60 144 984)
    set(name video_edges_determinism_${hz}hz)
    foreach(byte 165 90)
        add_test(NAME ${name}_${byte} COMMAND video_edges_determinism run ${hz} ${byte} "${folder}")
        set_tests_properties(${name}_${byte} PROPERTIES LABELS slice TIMEOUT 10 FIXTURES_SETUP ${name})
    endforeach()
    add_test(NAME ${name} COMMAND video_edges_determinism check ${hz} "${folder}")
    set_tests_properties(${name} PROPERTIES LABELS slice TIMEOUT 10 FIXTURES_REQUIRED ${name})
endforeach()
