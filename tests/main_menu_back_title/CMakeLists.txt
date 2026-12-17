# SPDX-License-Identifier: GPL-3.0-or-later
# Main Menu (Screen 3) Quit Game and Back-to-Title transitions: both run the canonical 13-frame menu image whoosh
# (image 103, sound 3715) without closing the panel first. Quit Game requests host shutdown once the whoosh ends;
# Back enters mode 20 targeting Title (mode 8) with standard phase 1 fade-in (zero fade-to-black). The whoosh steps one
# image frame a game tick at every picture rate, and the mode entry's voice stop keeps the whoosh sounding.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageMainMenuBackTitleTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_sources
    "${root}/code/game/src/FRONTEND/MENU_CHOICE/FRONTEND_DISPATCHPLAYMODEEVENT.c"
    "${root}/code/game/src/FRONTEND/MENU_CHOICE/MENU_CHOICE.c"
    "${root}/code/game/src/FRONTEND/MENUIMAGE/MENUIMAGE.c"
    "${root}/code/game/src/ENGINE/SETN64/SETN64_UPDATEGAMEMODE.c"
    "${root}/code/game/src/ENGINE/SETN64/SETN64_UPDATEFADETRANSITION.c"
    "${root}/code/game/src/ENGINE/SETN64/SETN64_CONFIGUREVIDEOANDENTERMODEUS.c"
    "${root}/code/game/src/ENGINE/AUDIO/VOICE/VOICE.c")
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
# The voice unit is the game's own C89 source, built here as the game builds it: its warnings are the decomp's.
set_property(SOURCE "${root}/code/game/src/ENGINE/AUDIO/VOICE/VOICE.c" APPEND PROPERTY COMPILE_OPTIONS "-w")
set_source_files_properties(test_main_menu_back_title.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_main_menu_back_title)
add_executable(${target} test_main_menu_back_title.c whoosh_pacing.c ${game_sources} "${root}/code/renderer/r_interp.c")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
target_link_libraries(${target} PRIVATE m)
add_test(NAME main_menu_back_title COMMAND ${target})
set_tests_properties(main_menu_back_title PROPERTIES LABELS unit)

set(hold_game_source "${root}/code/game/src/FRONTEND/MENU_IMAGE/MENU_IMAGE.c")
set_source_files_properties(${hold_game_source} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_menu_image_hold.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
add_executable(test_menu_image_hold test_menu_image_hold.c ${hold_game_source})
target_include_directories(test_menu_image_hold PRIVATE "${root}/shim" "${root}/shim/boot" "${root}/code")
target_compile_definitions(test_menu_image_hold PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(test_menu_image_hold PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_menu_image_hold PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_menu_image_hold PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_menu_image_hold PRIVATE -Wl,--gc-sections)
add_test(NAME menu_image_hold COMMAND test_menu_image_hold)
set_tests_properties(menu_image_hold PROPERTIES LABELS unit)
