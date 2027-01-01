# SPDX-License-Identifier: GPL-3.0-or-later
# The screen and match invariants of the menu and gameplay flows, one case a flow, over the real game library with the
# screen stack, the audio, the wipes and the match start faked.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_runner_flows test_runner_flows.c)
rw_warnings(test_runner_flows)
target_include_directories(test_runner_flows PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_runner_flows PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_runner_flows PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_runner_flows PRIVATE rw_engine)
# The test stands in for the seams it observes.
target_link_options(test_runner_flows PRIVATE -Wl,--allow-multiple-definition)
foreach(flow create_match_one_bot create_match_options_back create_match_arena_back create_match_notice_back
        create_match_rematch match_time_up match_results_stats match_results_win match_results_quit pause_options_opens
        pause_resume pause_confirm_no pause_video_mode trial_win_catalog trial_final_win trial_preview_holds
        trial_preview_leave boss_bastille boss_mantid boss_fight boss_talset arena_select demo_4bot_seats demo_4bot_level
        demo_4bot_cast)
    add_test(NAME flow_${flow} COMMAND test_runner_flows ${flow})
    set_tests_properties(flow_${flow} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
add_executable(test_match_flows test_match_flows.c "${PROJECT_SOURCE_DIR}/code/client/cl_runner_catalog.c")
rw_warnings(test_match_flows)
target_include_directories(test_match_flows PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_match_flows PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_match_flows PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_match_flows PRIVATE rw_engine m)
target_link_options(test_match_flows PRIVATE -Wl,--allow-multiple-definition)
foreach(flow match_1p_hopeless match_2p_hopeless match_3p_hopeless match_4p_hopeless match_4p_stronghold
        console_2p_hopeless console_3p_cathedral demo_3bot_stronghold match_of_the_net_starts match_random_cast match_every_count cheats_all_open levels_1p
        levels_2p levels_3p levels_4p levels_5p levels_6p levels_7p levels_8p split_to_sixteen select_cursors select_take_back options_back options_links player_options_back
        split_views menus_reach_n64_reset console_open_is_told)
    add_test(NAME flow_${flow} COMMAND test_match_flows ${flow})
    set_tests_properties(flow_${flow} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The menu scenarios of the runner, its script player pressing pads on the real menus of the headless game.
add_executable(test_menu_scenarios test_menu_scenarios.c ../fuzz/headless_game.c)
rw_warnings(test_menu_scenarios)
target_include_directories(test_menu_scenarios PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_menu_scenarios PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_menu_scenarios PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_menu_scenarios PRIVATE rw_engine)
target_link_options(test_menu_scenarios PRIVATE -Wl,--allow-multiple-definition)
foreach(scenario create-match-2p menus)
    add_test(NAME flow_pads_${scenario} COMMAND test_menu_scenarios ${scenario})
    set_tests_properties(flow_pads_${scenario} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
