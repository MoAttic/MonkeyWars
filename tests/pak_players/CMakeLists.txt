# SPDX-License-Identifier: GPL-3.0-or-later
# The player note of a Controller Pak is the cartridge's note: paks the original cartridge wrote load with their players
# found, and the bytes the port saves equal the cartridge's. The real note reader and writer run over pak files.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePakPlayersTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_sources
    "${root}/code/game/src/DATA/AMMO/AMMO/G_CONTROLLERPAKFILENAMEALPHABET.c"
    "${root}/code/game/src/UI/TSMOS/SCREENS/PAKINTERFACESCREEN/PAKINTERFACE_READRECORDSNOTE.c"
    "${root}/code/game/src/UI/TSMOS/SCREENS/PAKINTERFACESCREEN/PAKINTERFACE_SAVEPLAYERRECORDS.c")
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_players.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_pak_players)
add_executable(${target} test_pak_players.c "${root}/shim/input/n64c_pakfmt.c" ${game_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1
    PAK_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_players COMMAND ${target})
set_tests_properties(pak_players PROPERTIES LABELS unit)
