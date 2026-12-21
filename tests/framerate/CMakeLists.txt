# SPDX-License-Identifier: GPL-3.0-or-later
# The frame rate cvars and the HUD readout against the real engine libraries.
add_executable(test_framerate test_framerate.c)
target_include_directories(test_framerate PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_framerate PRIVATE rw_engine)
rw_warnings(test_framerate)
add_test(NAME framerate COMMAND test_framerate)
set_tests_properties(framerate PROPERTIES LABELS unit)
