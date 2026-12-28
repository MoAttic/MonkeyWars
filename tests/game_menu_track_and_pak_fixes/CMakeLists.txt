# SPDX-License-Identifier: GPL-3.0-or-later
# Bounds and failure cases of the menu track, Controller Pak, cheat and character units over the real game code. The
# world, the pack files, the pak and the heap are faked. The functions the test does not reach are dropped with their
# sections.
cmake_minimum_required(VERSION 3.28)
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(menu "${root}/code/game/src/MENU")
set(units
    "${menu}/TRACK/TRACK_BUILDWEIGHTEDSPLINE.c"
    "${menu}/TRACK/TRACK_DRAWLETTERBOXBORDER.c"
    "${menu}/TRACK/TRACK_DRAWTRACKOVERLAY.c"
    "${menu}/TRACK/TRACK_EVALUATETRACKCOLOR.c"
    "${menu}/TRACK/TRACK_EVALUATETRACKOPACITY.c"
    "${menu}/TRACK/TRACK_LOADTRACKSEQUENCE.c"
    "${menu}/TRACK/TRACK_UPDATETRACKCAMERA.c"
    "${menu}/TRACK_ANGLES/MENU_PROCESSTRACKITEMEVENTS.c"
    "${menu}/TRACK_ANGLES/TRACK_ANGLES.c"
    "${menu}/PAK/NOTE/NOTE_CREATEANDWRITENOTE.c"
    "${menu}/PAK/NOTE/NOTE_READNOTEDATA.c"
    "${menu}/PAK/NOTE/NOTE_READNOTEINFO.c"
    "${menu}/PAK/NOTE/PAK_ALLOCATERENDERBUFFERS.c"
    "${menu}/PAK/NOTE/PAK_PROBESTATUS.c"
    "${menu}/PAK/MENU/pak_menu_entries.c"
    "${root}/code/game/src/ENGINE/GAMEFLOW/AUTHORED_FRAME.c"
    "${menu}/EXTRAOPTIONS/MENU_CHEATS.c"
    "${menu}/CHARACTER_UNLOCKS/CHARACTER_UNLOCKS.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set(target test_game_menu_track_and_pak_fixes)
add_executable(${target} test_game_menu_track_and_pak_fixes.c ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport m)
add_test(NAME game_menu_track_and_pak_fixes COMMAND ${target})
set_tests_properties(game_menu_track_and_pak_fixes PROPERTIES LABELS unit TIMEOUT 10)
