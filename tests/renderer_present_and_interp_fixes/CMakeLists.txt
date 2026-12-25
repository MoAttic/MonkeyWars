# SPDX-License-Identifier: GPL-3.0-or-later
# Boundary input of the pass target, the viewport cover and the camera blend: empty, huge and non finite values.
add_executable(test_renderer_present_and_interp_fixes test_renderer_present_and_interp_fixes.c)
target_link_libraries(test_renderer_present_and_interp_fixes PRIVATE rw_renderer)
target_include_directories(test_renderer_present_and_interp_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code")
rw_warnings(test_renderer_present_and_interp_fixes)
add_test(NAME renderer_present_and_interp_fixes COMMAND test_renderer_present_and_interp_fixes)
set_tests_properties(renderer_present_and_interp_fixes PROPERTIES LABELS unit TIMEOUT 30)
