# SPDX-License-Identifier: GPL-3.0-or-later
# Trials transitions whoosh exactly where the cartridge whooshes. The game's own objects run: the main menu choice, the
# screen switch, the screen 25 transition and the menu image. Only what surrounds them is faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR RAGE_N64COMPAT_M32)
    return()
endif()
set(game_units
    FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.c
    UI/SMOS/SM_XLATE/SM_XLATE.c
    MENU/OPTIONTRANSITION/OPTIONTRANSITION.c
    FRONTEND/MENUIMAGE/MENUIMAGE.c)
list(TRANSFORM game_units PREPEND "${PROJECT_BINARY_DIR}/decomp/src/")
list(TRANSFORM game_units APPEND ".o")
set_source_files_properties(${game_units} PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
add_executable(test_trials_whoosh test_trials_whoosh.c ${game_units})
target_include_directories(test_trials_whoosh PRIVATE "${PROJECT_SOURCE_DIR}/shim" "${PROJECT_SOURCE_DIR}/shim/boot")
target_compile_options(test_trials_whoosh PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_compile_definitions(test_trials_whoosh PRIVATE RAGE_NATIVE_SETTINGS=1)
target_link_options(test_trials_whoosh PRIVATE "LINKER:--gc-sections")
add_test(NAME trials_whoosh COMMAND test_trials_whoosh)
set_tests_properties(trials_whoosh PROPERTIES LABELS unit)
