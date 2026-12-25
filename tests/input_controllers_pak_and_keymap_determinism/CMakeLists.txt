# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the Input plugin: keymap binds, the Controller Pak, the touch bridge and the seats over faked pads. Each
# scenario runs in forked processes whose memory is filled with 0xA5 in one and 0x5A in the other, at 37, 60, 144 and
# 984 Hz. It needs fork and the --wrap linker option, so it is a Linux suite. No window and no device.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(in_det_targets)
foreach(module keymap pak touch seats)
    set(target in_det_${module})
    add_executable(${target} test_${module}.c det_support.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_link_libraries(${target} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests")
    target_compile_definitions(${target} PRIVATE _DEFAULT_SOURCE)
    rw_warnings(${target})
    add_test(NAME input_determinism_${module} COMMAND ${target})
    set_tests_properties(input_determinism_${module} PROPERTIES LABELS unit TIMEOUT 60)
    list(APPEND in_det_targets ${target})
endforeach()

foreach(call WasInit GetGamepads OpenGamepad CloseGamepad SetGamepadPlayerIndex GetGamepadName GetGamepadType
        GetGamepadVendor GetGamepadProduct GetGamepadButtonLabel GamepadConnected GetGamepadProperties
        AttachVirtualJoystick DetachVirtualJoystick OpenJoystick CloseJoystick GetJoystickID SetJoystickVirtualButton)
    target_link_options(in_det_seats PRIVATE "-Wl,--wrap=SDL_${call}")
endforeach()

add_custom_target(input_controllers_pak_and_keymap_determinism DEPENDS ${in_det_targets})
