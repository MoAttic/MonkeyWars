# SPDX-License-Identifier: GPL-3.0-or-later
set(game_units
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/GAME/FRONTEND_HANDLETABOPTIONSSHORTCUT.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/RANDOM_REPLACETEXTOCCURRENCES.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/WIDGET/WIDGET_FINDWIDGETATPOINT.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/SETTINGS/MENU_ANIMATETABOPTIONSMENU.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/UI/SMOS/MENU/MENU.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/UI/SMOS/SM_SMNGR/SM_SMNGR.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/UI/SMOS/SM_SMNGR/SMSMNGR_INITIALIZESCREENMANAGER.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/SOUND/MENU_UPDATESOUNDOPTIONSSCREEN.c")
set_source_files_properties(${game_units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_pause_options test_pause_options.c ${game_units} "${PROJECT_SOURCE_DIR}/code/ui/ui_options.c")
target_include_directories(test_pause_options PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_pause_options PRIVATE motech_core motech_ui)
target_compile_definitions(test_pause_options PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_pause_options PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_pause_options PRIVATE "LINKER:--gc-sections")
set(pause_cases tab_active compact_active tab_video tab_game compact_video compact_game missing_focus tab_back
    tab_submenu_transition tab_sound_submenu_transition tab_return_focus_preserved tab_draw_viewport_sync)
foreach(test_case IN LISTS pause_cases)
    add_test(NAME "pause_options_${test_case}" COMMAND test_pause_options "${test_case}")
    set_tests_properties("pause_options_${test_case}" PROPERTIES LABELS unit)
endforeach()
