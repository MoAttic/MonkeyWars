# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the engine layer: the cvar table, the command line, the engine commands, the random layers, the
# crash report, the math and the config file seam. cmake/test_discovery.cmake adds this directory after every library exists
# and labels the tests unit. Each test builds from the units it names, so it never depends on how a library is composed.
find_package(Threads REQUIRED)

# One unit test: com_test_<name> from test_<name>.c plus the listed source files, linked to the MoTech core.
function(com_test name)
    cmake_parse_arguments(COM "" "" "SOURCES;LIBRARIES;ARGS" ${ARGN})
    add_executable(com_test_${name} test_${name}.c ${COM_SOURCES})
    rage_configure_slice_target(com_test_${name})
    target_include_directories(com_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(com_test_${name} PRIVATE ${COM_LIBRARIES})
    rw_warnings(com_test_${name})
    add_test(NAME com_test_${name} COMMAND com_test_${name} ${COM_ARGS})
    set_tests_properties(com_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")
set(sys "${PROJECT_SOURCE_DIR}/code/sys")
set(client "${PROJECT_SOURCE_DIR}/code/client")
set(net "${PROJECT_SOURCE_DIR}/code/net")

com_test(math SOURCES "${qcommon}/com_math.c" LIBRARIES m)
com_test(seat_surface SOURCES "${qcommon}/com_seat.c" "${qcommon}/com_surface.c" LIBRARIES motech_viewport m)
com_test(split SOURCES "${qcommon}/com_split.c" "${qcommon}/com_seat.c"
    "${qcommon}/com_surface.c" LIBRARIES motech_viewport m)
# The two random layers: Shared against the known answers of the MoTech contract, Local by module label.
com_test(rng_layers SOURCES "${qcommon}/com_rng.c")
target_link_options(com_test_rng_layers PRIVATE "LINKER:--wrap=abort")
com_test(library_random SOURCES "${qcommon}/com_rng.c")
# The notes of a run never reach stderr, and of the engine's log only warnings and errors do.
com_test(note SOURCES "${qcommon}/com_note.c" "${sys}/sys_engine.c")
com_test(sys_cvars SOURCES "${sys}/sys_cvars.c" "${qcommon}/com_note.c" "${qcommon}/com_threads.c" "${sys}/sys_jobs.c" "${sys}/sys_thread.c"
    LIBRARIES SDL3::SDL3-static Threads::Threads)
com_test(sys_options SOURCES "${sys}/sys_options.c" "${sys}/sys_cvars.c")
# The live apply seam and its apply side, on a fake platform. Every domain is dirtied, applied and rolled back.
com_test(sys_live SOURCES "${sys}/sys_live.c" "${sys}/sys_cvars.c")
com_test(sys_live_apply SOURCES "${sys}/sys_live.c" "${sys}/sys_live_apply.c" "${sys}/sys_cvars.c")
# The worker pool switched live: the new pool starts first, the old one finishes its jobs, a refused start keeps the old.
com_test(threads_live SOURCES "${qcommon}/com_note.c" "${qcommon}/com_threads.c" "${sys}/sys_jobs.c" "${sys}/sys_thread.c" "${sys}/sys_cvars.c"
    LIBRARIES SDL3::SDL3-static Threads::Threads)
com_test(sys_commands SOURCES "${sys}/sys_commands.c" "${qcommon}/com_award.c" "${qcommon}/com_matchcmd.c"
    "${qcommon}/com_matchspec.c" "${qcommon}/com_content.c" "${qcommon}/com_json.c" "${sys}/sys_cvars.c"
    "${net}/net_channel.c" "${net}/net_match.c" "${net}/net_service.c" LIBRARIES motech_netudp m)
com_test(matchspec SOURCES "${qcommon}/com_matchspec.c" "${qcommon}/com_matchcmd.c" "${client}/cl_runner_catalog.c"
    "${client}/cl_runner_match.c" LIBRARIES Threads::Threads)
# The still capture on game ticks and the seeded badges, with the Controller Pak card built from the same seed.
com_test(tick_capture SOURCES "${client}/cl_capture.c" "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c"
    LIBRARIES m)
com_test(badge_seed SOURCES "${client}/cl_capture.c" "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c"
    "${PROJECT_SOURCE_DIR}/code/input/in_pak_seed.c" "${PROJECT_SOURCE_DIR}/code/input/in_cpak.c"
    "${PROJECT_SOURCE_DIR}/code/input/in_pakfmt.c" LIBRARIES m)

# The crash report test installs the real capture in child processes, so it takes the repository root.
com_test(crash_report SOURCES "${sys}/sys_crash.c" "${qcommon}/com_note.c" LIBRARIES shimmy SDL3::SDL3-static Threads::Threads
    ARGS "${CMAKE_SOURCE_DIR}")
target_compile_definitions(com_test_crash_report PRIVATE _GNU_SOURCE=)
# Shimmy and the watchdog's thread, clock and signal are link time stubs.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    foreach(symbol shimmy_crash_install shimmy_crash_uninstall shimmy_crash_check_pending shimmy_crash_helper_main
            SDL_CreateThreadRuntime SDL_WaitThread SDL_GetTicks SDL_WaitCondition SDL_WaitConditionTimeout pthread_kill)
        target_link_options(com_test_crash_report PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
endif()

# The native file pickers refuse at once while com_noDialog is on, with the SDL dialog call wrapped.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(com_test_sys_dialog "${sys}/tests/test_sys_dialog.c" "${sys}/sys_first_run.c"
        "${sys}/sys_crash.c" "${qcommon}/com_note.c")
    rage_configure_slice_target(com_test_sys_dialog)
    target_compile_definitions(com_test_sys_dialog PRIVATE _GNU_SOURCE=)
    target_include_directories(com_test_sys_dialog PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code"
        "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(com_test_sys_dialog PRIVATE shimmy SDL3::SDL3-static Threads::Threads)
    # The dialog, the watchdog's clock and timed wait, and the dialog loop's poll, where the test steps the clock.
    foreach(symbol SDL_ShowOpenFileDialog SDL_GetTicks SDL_WaitConditionTimeout SDL_PollEvent)
        target_link_options(com_test_sys_dialog PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
    rw_warnings(com_test_sys_dialog)
    add_test(NAME com_test_sys_dialog COMMAND com_test_sys_dialog)
endif()

# The config file seam over the real SDL file calls, with the open, write, close and rename calls wrapped.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(com_test_config_io "${sys}/tests/test_config_io.c" "${sys}/sys_file.c")
    rage_configure_slice_target(com_test_config_io)
    set_source_files_properties("${sys}/tests/test_config_io.c" PROPERTIES COMPILE_DEFINITIONS _POSIX_C_SOURCE=200809L)
    target_include_directories(com_test_config_io PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(com_test_config_io PRIVATE SDL3::SDL3-static)
    target_link_options(com_test_config_io PRIVATE
        -Wl,--wrap=SDL_IOFromFile -Wl,--wrap=SDL_WriteIO
        -Wl,--wrap=SDL_CloseIO -Wl,--wrap=SDL_RenamePath)
    rw_warnings(com_test_config_io)
    add_test(NAME com_test_config_io COMMAND com_test_config_io)
endif()
