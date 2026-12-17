# SPDX-License-Identifier: GPL-3.0-or-later
# Keyboard typing and the gamepad letter picker on the Controller Pak profile name entry (PAKInterface player state 12),
# over the game's own state 12 functions with 64 bit guest words.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePakNameEntryTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_src "${root}/code/game/src/UI/TSMOS/SCREENS/PAKINTERFACESCREEN")
set(game_files
    "${game_src}/PAKINTERFACE_ACTIVATEPLAYERPANELACTION.c"
    "${game_src}/PAKINTERFACE_DECREMENTNAMECHARACTER.c"
    "${game_src}/PAKINTERFACE_HANDLENEXTPANELSELECTION.c"
    "${game_src}/PAKINTERFACE_INCREMENTNAMECHARACTER.c"
    "${game_src}/PAKINTERFACE_MOVENAMECURSORFORWARD.c"
)
set_source_files_properties(${game_files} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-Wno-cast-function-type;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_name_entry.c PROPERTIES
    COMPILE_OPTIONS "-Werror;-include;${root}/shim/boot/native.h")
# The stubs stand for the screen's other parts and take no game header, so their loose signatures meet no prototype.
set_source_files_properties(pak_name_entry_stubs.c PROPERTIES COMPILE_OPTIONS "-Werror")
add_executable(test_pak_name_entry test_pak_name_entry.c pak_name_entry_stubs.c "${root}/code/ui/n64c_name_entry.c"
    ${game_files})
target_include_directories(test_pak_name_entry PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
target_compile_definitions(test_pak_name_entry PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2
    RAGE_NATIVE_SETTINGS=1)
target_compile_options(test_pak_name_entry PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(test_pak_name_entry PRIVATE -Wl,--gc-sections)
if(RAGE_SANITIZERS)
    target_compile_options(test_pak_name_entry PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_pak_name_entry PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME pak_name_entry_guest64 COMMAND test_pak_name_entry)
set_tests_properties(pak_name_entry_guest64 PROPERTIES LABELS unit)
