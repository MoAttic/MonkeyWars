# SPDX-License-Identifier: GPL-3.0-or-later
# The scenario harness (code/sys/n64/harness). The unit test needs no game. With RAGE_DECOMP_ROM set, every scenario of the
# default set runs on the harness variant of the game, one at a time (frame times are only honest on an idle host), then
# the summary reads their reports: ctest -L harness, or with the rest of the game image checks, ctest -L image.
set(harness_dir "${PROJECT_SOURCE_DIR}/code/sys/n64/harness")
set(harness_floors "${CMAKE_CURRENT_SOURCE_DIR}/fps-floors.txt")
# The catalog's default set in its own order; test_harness fails when the two differ.
set(harness_default_scenarios
    demo-4bot-hopeless split-1p-hopeless split-2p-hopeless split-3p-hopeless split-4p-hopeless split-4p-stronghold
    menus charselect-4p-sweep match-results-1p trials-1p-win trials-1p-cathedral-preview pause-4p cheats-4p-random)

add_executable(test_harness test_harness.c "${harness_dir}/harness_catalog.c" "${harness_dir}/harness_script.c"
    "${harness_dir}/harness_stats.c")
target_include_directories(test_harness PRIVATE "${harness_dir}")
rw_warnings(test_harness)
add_test(NAME harness_catalog COMMAND test_harness "${harness_floors}" ${harness_default_scenarios})
set_tests_properties(harness_catalog PROPERTIES LABELS unit TIMEOUT 10)

if(RAGE_DECOMP_ROM AND TARGET ragewars_harness)
    set(harness_work "${CMAKE_CURRENT_BINARY_DIR}/runs")
    add_test(NAME harness_clean COMMAND "${CMAKE_COMMAND}" -E rm -rf "${harness_work}")
    add_test(NAME harness_prepare COMMAND "${CMAKE_COMMAND}" -E make_directory "${harness_work}/user")
    set_tests_properties(harness_clean PROPERTIES LABELS "harness;image" FIXTURES_SETUP harness_clean)
    set_tests_properties(harness_prepare PROPERTIES LABELS "harness;image" FIXTURES_SETUP harness_work
        FIXTURES_REQUIRED harness_clean)
    set(harness_runs)
    foreach(scenario IN LISTS harness_default_scenarios)
        add_test(NAME harness_${scenario} COMMAND ragewars_harness --harness ${scenario}
            --harness-report "${harness_work}/${scenario}.json" --harness-floors "${harness_floors}"
            --rom "${RAGE_DECOMP_ROM}" --user-dir "${harness_work}/user" --offscreen --no-dialog)
        set_tests_properties(harness_${scenario} PROPERTIES LABELS "harness;image" RUN_SERIAL ON TIMEOUT 120
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED harness_work)
        list(APPEND harness_runs harness_${scenario})
    endforeach()
    # After every run, passed or not: the table and summary.json of their reports.
    add_test(NAME harness_summary COMMAND ragewars_harness --harness-summary "${harness_work}")
    set_tests_properties(harness_summary PROPERTIES LABELS "harness;image" TIMEOUT 10 RUN_SERIAL ON
        DEPENDS "${harness_runs}" FIXTURES_REQUIRED harness_work)
endif()
