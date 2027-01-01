# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the menu UI. Each one is a plain C23 program that links the MoTech targets and runs in well under
# 100 ms. cmake/test_discovery.cmake adds this directory and labels the tests unit.
function(ui_unit name)
    add_executable(ui_test_${name} ${ARGN})
    target_compile_features(ui_test_${name} PRIVATE c_std_23)
    target_include_directories(ui_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
                               "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(ui_test_${name} PRIVATE motech_core motech_pack motech_ui motech_render motech_input m)
    rage_reads_source_tree(ui_test_${name})
    rw_warnings(ui_test_${name})
    add_test(NAME ui_test_${name} COMMAND ui_test_${name})
    set_tests_properties(ui_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

set(UI_SRC "${PROJECT_SOURCE_DIR}/code/ui")

ui_unit(menu_rock test_menu_rock.c "${UI_SRC}/menu_rock.c")
ui_unit(bay_motion test_bay_motion.c)
ui_unit(grid_shift test_grid_shift.c)
ui_unit(select_ring test_select_ring.c)
ui_unit(select_slots test_select_slots.c)
ui_unit(select_category test_select_category.c)
ui_unit(select_corners test_select_corners.c)
ui_unit(steel_tile test_steel_tile.c "${UI_SRC}/screens/steel_tile.c")
ui_unit(badge_grid test_badge_grid.c "${UI_SRC}/screens/badge_grid.c")
ui_unit(trial_drawer test_trial_drawer.c "${UI_SRC}/screens/trial_drawer.c")
ui_unit(bay_view test_bay_view.c "${UI_SRC}/screens/bay_view.c" "${UI_SRC}/screens/console_frame.c" "${UI_SRC}/screens/console_steel.c" "${UI_SRC}/screens/console_strap.c" "${UI_SRC}/mwui_menu.c"
    "${UI_SRC}/mwui_theme.c" "${UI_SRC}/screens/steel_tile.c" "${UI_SRC}/weapon_icon.c")
ui_unit(console_steel test_console_steel.c "${UI_SRC}/screens/console_steel.c" "${UI_SRC}/screens/console_strap.c" "${UI_SRC}/mwui_menu.c" "${UI_SRC}/mwui_theme.c")
ui_unit(page_shapes test_page_shapes.c "${UI_SRC}/mwui_menu.c" "${UI_SRC}/mwui_theme.c")
ui_unit(console_strap test_console_strap.c "${UI_SRC}/screens/console_strap.c" "${UI_SRC}/mwui_menu.c" "${UI_SRC}/mwui_theme.c")
# Weapon select runs whole with the shared steel, its wires, the keys of its pictures and the layout. The registry, the words, the packs
# and the game are faked.
ui_unit(weapon_select test_weapon_select.c "${UI_SRC}/screens/weapon_select.c" "${UI_SRC}/screens/select_rack.c" "${UI_SRC}/screens/console_steel.c" "${UI_SRC}/screens/console_strap.c"
    "${UI_SRC}/screens/wire_line.c" "${UI_SRC}/screens/bay_view.c" "${UI_SRC}/screens/steel_tile.c"
    "${UI_SRC}/weapon_icon.c"
    "${UI_SRC}/mwui_menu.c" "${UI_SRC}/mwui_theme.c")
foreach(name IN ITEMS bay_view console_steel console_strap page_shapes weapon_select)
    target_link_libraries(ui_test_${name} PRIVATE motech_pointer)
endforeach()
foreach(name IN ITEMS preview_bay preview_shape)
    ui_unit(${name} test_${name}.c "${UI_SRC}/preview_bay.c" "${UI_SRC}/preview_shape.c")
    target_link_libraries(ui_test_${name} PRIVATE motech_viewport)
endforeach()
ui_unit(model_sweep test_model_sweep.c "${UI_SRC}/model_sweep.c")
ui_unit(flicker test_ui_flicker.c "${UI_SRC}/mwui_flicker.c")
ui_unit(glass test_ui_glass.c "${UI_SRC}/ui_glass.c" "${UI_SRC}/menu_transition.c" "${UI_SRC}/mwui_theme.c")
ui_unit(mark test_ui_mark.c "${UI_SRC}/ui_mark.c")
ui_unit(vine_way test_vine_way.c "${UI_SRC}/screens/vine_way.c" "${UI_SRC}/ui_trail.c")
ui_unit(shade test_ui_shade.c "${UI_SRC}/ui_shade.c")
ui_unit(glass_shade test_glass_shade.c "${UI_SRC}/glass_shade.c")
ui_unit(glass_panel test_glass_panel.c "${UI_SRC}/screens/glass_panel.c" "${UI_SRC}/menu_transition.c")
ui_unit(arrow_centering test_arrow_centering.c "${UI_SRC}/screens/graphic_row.c" "${UI_SRC}/screens/glass_panel.c"
    "${UI_SRC}/menu_transition.c" "${UI_SRC}/mwui_menu.c" "${UI_SRC}/mwui_theme.c")
target_link_libraries(ui_test_arrow_centering PRIVATE motech_pointer)

# The units that run on the slice libraries: the UI itself and the asset readers it calls.
if(TARGET rw_ui)
    ui_unit(scene test_ui_scene.c)
    ui_unit(menu_transition test_menu_transition.c)
    ui_unit(trial_drawer_page test_trial_drawer_page.c)
    ui_unit(netherscape_page test_netherscape_page.c)
    ui_unit(trial_matchup_page test_trial_matchup_page.c)
    ui_unit(boot test_ui_boot.c "${PROJECT_SOURCE_DIR}/packaging/native/inst_png.c")
    # The PNG writer names its header from the source root.
    target_include_directories(ui_test_boot PRIVATE "${PROJECT_SOURCE_DIR}")
    ui_unit(assets test_ui_assets.c)
    # The test's own packs win over those of the libraries.
    target_link_options(ui_test_assets PRIVATE -Wl,--allow-multiple-definition)
    ui_unit(console test_ui_console.c)
    ui_unit(message test_ui_message.c)
    ui_unit(text test_ui_text.c)
    ui_unit(screen test_ui_screen.c)
    ui_unit(prompt_marks test_prompt_marks.c)
    ui_unit(steel_caps test_steel_caps.c)
    ui_unit(dynamic_caps test_dynamic_caps.c)
    ui_unit(button_icons test_button_icons.c)
    ui_unit(prompt_line test_prompt_line.c)
    ui_unit(hud_flash test_ui_hud_flash.c)
    ui_unit(cursor test_ui_cursor.c)
    foreach(symbol SDL_CreateColorCursor SDL_SetCursor SDL_DestroyCursor SDL_GetDefaultCursor)
        target_link_options(ui_test_cursor PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
    ui_unit(fade test_ui_fade.c)
    ui_unit(menu_parity test_menu_parity.c)
    ui_unit(players_options test_players_options.c)
    ui_unit(pause_overlay test_pause_overlay.c)
    ui_unit(match_overlay test_match_overlay.c)
    ui_unit(create_match test_create_match.c)
    add_test(NAME ui_test_create_cast COMMAND ui_test_create_match cast)
    set_tests_properties(ui_test_create_cast PROPERTIES TIMEOUT 10)
    add_test(NAME ui_test_create_loadout COMMAND ui_test_create_match loadout)
    set_tests_properties(ui_test_create_loadout PROPERTIES TIMEOUT 10)
    ui_unit(arena_page test_arena_page.c)
    # The menu change rules run the notice sweep of the game beside the screens, so this test takes the game's headers.
    ui_unit(menu_transitions test_menu_transitions.c
        "${PROJECT_SOURCE_DIR}/code/game/src/MENU/OPTIONTRANSITION/OPTIONTRANSITION.c")
    target_compile_definitions(ui_test_menu_transitions PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
    target_compile_options(ui_test_menu_transitions PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    foreach(name scene boot assets console message text screen prompt_marks steel_caps dynamic_caps button_icons prompt_line hud_flash cursor fade menu_parity players_options pause_overlay match_overlay create_match arena_page menu_transitions menu_transition trial_drawer_page netherscape_page trial_matchup_page)
        target_link_libraries(ui_test_${name} PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>"
            Threads::Threads)
    endforeach()
    # The button icons read the binds of the Input plugin, so the test runs on the plugin and its in memory support.
    target_sources(ui_test_button_icons PRIVATE "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_include_directories(ui_test_button_icons PRIVATE "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests")
    # The keycaps of the menus read the config binds and the seat of Player 1 through the same plugin support.
    foreach(name prompt_line pause_overlay create_match arena_page)
        target_sources(ui_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
        target_include_directories(ui_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code/input"
            "${PROJECT_SOURCE_DIR}/code/input/tests")
    endforeach()
endif()
