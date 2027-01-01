# SPDX-License-Identifier: GPL-3.0-or-later
# The Controls hub and the Gamepad page while controllers are plugged in and pulled, through the real SDL events, registry,
# router and slice handlers, on the real Input plugin over a memory file system. The pads are fakes behind linker wraps, so it
# is Linux only. It needs no window, no device and no cartridge.
if(NOT TARGET rw_engine OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
include("${PROJECT_SOURCE_DIR}/tests/fake_pads.cmake")
add_executable(test_gamepad_page test_gamepad_page.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_compile_features(test_gamepad_page PRIVATE c_std_23)
target_include_directories(test_gamepad_page PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_gamepad_page PRIVATE rw_engine)
rage_fake_pads(test_gamepad_page)
# The test stands in for the engine binding, so that one wins over the one of the slices.
target_link_options(test_gamepad_page PRIVATE -Wl,--allow-multiple-definition)
rw_warnings(test_gamepad_page)
add_test(NAME gamepad_page COMMAND test_gamepad_page)
set_tests_properties(gamepad_page PROPERTIES TIMEOUT 10 LABELS unit)
