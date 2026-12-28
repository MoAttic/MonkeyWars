# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the real job pool, thread and fence primitives and frame pacing of code/sys.
if(NOT TARGET rw_engine OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

foreach(name sync pacing)
    set(target sys_det_${name})
    add_executable(${target} det_${name}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_link_libraries(${target} PRIVATE rw_engine ${RAGE_SDL_TARGET})
    rw_warnings(${target})
endforeach()

foreach(group jobs lifecycle matrix)
    add_test(NAME sys_det_${group} COMMAND sys_det_sync ${group})
    set_tests_properties(sys_det_${group} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

add_test(NAME sys_det_pacing COMMAND sys_det_pacing)
set_tests_properties(sys_det_pacing PROPERTIES LABELS unit TIMEOUT 10)
# The frame loop runs over a faked clock and engine.
foreach(symbol Sys_Nanoseconds Sys_SleepUntil Sys_Init Sys_Shutdown Sys_GetDisplayInfo Sys_GetTopology Sys_PollInput
        Sys_WakeRequested Sys_CrashSetActivity Sys_CrashSetGraphics Sys_CrashFrame SysLive_ReadDisplay
        SysLive_ReadPresentation Sys_CvarInt motech_engine_cvars motech_engine_fixed_dt motech_engine_alpha
        motech_engine_pump_input motech_engine_set_picture_period motech_engine_frame motech_engine_advance)
    target_link_options(sys_det_pacing PRIVATE "LINKER:--wrap=${symbol}")
endforeach()
