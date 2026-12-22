# SPDX-License-Identifier: GPL-3.0-or-later
# A mouse click works on every screen: each routed screen opens through the real registry and a pointer press on each of its
# rows reaches G_MenuAction with the owner and the row id. Only the game side of the seam is faked.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_widget_click)
add_executable(${target} test_widget_click.c)
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(${target} PRIVATE rw_engine)
# The test's own G_MenuAction, G_MenuOpened and G_MenuClosed record the click at the seam, so they win over the router
# of rw_game that the rest of the cartridge reaches.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
rw_warnings(${target})
add_test(NAME widget_click COMMAND ${target})
set_tests_properties(widget_click PROPERTIES TIMEOUT 10 LABELS unit)
