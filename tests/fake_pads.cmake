# SPDX-License-Identifier: GPL-3.0-or-later
# Links a test against the fake gamepads of fake_pads.c in place of SDL's joystick and gamepad subsystems. The seams are
# GNU linker wraps.
function(rage_fake_pads target)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/fake_pads.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    foreach(call WasInit UpdateJoysticks GetJoysticks GetGamepads IsJoystickVirtual AttachVirtualJoystick
            DetachVirtualJoystick OpenJoystick CloseJoystick GetJoystickID GetJoystickFromID SetJoystickVirtualButton
            SetJoystickVirtualAxis OpenGamepad CloseGamepad SetGamepadPlayerIndex GetGamepadName GetGamepadType
            GetGamepadVendor GetGamepadProduct GetGamepadButtonLabel GamepadConnected GetGamepadProperties
            GetBooleanProperty RumbleGamepad)
        target_link_options(${target} PRIVATE "LINKER:--wrap=SDL_${call}")
    endforeach()
endfunction()
