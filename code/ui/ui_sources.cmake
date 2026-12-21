# SPDX-License-Identifier: GPL-3.0-or-later
# The menu UI sources the port library carries (the ones that were the n64c_ files of code/ui), by name. MWUI_PORT_C builds
# into the library and MWUI_PORT_H, with it, is what the boot trace reads.
set(MWUI_PORT_NAMES_C button_icons console container menu menu_grade menu_layout menu_native name_entry ninepatch notice
    prompt_marks prompt_marks_table rail_plate shade steel_caps steel_data)
set(MWUI_PORT_NAMES_H button_icons console container cursor design hud menu menu_edition menu_grade menu_layout
    menu_pointer name_entry ninepatch notice options pak_part panel_frame panel_shadow preview_idle preview_ready prompt
    prompt_marks rail_plate screens shade steel_caps textmeasure)
set(MWUI_PORT_C "")
foreach(name IN LISTS MWUI_PORT_NAMES_C)
    list(APPEND MWUI_PORT_C "${CMAKE_CURRENT_LIST_DIR}/${name}.c")
endforeach()
set(MWUI_PORT_H "")
foreach(name IN LISTS MWUI_PORT_NAMES_H)
    list(APPEND MWUI_PORT_H "${CMAKE_CURRENT_LIST_DIR}/${name}.h")
endforeach()
