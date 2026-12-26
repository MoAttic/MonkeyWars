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
        create_match_continue match_time_up match_results_stats match_results_win match_results_quit pause_options_opens
        pause_resume pause_confirm_no pause_video_mode trial_win_catalog trial_final_win trial_preview_holds
        trial_preview_leave boss_bastille boss_mantid boss_fight boss_talset arena_select demo_4bot_seats demo_4bot_level
        demo_4bot_cast)
    add_test(NAME flow_${flow} COMMAND test_runner_flows ${flow})
    set_tests_properties(flow_${flow} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
