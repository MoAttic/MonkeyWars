# SPDX-License-Identifier: GPL-3.0-or-later
# Golden test of the Minigun viewmodel texture density. The unit is empty inside rw_game and becomes the test program here.
add_executable(test_minigun_uv_golden test_minigun_uv_golden.c)
target_compile_definitions(test_minigun_uv_golden PRIVATE MINIGUN_UV_GOLDEN_MAIN)
target_compile_features(test_minigun_uv_golden PRIVATE c_std_23)
target_include_directories(test_minigun_uv_golden PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_minigun_uv_golden PRIVATE m)
rw_warnings(test_minigun_uv_golden)
add_test(NAME minigun_uv_golden COMMAND test_minigun_uv_golden)
set_tests_properties(minigun_uv_golden PROPERTIES LABELS unit TIMEOUT 10)
