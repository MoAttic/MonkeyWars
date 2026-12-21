# SPDX-License-Identifier: GPL-3.0-or-later
# The frame rate unlock, the display cvars and the r_smp default against the real MoTech engine and engine libraries.
add_executable(test_framerate test_framerate.c)
target_include_directories(test_framerate PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_framerate PRIVATE rw_engine)
rw_warnings(test_framerate)
add_test(NAME framerate COMMAND test_framerate)
set_tests_properties(framerate PROPERTIES LABELS unit)
