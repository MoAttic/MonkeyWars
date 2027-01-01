# SPDX-License-Identifier: GPL-3.0-or-later
# Create Match from the player count to the match start over the real game units: the character page, the loadout page, the
# arena page with its real arena tables, the match options with the real bot dealer, the Trials pages that lead to the character page and
# the CONTINUE of the new game page. The
# refusals of damaged racks, full seat tables, outside table indices and window sizes run over the same units. The screen
# stack, the audio, the profiles, the world and the heap are faked.
cmake_minimum_required(VERSION 3.28)
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(units
    "${root}/tests/plain_match/no_run.c"
    "${root}/code/game/src/MENU/SELECTION/SELECT_ACTION.c"
    "${root}/code/game/src/MENU/TITLE/MENU_TITLEACTION.c"
    "${root}/code/game/src/MENU/SELECTION/SELECTION_DESTROYCHARACTERSELECTIONMENU.c"
    "${root}/code/game/src/MENU/CHARACTER_UNLOCKS/CHARACTER_UNLOCKS.c"
    "${root}/code/game/src/FRONTEND/PLAYERCOUNT/PLAYERCOUNT.c"
    "${root}/code/game/src/FRONTEND/PLAYERCOUNT/PLAYERFLOW.c"
    "${root}/code/game/src/FRONTEND/MATCH/MATCH.c"
    "${root}/code/game/src/FRONTEND/MATCH/MATCH_OPTIONS.c"
    "${root}/code/game/src/FRONTEND/TEAM_ASSIGN/TEAM_ASSIGN.c"
    "${root}/code/ui/screens/mode_words.c"
    "${root}/code/ui/screens/headcount.c"
    "${root}/code/game/src/FRONTEND/JOIN/JOIN_SEATBOT.c"
    "${root}/code/game/src/FRONTEND/JOIN/JOIN_CYCLEJOINREQUESTRANK.c"
    "${root}/code/game/src/FRONTEND/JOIN/JOIN_GETJOINREQUESTRANK.c"
    "${root}/code/game/src/FRONTEND/JOIN/JOIN_RANDOMIZEJOINREQUESTENTRIES.c"
    "${root}/code/game/src/FRONTEND/JOIN/JOIN_UPDATEJOINREQUESTDISPLAY.c"
    "${root}/code/game/src/DATA/FRONTEND/I/CONSTANTS/G_REWARDITEMTIERS.c"
    "${root}/code/game/src/DATA/NATIVE/runtime.c"
    "${root}/code/game/src/FRONTEND/SETUP/SETUP.c"
    "${root}/code/game/src/FRONTEND/SETUP/CUP.c"
    "${root}/code/game/src/FRONTEND/SETUP/ROTATION.c"
    "${root}/code/game/src/FRONTEND/RANDOM/RANDOM_REPLACETEXTOCCURRENCES.c"
    "${root}/code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c"
    "${root}/code/trials/trials_campaign.c"
    "${root}/code/game/src/FRONTEND/RESULTS/RESULTS_MARKLINKEDTRIALSAVAILABLE.c"
    "${root}/code/game/src/FRONTEND/RESULTS/RESULTS_SELECTSUGGESTEDTRIAL.c"
    "${root}/code/game/src/DATA/ARENA_CATALOGUE/ARENA_CATALOGUE.c"
    "${root}/code/game/src/DATA/NATIVE/dispatch.c"
    "${root}/code/game/src/DATA/NATIVE/frontend.c"
    "${root}/code/game/src/DATA/NATIVE/resident.c"
    "${root}/code/game/src/FRONTEND/EQUIP/EQUIP.c"
    "${root}/code/game/src/FRONTEND/EQUIP/EQUIP_ACTIVATEEQUIPMENTPANEL.c"
    "${root}/code/game/src/FRONTEND/EQUIP/EQUIP_SELECTION.c"
    "${root}/code/game/src/FIGHTER/FIGHTER_ROSTER.c"
    "${root}/code/game/src/FRONTEND/ACHIEVEMENT/ACHIEVEMENT.c"
    "${root}/code/game/src/FRONTEND/RANDOM/RANDOM_CHOOSERANDOMCHARACTER.c"
    "${root}/code/game/src/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c"
    "${root}/code/game/src/FRONTEND/SCREEN.c"
    "${root}/code/game/src/FRONTEND/STAGE/STAGE.c"
    "${root}/code/game/src/ENGINE/GAMEFLOW/AUTHORED_FRAME.c"
    "${root}/code/game/src/DATA/NATIVE/video.c"
    "${root}/code/game/src/DATA/NATIVE/canonical_globals.c"
    "${root}/code/game/src/DATA/NATIVE/game_tables.c"
    "${root}/code/game/src/DATA/NATIVE/state.c"
    "${root}/code/ui/menu_transition.c"
    "${root}/code/ui/screens/console_frame.c"
    "${root}/code/ui/screens/console_steel.c"
    "${root}/code/ui/screens/console_strap.c"
    "${root}/code/ui/screens/steel_tile.c"
    "${root}/code/ui/weapon_icon.c"
    "${root}/tests/pack_arms/no_icons.c"
    "${root}/code/ui/screens/rom_text.c"
    "${root}/code/ui/screens/support_state.c"
    "${root}/code/ui/screens/trial_drawer.c"
    "${root}/code/game/src/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${root}/tests/fighter_seat/cast_fake.c"
    "${root}/tests/fighter_body/body_fake.c"
    "${root}/tests/pack_arms/no_arms.c" "${root}/tests/pack_arms/no_arsenal.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(test_character_ready.c engine_seam.c PROPERTIES COMPILE_OPTIONS "-Werror")
set_source_files_properties("${root}/tests/plain_match/no_run.c" PROPERTIES COMPILE_DEFINITIONS NO_RUN_BEGINS)
if(RAGE_SANITIZERS)
    # ASan registers every global of a unit, which keeps the handler tables of the whole game alive past --gc-sections.
    set_property(SOURCE "${root}/code/game/src/DATA/NATIVE/dispatch.c" "${root}/code/game/src/DATA/NATIVE/game_tables.c"
        APPEND PROPERTY COMPILE_OPTIONS -mllvm -asan-globals=0)
endif()
set(target test_character_ready)
add_executable(${target} test_character_ready.c engine_seam.c ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the functions the test reaches are linked: the rest of the game units is dropped with the sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE rw_modes motech_core motech_pack motech_ui motech_render motech_input motech_viewport m)
add_test(NAME character_ready COMMAND ${target})
set_tests_properties(character_ready PROPERTIES LABELS unit TIMEOUT 10)
