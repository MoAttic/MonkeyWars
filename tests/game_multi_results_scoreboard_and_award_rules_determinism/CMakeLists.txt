# SPDX-License-Identifier: GPL-3.0-or-later
# Scoreboard order, medals, the screen flow and determinism of the match results, over the real game library. The test stands
# in for the screen stack, the card, the sound and the calls that leave the results.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_game_multi_results
    test_main.c
    results_fixture.c
    results_order_cases.c
    results_award_cases.c
    results_flow_cases.c
    results_determinism_cases.c)
target_include_directories(test_game_multi_results PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_multi_results PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_game_multi_results PRIVATE -Wall -Wextra -Werror -UNDEBUG -fno-strict-aliasing
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_multi_results PRIVATE rw_engine)
# The stand ins of the fixture win over the game's own functions of the same names.
target_link_options(test_game_multi_results PRIVATE -Wl,--allow-multiple-definition)

set(game_multi_results_cases
    solo_order objective_order team_order
    medal_boundaries medal_refusals win_record
    result_actions trial_presentation trial_map match_saves sweep
    poisoned_matrix round_isolation)
foreach(test_case IN LISTS game_multi_results_cases)
    add_test(NAME "game_multi_results_${test_case}" COMMAND test_game_multi_results "${test_case}")
    set_tests_properties("game_multi_results_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
