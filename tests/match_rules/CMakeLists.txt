# SPDX-License-Identifier: GPL-3.0-or-later
# The team score and the Frag Tag rounds with their music: the real units against the one settings record, with the engine calls recorded.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(team_score_units "${game}/AI/PLAYERAI/PLAYERAI.c" "${game}/DATA/NATIVE/game_values.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c" "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/body_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c")
set(frag_tag_units "${game}/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c"
    "${game}/AI/PLAYER/PLAYER_UPDATEFRAGTAGSELECTION_DATA.c" "${game}/AI/PLAYER/PLAYER_GETAMMOCAPACITY.c"
    "${game}/AI/PLAYER/PLAYER_UPDATEPLAYEREFFECTLIGHTS.c" "${game}/OVLGAME/PLAYER/PLAYER_STARTPLAYERANIMATION.c")
set(frag_tag_music_units ${frag_tag_units} "${game}/FRONTEND/STAGE/STAGE.c"
    "${game}/FRONTEND/TEAM_ASSIGN/TEAM_ASSIGN.c" "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c"
    "${game}/DATA/NATIVE/audio.c" "${game}/FRONTEND/PAUSE/PAUSE_STATE.c"
    "${game}/ENGINE/SCENE/SCENE_DRAWTRANSPARENTOBJECTS.c" "${game}/ENGINE/GAMEFLOW/DRAWMODE4BACKDROP.c"
    "${game}/PICKUP/PICKUP_APPLYSPECIALPICKUP.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_store.c")
set_source_files_properties(${team_score_units} ${frag_tag_music_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
list(APPEND frag_tag_units "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c") # the music units name the clock themselves
foreach(name team_score frag_tag frag_tag_music)
    set(target "test_${name}")
    add_executable(${target} "test_${name}.c" "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
        "${PROJECT_SOURCE_DIR}/tests/plain_match/no_viewports.c" ${${name}_units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
    target_link_libraries(${target} PRIVATE motech_core motech_pause motech_render rw_modes m)
    add_test(NAME match_rules_${name} COMMAND ${target})
    set_tests_properties(match_rules_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
