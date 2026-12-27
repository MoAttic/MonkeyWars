# SPDX-License-Identifier: GPL-3.0-or-later
# Regressions and edge cases of the console commands, file, live, perf, prepack, boot font, first run, frame,
# noise seed and crash units of code/sys. SDL is faked with --wrap, so no window, gamepad or dialog opens.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
add_executable(test_sys_commands_live_and_seal_fixes test_sys_commands_live_and_seal_fixes.c)
rw_warnings(test_sys_commands_live_and_seal_fixes)
target_link_libraries(test_sys_commands_live_and_seal_fixes PRIVATE rw_engine ${RAGE_SDL_TARGET})
target_include_directories(test_sys_commands_live_and_seal_fixes PRIVATE "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_sys_commands_live_and_seal_fixes PRIVATE _GNU_SOURCE)
foreach(symbol Sys_Window Sys_VideoSize Sys_GetDisplayInfo Sys_VideoPresentRgba SDL_GetWindowSize SDL_WasInit SDL_GetGamepads
        SDL_OpenGamepad SDL_CloseGamepad SDL_GetGamepadID SDL_WaitEventTimeout SDL_PollEvent SDL_ShowOpenFileDialog)
    target_link_options(test_sys_commands_live_and_seal_fixes PRIVATE "LINKER:--wrap=${symbol}")
endforeach()
add_test(NAME sys_commands_live_and_seal_fixes COMMAND test_sys_commands_live_and_seal_fixes)
set_tests_properties(sys_commands_live_and_seal_fixes PROPERTIES LABELS unit TIMEOUT 10)
