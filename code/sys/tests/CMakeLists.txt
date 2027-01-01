# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the sys layer: the platform lifecycle, the OS thread primitives and the worker pool.
# cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit. The window, audio
# and pipeline tests of the native platform library are declared in the root CMakeLists.txt beside that library.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(sys_test_platform test_platform.c)
    target_link_libraries(sys_test_platform PRIVATE rw_engine)
    target_include_directories(sys_test_platform PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(sys_test_platform PRIVATE _POSIX_C_SOURCE=200809L)
    rw_warnings(sys_test_platform)
    add_test(NAME sys_test_platform COMMAND sys_test_platform)

    # The stderr session log and the waits, with fork, the reap, the exit step and the clock faked.
    add_executable(sys_test_process test_sys_process.c)
    target_link_libraries(sys_test_process PRIVATE rw_sys)
    target_include_directories(sys_test_process PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(sys_test_process PRIVATE _GNU_SOURCE)
    rw_warnings(sys_test_process)
    foreach(symbol fork waitpid atexit _exit getpid pipe socketpair poll ppoll SDL_GetTicksNS)
        target_link_options(sys_test_process PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
    add_test(NAME sys_test_process COMMAND sys_test_process)
    set_tests_properties(sys_test_process PROPERTIES TIMEOUT 10)

    # The session context lines and the console reader are read back over POSIX descriptors.
    foreach(module crash input)
        add_executable(sys_test_${module} test_sys_${module}.c)
        target_link_libraries(sys_test_${module} PRIVATE rw_engine)
        target_include_directories(sys_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        target_compile_definitions(sys_test_${module} PRIVATE _POSIX_C_SOURCE=200809L)
        rw_warnings(sys_test_${module})
        add_test(NAME sys_test_${module} COMMAND sys_test_${module})
        set_tests_properties(sys_test_${module} PROPERTIES TIMEOUT 10)
    endforeach()
    target_link_options(sys_test_crash PRIVATE "LINKER:--wrap=SDL_GetTicks")
endif()

# The boot count over a fake disk, with the link opener of Shimmy wrapped.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(sys_test_support test_sys_support.c)
    target_link_libraries(sys_test_support PRIVATE rw_sys)
    target_include_directories(sys_test_support PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(sys_test_support PRIVATE _GNU_SOURCE)
    target_link_options(sys_test_support PRIVATE "LINKER:--wrap=shimmy_runtime_open_url")
    rw_warnings(sys_test_support)
    add_test(NAME sys_test_support COMMAND sys_test_support)
    set_tests_properties(sys_test_support PROPERTIES TIMEOUT 10)
endif()

# The user folders as Android builds them: its compiler defines __ANDROID__ beside __linux__, and SDL names the storage.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(sys_test_file_android test_sys_file_android.c "${PROJECT_SOURCE_DIR}/code/sys/sys_file.c")
    target_include_directories(sys_test_file_android PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(sys_test_file_android PRIVATE __ANDROID__)
    target_link_libraries(sys_test_file_android PRIVATE rw_engine)
    target_link_options(sys_test_file_android PRIVATE "LINKER:--wrap=SDL_GetPrefPath")
    rw_warnings(sys_test_file_android)
    add_test(NAME sys_test_file_android COMMAND sys_test_file_android)
    set_tests_properties(sys_test_file_android PROPERTIES TIMEOUT 10)
endif()

# The loading bar's held font, the platform lifecycle, the engine binding and the live seam's bounds.
foreach(module boot_font core engine extract_paint live split_finite)
    add_executable(sys_test_${module} test_sys_${module}.c)
    target_link_libraries(sys_test_${module} PRIVATE rw_engine)
    target_include_directories(sys_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(sys_test_${module})
    add_test(NAME sys_test_${module} COMMAND sys_test_${module})
    set_tests_properties(sys_test_${module} PROPERTIES TIMEOUT 10)
endforeach()
target_link_options(sys_test_engine PRIVATE "LINKER:--wrap=motech_engine_host")
# The step texts are read from the importer's header, named from the source root.
target_include_directories(sys_test_extract_paint PRIVATE "${PROJECT_SOURCE_DIR}")
# The test asks for an impossible allocation and expects NULL, where AddressSanitizer ends the program unless it is told
# to answer as the C library does.
set_tests_properties(sys_test_core PROPERTIES
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/core/config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/core/data"
    ENVIRONMENT_MODIFICATION "ASAN_OPTIONS=path_list_append:allocator_may_return_null=1")
add_executable(sys_test_platform_ticks test_platform_ticks.c)
target_link_libraries(sys_test_platform_ticks PRIVATE rw_engine)
target_include_directories(sys_test_platform_ticks PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(sys_test_platform_ticks)
add_test(NAME sys_test_platform_ticks COMMAND sys_test_platform_ticks)
set_tests_properties(sys_test_platform_ticks PROPERTIES TIMEOUT 5
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/ticks/config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/ticks/data")

# The OS thread primitives and the bounded worker pool (code/sys/sys_thread.c, sys_jobs.c). The stress test floods the
# pool from many threads, so cmake/test_layers.cmake moves it to the slice layer.
foreach(module thread jobs jobs_stress)
    add_executable(sys_test_${module} test_sys_${module}.c)
    target_link_libraries(sys_test_${module} PRIVATE rw_sys)
    target_include_directories(sys_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(sys_test_${module})
    add_test(NAME sys_test_${module} COMMAND sys_test_${module})
endforeach()
set_tests_properties(sys_test_jobs_stress PROPERTIES TIMEOUT 120)

# The engine profiler runs over the real plugin, in the builds that carry it.
if(RAGE_PROFILER)
    add_executable(sys_test_profiler test_sys_profiler.c "${PROJECT_SOURCE_DIR}/code/qcommon/com_note.c")
    rage_configure_slice_target(sys_test_profiler)
    rage_profiler_attach(sys_test_profiler)
    target_link_libraries(sys_test_profiler PRIVATE ${RAGE_SDL_TARGET})
    target_include_directories(sys_test_profiler PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(sys_test_profiler)
    # The map holds only instrumented functions, and the test's own are too small for Clang's default bound.
    if(RAGE_PROFILER_XRAY)
        target_compile_options(sys_test_profiler PRIVATE -fxray-instruction-threshold=1)
    endif()
    add_test(NAME sys_test_profiler
        COMMAND sys_test_profiler "${CMAKE_CURRENT_BINARY_DIR}/profiler" "$<TARGET_FILE_DIR:sys_test_profiler>/")
    set_tests_properties(sys_test_profiler PROPERTIES TIMEOUT 20)
endif()

# The malformed input and boundary tests of the host utility units. They need the whole engine group.
foreach(module commands file frame_pace options prepack)
    add_executable(sys_test_${module} test_sys_${module}.c)
    target_link_libraries(sys_test_${module} PRIVATE rw_engine)
    target_include_directories(sys_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(sys_test_${module})
    add_test(NAME sys_test_${module} COMMAND sys_test_${module})
    set_tests_properties(sys_test_${module} PROPERTIES TIMEOUT 10)
endforeach()
# The glyphs are read from a second atlas too, whose letter A stands among solid texels.
target_link_options(sys_test_prepack PRIVATE "LINKER:--wrap=motech_font_atlas")
# The frame loop runs over a faked clock and engine.
foreach(symbol Sys_Nanoseconds Sys_SleepUntil Sys_Init Sys_SetRenderAspect Sys_Shutdown Sys_GetDisplayInfo Sys_GetTopology Sys_PollInput
        Sys_VideoPaused Sys_WakeRequested Sys_CrashSetActivity Sys_CrashSetGraphics Sys_CrashFrame SysLive_ReadDisplay
        SysLive_ReadPresentation Sys_CvarInt motech_engine_cvars motech_engine_fixed_dt motech_engine_alpha
        motech_engine_pump_input motech_engine_set_picture_period motech_engine_frame motech_engine_advance)
    target_link_options(sys_test_frame_pace PRIVATE "LINKER:--wrap=${symbol}")
endforeach()

# The pictures after a load, over the real engine and a faked display and clock.
add_executable(sys_test_play_clock test_sys_play_clock.c)
target_link_libraries(sys_test_play_clock PRIVATE rw_engine)
target_include_directories(sys_test_play_clock PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(sys_test_play_clock)
add_test(NAME sys_test_play_clock COMMAND sys_test_play_clock)
set_tests_properties(sys_test_play_clock PROPERTIES TIMEOUT 10)
foreach(symbol Sys_Nanoseconds Sys_SleepUntil Sys_Init Sys_SetRenderAspect Sys_Shutdown Sys_GetDisplayInfo Sys_GetTopology
        Sys_PollInput Sys_VideoPaused Sys_WakeRequested SysLive_ReadDisplay SysLive_ReadPresentation)
    target_link_options(sys_test_play_clock PRIVATE "LINKER:--wrap=${symbol}")
endforeach()

# A start that fails shows its cause in an error dialog, over a faked platform that refuses to start.
add_executable(sys_test_open_alert test_sys_open_alert.c)
target_link_libraries(sys_test_open_alert PRIVATE rw_engine)
target_include_directories(sys_test_open_alert PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(sys_test_open_alert)
add_test(NAME sys_test_open_alert COMMAND sys_test_open_alert)
set_tests_properties(sys_test_open_alert PROPERTIES TIMEOUT 10)
foreach(symbol Sys_Init Sys_VideoStartupEnded Sys_GetLastError Sys_GpuNeed SysLive_ReadDisplay SysLive_ReadPresentation motech_engine_cvars
        SDL_ShowSimpleMessageBox)
    target_link_options(sys_test_open_alert PRIVATE "LINKER:--wrap=${symbol}")
endforeach()

# The relative mouse capture policy of code/sys/sys_input.c over the MoTech decision in code/input/in_look.c.
add_executable(sys_test_capture_policy test_capture_policy.c)
target_link_libraries(sys_test_capture_policy PRIVATE rw_engine)
target_include_directories(sys_test_capture_policy PRIVATE "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(sys_test_capture_policy)
add_test(NAME sys_test_capture_policy COMMAND sys_test_capture_policy)
set_tests_properties(sys_test_capture_policy PROPERTIES TIMEOUT 10)
