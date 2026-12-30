# SPDX-License-Identifier: GPL-3.0-or-later
# The character select bays over the real game units: the portraits drawn, the preview loader and the roster lookups. The
# HUD, the renderer and the screen registry are faked.
cmake_minimum_required(VERSION 3.28)
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(units
    "${root}/tests/plain_match/no_run.c"
    "${root}/code/game/src/MENU/CHARACTER_UNLOCKS/CHARACTER_UNLOCKS.c"
    "${root}/code/game/src/FIGHTER/FIGHTER_ROSTER.c"
    "${root}/code/ui/preview_bay.c"
    "${root}/code/ui/preview_shape.c"
    "${root}/code/game/src/DATA/NATIVE/canonical_globals.c"
    "${root}/code/game/src/DATA/OVERLAYS/EIGHT/LINKTABLES/G_MENUPLAYERSCISSORRECTS.c"
    "${root}/code/game/src/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${root}/tests/fighter_seat/cast_fake.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(test_character_bays.c PROPERTIES COMPILE_OPTIONS "-Werror")
set(target test_character_bays)
add_executable(${target} test_character_bays.c ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the functions the test calls are linked: the rest of the game units is dropped with the sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport m)
add_test(NAME character_bays COMMAND ${target})
set_tests_properties(character_bays PROPERTIES LABELS unit TIMEOUT 10)
