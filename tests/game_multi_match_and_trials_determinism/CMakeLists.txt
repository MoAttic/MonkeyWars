# SPDX-License-Identifier: GPL-3.0-or-later
# Match rules, scoring, the results table, awards and trial progression of the real game library give the same digest in
# fresh processes whose stack and heap were filled with different bytes. Each run is one CTest entry, and the entry named
# after the scenario compares their digests.
if(NOT UNIX OR ANDROID OR NOT TARGET rw_engine)
    return()
endif()
set(target test_game_multi_match_and_trials_determinism)
add_executable(${target} test_determinism.c test_match.c test_scoring.c test_results.c test_progress.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _DEFAULT_SOURCE)
# The game headers are older C than the test's own units.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
# The test stands in for the screen, the sound, the card and the level data, so its own calls win over the game's.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
# Whole matches of the four match types of the cartridge against a table of end ticks, winners and scores.
add_executable(test_game_modes_pinned test_modes_pinned.c)
rw_warnings(test_game_modes_pinned)
target_include_directories(test_game_modes_pinned PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_modes_pinned PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _DEFAULT_SOURCE)
target_compile_options(test_game_modes_pinned PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_modes_pinned PRIVATE rw_engine)
target_link_options(test_game_modes_pinned PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_modes_pinned COMMAND test_game_modes_pinned)
set_tests_properties(game_modes_pinned PROPERTIES LABELS unit TIMEOUT 30)

foreach(scenario lifecycle frag_tag clock_views scoring limits scoreboard end_reason awards trials)
    set(name "game_multi_match_and_trials_determinism_${scenario}")
    set(digests)
    foreach(run "0;0xA5" "1;0x5A" "2;0xA5")
        list(GET run 0 index)
        list(GET run 1 fill)
        set(digest "${CMAKE_CURRENT_BINARY_DIR}/${scenario}.${index}")
        list(APPEND digests "${digest}")
        add_test(NAME ${name}_run${index} COMMAND ${target} ${scenario} run ${fill} "${digest}")
        set_tests_properties(${name}_run${index} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${name})
    endforeach()
    add_test(NAME ${name} COMMAND ${target} ${scenario} check ${digests})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${name})
endforeach()
