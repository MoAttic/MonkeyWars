# SPDX-License-Identifier: GPL-3.0-or-later
# Capture the flag, Frag Tag, team play and the objective choices of the bots: the real units on one match of four seats,
# with the engine calls recorded. The functions the tests do not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units
    "${game}/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c"
    "${game}/AI/PLAYER/PLAYER_UPDATEFRAGTAGSELECTION_DATA.c"
    "${game}/AI/PLAYER/PLAYER_GETAMMOCAPACITY.c"
    "${game}/AI/PLAYER/PLAYERAI_ADJUSTHEIGHTFORCOLLISION.c"
    "${game}/AI/PLAYER/PLAYERAI_FINDTRANSIENTPLAYER.c"
    "${game}/AI/PLAYER/PLAYERAI_RESPAWNFRAGTAGPLAYER.c"
    "${game}/AI/PLAYER/PLAYER_DEATH.c"
    "${game}/AI/PLAYER/PLAYER_DEATH_CONSTANTS.c"
    "${game}/AI/DEVICES/ACTIONAI/ACTION_UPDATEBREAKABLEPROXIMITY.c"
    "${game}/AI/DEVICES/MOVINGAI/MOVINGAI.c"
    "${game}/AI/NAV/TEAMMARKER/TEAMMARKER.c"
    "${game}/AI/NAV/CARRIER/CARRIER.c"
    "${game}/AI/NAV/PLAYERSTATE/PLAYERSTATE.c"
    "${game}/AI/NAV/ATTACKTARGET/ATTACKTARGET.c"
    "${game}/AI/NAV/TARGET/TARGET.c"
    "${game}/AI/NAV/FARTHEST/FARTHEST.c"
    "${game}/AI/NAV/JUMPROUTE/JUMPROUTE.c"
    "${game}/AI/CTEAMSELECT/CTEAMSELECT_UPDATETEAMWHEEL.c"
    "${game}/AI/CTEAMSELECT/CTEAMSELECT_UPDATETEAMCHOICEINPUT.c"
    "${game}/AI/CTEAMSELECT/CTEAMSELECT_INITTEAMCHOICES.c"
    "${game}/PICKUP/PICKUP_APPLYSPECIALPICKUP.c"
    "${game}/FRONTEND/RANDOM/RANDOM_REPLACETEXTOCCURRENCES.c"
    "${game}/FRONTEND/STAGE/BOSS_STATE.c"
    "${game}/DATA/NATIVE/state.c"
    "${game}/DATA/NATIVE/runtime.c"
    "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/effects.c"
    "${game}/DATA/NATIVE/steering.c"
    "${game}/DATA/NATIVE/constants.c"
    "${game}/DATA/NATIVE/game_values.c"
    "${game}/DATA/NATIVE/menu_values.c"
    "${game}/DATA/NATIVE/gameplay_constants.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

add_executable(test_game_ai_team_modes test_main.c test_world.c test_capture.c test_tag.c test_team_bot.c
    test_determinism.c "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_store.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c" ${units})
target_include_directories(test_game_ai_team_modes PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_ai_team_modes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(test_game_ai_team_modes PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_game_ai_team_modes PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(test_game_ai_team_modes PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_game_ai_team_modes PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_game_ai_team_modes PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_game_ai_team_modes PRIVATE motech_core motech_render motech_pack rw_modes)
if(UNIX)
    target_link_libraries(test_game_ai_team_modes PRIVATE m)
endif()

foreach(suite capture tag team_bot determinism)
    add_test(NAME game_ai_team_modes_${suite} COMMAND test_game_ai_team_modes ${suite})
    set_tests_properties(game_ai_team_modes_${suite} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
