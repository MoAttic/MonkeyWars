# SPDX-License-Identifier: GPL-3.0-or-later
# The camera count changed inside a running match, over the real game library: the camera pool, the viewport solver and the
# showcase unit. The test's own stubs come first and win over the projection work the layout reaches.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_live_viewports test_live_viewports.c)
rw_warnings(test_live_viewports)
target_include_directories(test_live_viewports PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_live_viewports PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_live_viewports PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_live_viewports PRIVATE -Wl,--allow-multiple-definition)
target_link_libraries(test_live_viewports PRIVATE rw_engine)
add_test(NAME live_viewports COMMAND test_live_viewports)
set_tests_properties(live_viewports PROPERTIES LABELS unit TIMEOUT 10)
