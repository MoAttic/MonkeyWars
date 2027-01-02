# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the Input plugin and its pure units. cmake/test_discovery.cmake adds this directory after
# rw_input exists and labels the tests unit. Each test finishes within 100 ms and needs no window and no device.

# Pure units: the keyboard state machines, the mouse filter and the late latch look math.
foreach(module keyboard look_math mouse orientation)
    add_executable(in_test_${module} test_${module}.c)
    target_link_libraries(in_test_${module} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(in_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_SOURCE_DIR}/code/input")
    rw_warnings(in_test_${module})
    add_test(NAME in_test_${module} COMMAND in_test_${module})
    set_tests_properties(in_test_${module} PROPERTIES TIMEOUT 10)
endforeach()

# The microbenchmark of the input polls of a match tick. It is no test: build and run it by name.
add_executable(in_bench_poll EXCLUDE_FROM_ALL bench_input_poll.c in_test_support.c)
# The clock of the engine lives in sys_core.c, which needs the whole engine group.
target_link_libraries(in_bench_poll PRIVATE rw_engine)
target_include_directories(in_bench_poll PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_SOURCE_DIR}/code/input"
    "${CMAKE_CURRENT_SOURCE_DIR}")
rw_warnings(in_bench_poll)

# The plugin on a MoTech engine over an in memory file system: the grammar, the end to end input path and the card.
set(in_engine_tests actions cardfs command_binds move padproc plugin pak pak_shelf rates refusals runner_store seat touch_bridge tune)
# The seat changes run over faked pads: the linker hands each SDL gamepad call of the seat code to the test.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND in_engine_tests seat_turn runner_pads text_input)
endif()
foreach(module ${in_engine_tests})
    add_executable(in_test_${module} test_${module}.c in_test_support.c)
    target_link_libraries(in_test_${module} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(in_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_SOURCE_DIR}/code/input"
        "${CMAKE_CURRENT_SOURCE_DIR}")
    rw_warnings(in_test_${module})
    add_test(NAME in_test_${module} COMMAND in_test_${module})
    set_tests_properties(in_test_${module} PROPERTIES TIMEOUT 10)
endforeach()
# The seeded card is built by the badge tools, not by the plugin, so the card test compiles it in.
target_sources(in_test_cardfs PRIVATE "${PROJECT_SOURCE_DIR}/code/input/in_pak_seed.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_badge_seed.c")
if(TARGET in_test_seat_turn)
    foreach(call WasInit GetGamepads OpenGamepad CloseGamepad SetGamepadPlayerIndex GetGamepadName GetGamepadType
            GetGamepadVendor GetGamepadProduct GetGamepadButtonLabel)
        target_link_options(in_test_seat_turn PRIVATE "-Wl,--wrap=SDL_${call}")
    endforeach()
endif()
# Text input runs over a faked window, so no video device is opened.
if(TARGET in_test_text_input)
    foreach(call GetKeyboardFocus GetWindows StartTextInput StopTextInput TextInputActive)
        target_link_options(in_test_text_input PRIVATE "-Wl,--wrap=SDL_${call}")
    endforeach()
endif()
if(TARGET in_test_runner_pads)
    foreach(call WasInit GetGamepads IsJoystickVirtual OpenGamepad CloseGamepad SetGamepadPlayerIndex GetGamepadName
            GetGamepadType GetGamepadVendor GetGamepadProduct GetGamepadButtonLabel GamepadConnected GetGamepadProperties
            GetBooleanProperty RumbleGamepad)
        target_link_options(in_test_runner_pads PRIVATE "-Wl,--wrap=SDL_${call}")
    endforeach()
endif()
