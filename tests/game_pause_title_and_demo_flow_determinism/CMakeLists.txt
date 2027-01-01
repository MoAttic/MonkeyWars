# SPDX-License-Identifier: GPL-3.0-or-later
# The top level game flow run for real: boot to title, the title screens, the attract demo, the pause bay and the way
# back to the frontend, stepped by Game_Tick. The screen stack, audio, scene and cache units are stand ins. The linker
# drops the functions of each unit that no case reaches. Each case runs in its own process, so every static starts fresh.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core OR NOT UNIX)
    return()
endif()
set(flow_src "${PROJECT_SOURCE_DIR}/code/game/src")
add_executable(test_game_flow_determinism "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    test_game_flow_determinism.c
    flow_stubs.c
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_store.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_packs.c" "${PROJECT_SOURCE_DIR}/code/assets/pack_cast.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_unlock.c"
    "${flow_src}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${flow_src}/MENU/SETTINGS/MENU_PAUSELOADOUT.c"
    "${flow_src}/ENGINE/GAMEFLOW.c"
    "${flow_src}/ENGINE/GAMEFLOW/ADVANCEDISPLAYFRAME.c"
    "${flow_src}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c"
    "${flow_src}/ENGINE/GAMEFLOW/BOOT_SEQUENCE.c"
    "${flow_src}/ENGINE/GAMEFLOW/BUILDANDSUBMITSESSIONFRAME.c"
    "${flow_src}/ENGINE/GAMEFLOW/CONFIGUREVIDEOANDENTERMODEUS.c"
    "${flow_src}/ENGINE/GAMEFLOW/DRAWINTROBACKDROP.c"
    "${flow_src}/ENGINE/GAMEFLOW/DRAWMODE4BACKDROP.c"
    "${flow_src}/ENGINE/GAMEFLOW/DRAWSESSIONWITHATTRACTTIMEOUT.c"
    "${flow_src}/ENGINE/GAMEFLOW/UPDATEFADETRANSITION.c"
    "${flow_src}/ENGINE/GAMEFLOW/UPDATEFRAMETIMING.c"
    "${flow_src}/ENGINE/GAMEFLOW/UPDATEGAMEMODE.c"
    "${flow_src}/ENGINE/CONTROL/CONTROL_CYCLEACTORSNAPSHOTMODE.c"
    "${flow_src}/AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.c"
    "${flow_src}/NET/PLAYER_COMMAND.c"
    "${flow_src}/FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.c"
    "${flow_src}/FRONTEND/MATCH_REASON/MATCH_REASON.c"
    "${flow_src}/FRONTEND/PAUSE/PAUSE_ACTION.c"
    "${flow_src}/FRONTEND/PAUSE/PAUSE_STATE.c"
    "${flow_src}/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c"
    "${flow_src}/FRONTEND/RESULTS/RESULTS_ACTION.c"
    "${flow_src}/MENU/TITLE/MENU_TITLEACTION.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_showcase.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/support_state.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/title_prompt.c")
target_compile_features(test_game_flow_determinism PRIVATE c_std_23)
target_include_directories(test_game_flow_determinism PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_flow_determinism PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_game_flow_determinism PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_game_flow_determinism PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_game_flow_determinism PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_game_flow_determinism PRIVATE -Wl,--gc-sections "LINKER:--wrap=motech_engine_rng_seed"
    "LINKER:--wrap=Cinema_IsSequenceActive" "LINKER:--wrap=Cinema_RequestSequenceFade")
target_link_libraries(test_game_flow_determinism PRIVATE motech_core motech_pause rw_modes m)
# One entry per scenario, read from the table of the source so none can be left out.
set(source "${CMAKE_CURRENT_SOURCE_DIR}/test_game_flow_determinism.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
file(STRINGS "${source}" scenarios REGEX "^    SCENARIO\\([a-z_]+\\),$")
foreach(line IN LISTS scenarios)
    string(REGEX REPLACE "^    SCENARIO\\(([a-z_]+)\\),$" "\\1" scenario "${line}")
    add_test(NAME game_flow_${scenario} COMMAND test_game_flow_determinism ${scenario})
    set_tests_properties(game_flow_${scenario} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

# The matrix: every input is one entry that writes its digests, and game_flow_determinism compares them. An input it
# misses fails the comparison. The words are poison width height player leave rate.
set(folder "${CMAKE_CURRENT_BINARY_DIR}/matrix")
file(MAKE_DIRECTORY "${folder}")
set(inputs 165-640-480-3-0-60 165-640-480-0-1-60)
foreach(size 20000-10984 1337-777 419-1999 640-480)
    foreach(rate 37 60 144 984)
        foreach(poison 165 90)
            list(APPEND inputs ${poison}-${size}-0-0-${rate})
        endforeach()
    endforeach()
endforeach()
foreach(key IN LISTS inputs)
    string(REPLACE "-" ";" words "${key}")
    add_test(NAME game_flow_determinism_${key}
        COMMAND test_game_flow_determinism determinism run ${words} "${folder}/${key}")
    set_tests_properties(game_flow_determinism_${key} PROPERTIES LABELS unit TIMEOUT 10
        FIXTURES_SETUP game_flow_matrix)
endforeach()
add_test(NAME game_flow_determinism COMMAND test_game_flow_determinism determinism check "${folder}")
set_tests_properties(game_flow_determinism PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED game_flow_matrix)
