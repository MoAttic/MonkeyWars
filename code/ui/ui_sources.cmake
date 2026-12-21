# SPDX-License-Identifier: GPL-3.0-or-later
# The sources of the rw_ui target: the declarative menu, its pictures and the console view. Plain C23, no selected pairs.
# ui_options_assign, ui_options_cheats, ui_options_configure, ui_options_game and ui_options_host are included by
# ui_options.c and are not units of their own.
set(RW_UI_NAMES
    button_icons
    mwui_input
    mwui_menu
    mwui_screen_notice
    mwui_theme
    mwui_transition
    name_entry
    prompt_marks
    prompt_marks_table
    rail_plate
    steel_caps
    steel_pack
    ui_assets
    ui_boot
    ui_console
    ui_filter
    ui_frontend
    ui_image
    ui_menu
    ui_options
    ui_options_control
    ui_options_sound
    ui_options_video_adv
    ui_png
    ui_scene
    ui_submit
    ui_text)
set(RW_UI_SOURCES "")
foreach(name IN LISTS RW_UI_NAMES)
    list(APPEND RW_UI_SOURCES "${CMAKE_CURRENT_LIST_DIR}/${name}.c")
endforeach()
