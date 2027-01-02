# SPDX-License-Identifier: GPL-3.0-or-later
# The whole pixels that the views of a split screen cover, for any number of views, on the real division and the real cover.
add_executable(test_split_pixels test_split_pixels.c "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c" "${PROJECT_SOURCE_DIR}/code/renderer/r_present.c")
target_include_directories(test_split_pixels PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_split_pixels PRIVATE motech_viewport motech_core motech_render m)
rw_warnings(test_split_pixels)
add_test(NAME split_pixels COMMAND test_split_pixels)
set_tests_properties(split_pixels PROPERTIES LABELS unit TIMEOUT 30)
