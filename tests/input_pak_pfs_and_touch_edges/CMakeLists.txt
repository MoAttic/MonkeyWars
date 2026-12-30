# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile Controller Pak data and hostile touch, mouse, pad, seat and script input on the real Input plugin, over an in
# memory file system. It needs no window and no device and each test finishes within 50 ms.
set(edge_tests test_input_pak_and_pfs_edges)
# The pad test fakes the SDL gamepad calls: the linker hands each one to the test.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND edge_tests test_input_touch_mouse_and_pad_edges)
endif()
foreach(test ${edge_tests})
    add_executable(${test} ${test}.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_link_libraries(${test} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${test})
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The seeded card is built by the badge tools, not by the plugin, so the card test compiles it in.
target_sources(test_input_pak_and_pfs_edges PRIVATE "${PROJECT_SOURCE_DIR}/code/input/in_pak_seed.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_badge_seed.c")
if(TARGET test_input_touch_mouse_and_pad_edges)
    foreach(call OpenGamepad CloseGamepad SetGamepadPlayerIndex GetGamepadName GetGamepadType GetGamepadVendor
            GetGamepadProduct GetGamepadButtonLabel)
        target_link_options(test_input_touch_mouse_and_pad_edges PRIVATE "-Wl,--wrap=SDL_${call}")
    endforeach()
endif()
