# SPDX-License-Identifier: GPL-3.0-or-later
set(game_units
    FRONTEND/GAME/FRONTEND_HANDLETABOPTIONSSHORTCUT.c
    FRONTEND/RANDOM/RANDOM_REPLACETEXTOCCURRENCES.c
    FRONTEND/WIDGET/WIDGET_FINDWIDGETATPOINT.c
    MENU/SETTINGS/MENU_ANIMATETABOPTIONSMENU.c
    UI/SMOS/MENU/MENU.c
    UI/SMOS/SM_SMNGR/SM_SMNGR.c
    UI/SMOS/SM_SMNGR/SMSMNGR_INITIALIZESCREENMANAGER.c)
list(TRANSFORM game_units PREPEND "${PROJECT_BINARY_DIR}/decomp/src/")
list(TRANSFORM game_units APPEND ".o")
set_source_files_properties(${game_units} PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
add_executable(test_pause_options test_pause_options.c ${game_units})
target_include_directories(test_pause_options PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/shim" "${PROJECT_SOURCE_DIR}/shim/boot")
target_compile_options(test_pause_options PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_pause_options PRIVATE "LINKER:--gc-sections")
set(pause_cases tab_active compact_active)
if(RAGE_NATIVE_SETTINGS)
    set(sound_update "${PROJECT_BINARY_DIR}/decomp/src/MENU/SOUND/MENU_UPDATESOUNDOPTIONSSCREEN.c.o")
    set_source_files_properties("${sound_update}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
    target_sources(test_pause_options PRIVATE "${PROJECT_SOURCE_DIR}/code/ui/native_options.c" "${sound_update}")
    target_compile_definitions(test_pause_options PRIVATE RAGE_NATIVE_SETTINGS=1)
    list(APPEND pause_cases tab_video tab_game compact_video compact_game missing_focus tab_back
        tab_submenu_transition tab_sound_submenu_transition tab_return_focus_preserved tab_draw_viewport_sync)
endif()
foreach(test_case IN LISTS pause_cases)
    add_test(NAME "pause_options_${test_case}" COMMAND test_pause_options "${test_case}")
    set_tests_properties("pause_options_${test_case}" PROPERTIES LABELS unit)
endforeach()
