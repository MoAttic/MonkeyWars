# SPDX-License-Identifier: GPL-3.0-or-later
# The arena flyover camera pose against the real GameplayCamera record the sequence view reads.
add_executable(test_track_camera test_track_camera.c)
target_include_directories(test_track_camera PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_track_camera PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_track_camera PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_include_directories(test_track_camera PRIVATE "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME track_camera COMMAND test_track_camera)
set_tests_properties(track_camera PROPERTIES LABELS unit TIMEOUT 10)
