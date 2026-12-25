# SPDX-License-Identifier: GPL-3.0-or-later
# Match rules, scoring, the results table, awards and trial progression of the real game library give the same digest in
# fresh processes whose stack and heap were filled with different bytes. Each scenario forks its runs, so POSIX only.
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
foreach(scenario lifecycle frag_tag clock_views scoring limits scoreboard end_reason awards trials)
    set(name "game_multi_match_and_trials_determinism_${scenario}")
    add_test(NAME ${name} COMMAND ${target} ${scenario})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
