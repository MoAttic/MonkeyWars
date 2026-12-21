# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the menu UI. Each one is a plain C23 program that links the MoTech targets and runs in well under
# 100 ms. cmake/test_discovery.cmake adds this directory and labels the tests unit.
function(ui_unit name)
    add_executable(ui_test_${name} ${ARGN})
    target_compile_features(ui_test_${name} PRIVATE c_std_23)
    target_include_directories(ui_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
                               "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(ui_test_${name} PRIVATE motech_core motech_pack motech_ui motech_render motech_input m)
    target_compile_definitions(ui_test_${name} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
    rw_warnings(ui_test_${name})
    add_test(NAME ui_test_${name} COMMAND ui_test_${name})
    set_tests_properties(ui_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

set(UI_SRC "${PROJECT_SOURCE_DIR}/code/ui")

ui_unit(png test_ui_png.c "${UI_SRC}/ui_png.c" "${UI_SRC}/mwui_theme.c")

ui_unit(scene test_ui_scene.c "${UI_SRC}/ui_scene.c" "${UI_SRC}/ui_text.c" "${UI_SRC}/ui_assets.c" "${UI_SRC}/ui_png.c"
        "${UI_SRC}/mwui_menu.c" "${UI_SRC}/mwui_input.c" "${UI_SRC}/mwui_theme.c" "${UI_SRC}/mwui_screen_notice.c")
target_link_libraries(ui_test_scene PRIVATE Threads::Threads)

ui_unit(console test_ui_console.c "${UI_SRC}/ui_console.c" "${UI_SRC}/ui_text.c" "${UI_SRC}/ui_assets.c"
        "${UI_SRC}/ui_png.c" "${UI_SRC}/mwui_theme.c")

ui_unit(filter test_ui_filter.c "${UI_SRC}/ui_filter.c")

# The units that run on the game's own sources.
if(TARGET rw_ui)
    ui_unit(prompt_marks test_prompt_marks.c)
    ui_unit(steel_caps test_steel_caps.c)
    ui_unit(button_icons test_button_icons.c)
    ui_unit(rail_plate test_rail_plate.c)
    ui_unit(hud_flash test_ui_hud_flash.c)
    ui_unit(image test_ui_image.c)
    ui_unit(menu test_menu.c)
    ui_unit(archive test_ui_archive.c)
    foreach(name prompt_marks steel_caps button_icons rail_plate hud_flash image menu archive)
        target_link_libraries(ui_test_${name} PRIVATE rw_ui)
    endforeach()
endif()
