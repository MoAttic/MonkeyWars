# SPDX-License-Identifier: GPL-3.0-or-later
# The match medals, scoreboard fields, result screens, game over delay, name spinners and letterbox of the real game library
# at and past the edges of their records.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_scoreboard_gamemodes_edges test_scoreboard_gamemodes_edges.c)
rw_warnings(test_scoreboard_gamemodes_edges)
target_include_directories(test_scoreboard_gamemodes_edges PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_scoreboard_gamemodes_edges PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_scoreboard_gamemodes_edges PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_scoreboard_gamemodes_edges PRIVATE rw_engine)
# The test stands in for the screens, the card, the fill and the label length, so its own calls win over the game's.
target_link_options(test_scoreboard_gamemodes_edges PRIVATE -Wl,--allow-multiple-definition)
set(scoreboard_cases qualifies medal_seats medal_ties medal_thresholds medal_clock counters rank_titles result_text
    score_fields post_results save_refusals game_over name_spinner letterbox)
foreach(test_case IN LISTS scoreboard_cases)
    add_test(NAME "scoreboard_edges_${test_case}" COMMAND test_scoreboard_gamemodes_edges "${test_case}")
    set_tests_properties("scoreboard_edges_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
