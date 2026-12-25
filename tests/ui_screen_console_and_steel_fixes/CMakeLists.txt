# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the screen registry, console, cursor, fade, boot, input, transition, steel cap and name entry units.
if(NOT TARGET rw_ui)
    return()
endif()
add_executable(test_ui_screen_console_and_steel_fixes test_ui_screen_console_and_steel_fixes.c)
target_compile_features(test_ui_screen_console_and_steel_fixes PRIVATE c_std_23)
target_include_directories(test_ui_screen_console_and_steel_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
                           "${PROJECT_SOURCE_DIR}/code/ui" "${PROJECT_SOURCE_DIR}/code/game/include"
                           "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_ui_screen_console_and_steel_fixes PRIVATE motech_core motech_pack motech_ui motech_render
                      motech_input "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>" Threads::Threads m)
target_compile_definitions(test_ui_screen_console_and_steel_fixes PRIVATE
                           UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
rw_warnings(test_ui_screen_console_and_steel_fixes)
add_test(NAME ui_screen_console_and_steel_fixes COMMAND test_ui_screen_console_and_steel_fixes)
set_tests_properties(ui_screen_console_and_steel_fixes PROPERTIES LABELS unit TIMEOUT 10)
