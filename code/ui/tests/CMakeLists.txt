# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the menu UI. cmake/test_discovery.cmake adds this directory and labels the tests unit.
add_executable(test_mwui_draw test_mwui_draw.c ../mwui_draw.c ../mwui_menu.c ../mwui_theme.c ../n64c_ninepatch.c)
target_link_libraries(test_mwui_draw PRIVATE rw_renderer m)
target_include_directories(test_mwui_draw PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
                           "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_mwui_draw)
add_test(NAME mwui_draw COMMAND test_mwui_draw)
