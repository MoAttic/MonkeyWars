# SPDX-License-Identifier: GPL-3.0-or-later
# Lifecycle edge cases of sys_core.c, sys_engine.c, sys_process.c and sys_thread.c. The tick timer, the clocks and a
# condition wake are faked at the SDL seam, so a callback after shutdown and an early wake are replayed on demand.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
add_executable(test_sys_core_engine_process_thread_fixes test_sys_core_engine_process_thread_fixes.c)
target_link_libraries(test_sys_core_engine_process_thread_fixes PRIVATE rw_engine)
target_include_directories(test_sys_core_engine_process_thread_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_sys_core_engine_process_thread_fixes PRIVATE _GNU_SOURCE)
rw_warnings(test_sys_core_engine_process_thread_fixes)
foreach(symbol SDL_AddTimerNS SDL_RemoveTimer SDL_SignalSemaphore SDL_DestroySemaphore
        SDL_WaitConditionTimeout SDL_GetTicksNS SDL_GetTicks motech_engine_host)
    target_link_options(test_sys_core_engine_process_thread_fixes PRIVATE "LINKER:--wrap=${symbol}")
endforeach()
add_test(NAME sys_core_engine_process_thread_fixes COMMAND test_sys_core_engine_process_thread_fixes)
set_tests_properties(sys_core_engine_process_thread_fixes PROPERTIES LABELS unit TIMEOUT 10
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/data")
