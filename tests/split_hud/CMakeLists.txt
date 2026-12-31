# SPDX-License-Identifier: GPL-3.0-or-later
# The match HUD and the menus of one player's view in all six split screen combos, on a 16:9 and a 4:3 frame.
# test_split_hud reads the header only layout. test_split_dialog runs the real menu and weapon wheel units on recording draws,
# test_dialog_handlers the handlers of the match dialogs.
set(split_units "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_seat.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c")

add_executable(test_split_hud test_split_hud.c ${split_units})
target_include_directories(test_split_hud PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_options(test_split_hud PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include" -Wall -Wextra -Werror)
target_link_libraries(test_split_hud PRIVATE motech_viewport m)
add_test(NAME split_hud COMMAND test_split_hud)
set_tests_properties(split_hud PROPERTIES LABELS unit TIMEOUT 10)

set(game "${PROJECT_SOURCE_DIR}/code/game/src")

# The HUD movers, status gauges and image table of the real on screen units. The draws they reach are recorded.
set(onscreen_units "${game}/ONSCRN/ONSCRN.c" "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.c"
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arsenal.c")
set_source_files_properties(${onscreen_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_onscreen test_onscreen.c ${onscreen_units})
target_include_directories(test_onscreen PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_onscreen PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_onscreen PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_onscreen PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_onscreen PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_onscreen PRIVATE -Wl,--gc-sections)
target_link_libraries(test_onscreen PRIVATE motech_core motech_render m)
add_test(NAME split_hud_onscreen COMMAND test_onscreen)
set_tests_properties(split_hud_onscreen PROPERTIES LABELS unit TIMEOUT 10)

set(dialog_units "${game}/MENU/PAK/MENU/pak_menu_entries.c" "${game}/MENU/PAK/MENU/MENU_MEASUREMENUTEXT.c"
    "${game}/MENU/PAK/MENU/MENU_DRAWSTYLEDMENUTEXT.c" "${game}/AI/CTEAMSELECT/CTEAMSELECT.c")
set_source_files_properties(${dialog_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w")
add_executable(test_split_dialog test_split_dialog.c ${dialog_units} ${split_units}
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c")
target_include_directories(test_split_dialog PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_split_dialog PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_split_dialog PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_split_dialog PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_split_dialog PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_split_dialog PRIVATE -Wl,--gc-sections)
target_link_libraries(test_split_dialog PRIVATE motech_viewport motech_core motech_render rw_modes m)
add_test(NAME split_dialog COMMAND test_split_dialog)
set_tests_properties(split_dialog PROPERTIES LABELS unit TIMEOUT 10)

# test_dialog_handlers runs the real tables of the three match dialogs. The other functions of its units go with their sections.
set(handler_units "${game}/DATA/NATIVE/dialogs.c" "${game}/MENU/PAK/MENU/MENU_DRAWMENUMODEL.c"
    "${game}/MENU/PAK/MENU/MENU_CREATEMENUFROMPARAMETERS.c" "${game}/MENU/PAK/MENU/MENU_DRAWANIMATEDMENUSPRITE.c"
    "${game}/MENU/ITEMS/PLAYER/PLAYER_DRAWPULSINGMENUSPRITE.c" "${game}/MENU/ITEMS/PLAYER/PLAYER_CONFIGUREPLAYERMENUFLAGS.c"
    "${game}/MENU/ITEMS/PLAYER/PLAYER_FORMATPLAYERPARTNERSTATUS.c" "${game}/DATA/NATIVE/menu_values.c"
    "${game}/MENU/SESSIONOPTIONS/SESSIONOPTIONS.c" "${game}/MULTI/MULTI/MULTI.c")
set_source_files_properties(${handler_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_dialog_handlers test_dialog_handlers.c ${handler_units} "${game}/MENU/PAK/MENU/pak_menu_entries.c"
    "${game}/MENU/PAK/MENU/MENU_MEASUREMENUTEXT.c" "${game}/MENU/PAK/MENU/MENU_DRAWSTYLEDMENUTEXT.c"
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c")
target_include_directories(test_dialog_handlers PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_dialog_handlers PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_dialog_handlers PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_dialog_handlers PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_dialog_handlers PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_dialog_handlers PRIVATE -Wl,--gc-sections)
target_link_libraries(test_dialog_handlers PRIVATE motech_core motech_render rw_modes m)
add_test(NAME dialog_handlers COMMAND test_dialog_handlers)
set_tests_properties(dialog_handlers PROPERTIES LABELS unit TIMEOUT 10)
