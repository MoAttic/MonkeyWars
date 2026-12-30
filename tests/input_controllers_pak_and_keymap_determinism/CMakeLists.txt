# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the Input plugin: keymap binds, the Controller Pak, the touch bridge and the seats over faked pads. Each
# scenario runs in processes whose memory is filled with 0xA5 in one and 0x5A in the other, at 37, 60, 144 and
# 984 Hz. It needs the --wrap linker option, so it is a Linux suite. No window and no device.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(in_det_targets)
foreach(module keymap pak touch seats)
    set(target in_det_${module})
    add_executable(${target} test_${module}.c det_support.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_link_libraries(${target} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE _DEFAULT_SOURCE)
    rw_warnings(${target})
    # Every run of the matrix is one entry, and input_determinism_<module> compares what they wrote. A run that is not
    # listed here fails the comparison. The numbers are the last variant of each program.
    set(last_keymap 2)
    set(last_pak 1)
    set(last_touch 3)
    set(last_seats 2)
    set(name input_determinism_${module})
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${module}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(rate RANGE 3)
        foreach(variant RANGE ${last_${module}})
            foreach(poison 0 1)
                set(run ${name}_${rate}_${variant}_${poison})
                add_test(NAME ${run} COMMAND ${target} run ${rate} ${variant} ${poison} "${folder}")
                set_tests_properties(${run} PROPERTIES LABELS "slice;sanitize" TIMEOUT 60 FIXTURES_SETUP ${name})
            endforeach()
        endforeach()
    endforeach()
    add_test(NAME ${name} COMMAND ${target} check "${folder}")
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 60 FIXTURES_REQUIRED ${name})
    list(APPEND in_det_targets ${target})
endforeach()

foreach(call WasInit GetGamepads OpenGamepad CloseGamepad SetGamepadPlayerIndex GetGamepadName GetGamepadType
        GetGamepadVendor GetGamepadProduct GetGamepadButtonLabel GamepadConnected GetGamepadProperties
        AttachVirtualJoystick DetachVirtualJoystick OpenJoystick CloseJoystick GetJoystickID SetJoystickVirtualButton)
    target_link_options(in_det_seats PRIVATE "-Wl,--wrap=SDL_${call}")
endforeach()

add_custom_target(input_controllers_pak_and_keymap_determinism DEPENDS ${in_det_targets})
