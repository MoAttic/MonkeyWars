# SPDX-License-Identifier: GPL-3.0-or-later
# The frame rate unlock, the display cvars and the r_smp default against the real MoTech engine and engine libraries.
add_executable(test_framerate test_framerate.c)
target_include_directories(test_framerate PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_framerate PRIVATE rw_engine)
rw_warnings(test_framerate)
add_test(NAME framerate COMMAND test_framerate)
set_tests_properties(framerate PROPERTIES LABELS unit)

# Picture per render, the late latch camera offset and the authored 30 Hz cadence over the shared test matrix rates, at
# r_smp 0 and r_smp 1, on the real renderer plugin over a fake platform.
add_executable(test_cadence test_cadence.c)
target_include_directories(test_cadence PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_cadence PRIVATE rw_engine)
rw_warnings(test_cadence)
add_test(NAME framerate_cadence COMMAND test_cadence)
set_tests_properties(framerate_cadence PROPERTIES LABELS unit TIMEOUT 60)
