# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the scenario runner, the still capture and the display settings: hostile script words, poll counts at
# the top of their range, and odd sizes and rates. Built from the units it names, over the real MoTech engine libraries.
set(client "${PROJECT_SOURCE_DIR}/code/client")
set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")
find_package(Threads REQUIRED)

add_executable(test_client_runner_capture_and_video_fixes test_client_runner_capture_and_video_fixes.c
    "${client}/cl_capture.c" "${client}/cl_framerate.c" "${client}/cl_resolution.c" "${client}/cl_runner_catalog.c"
    "${client}/cl_runner_match.c" "${client}/cl_runner_script.c" "${client}/cl_runner_stats.c"
    "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c" "${qcommon}/com_matchspec.c")
rage_configure_slice_target(test_client_runner_capture_and_video_fixes)
target_include_directories(test_client_runner_capture_and_video_fixes PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_client_runner_capture_and_video_fixes PRIVATE rage_options Threads::Threads m)
rw_warnings(test_client_runner_capture_and_video_fixes)
add_test(NAME client_runner_capture_and_video_fixes COMMAND test_client_runner_capture_and_video_fixes)
set_tests_properties(client_runner_capture_and_video_fixes PROPERTIES LABELS unit TIMEOUT 10)
