# SPDX-License-Identifier: GPL-3.0-or-later
# Trials transitions whoosh exactly where the cartridge whooshes. The game's own objects run: the main menu choice, the
# screen switch, the screen 25 transition and the menu image. Only what surrounds them is faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
set(game_units
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/UI/SMOS/SM_XLATE/SM_XLATE.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/OPTIONTRANSITION/OPTIONTRANSITION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/MENUIMAGE/MENUIMAGE.c")
set_source_files_properties(${game_units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_trials_whoosh test_trials_whoosh.c ${game_units})
target_include_directories(test_trials_whoosh PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_trials_whoosh PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_trials_whoosh PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_trials_whoosh PRIVATE "LINKER:--gc-sections")
add_test(NAME trials_whoosh COMMAND test_trials_whoosh)
set_tests_properties(trials_whoosh PROPERTIES LABELS unit)
