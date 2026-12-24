# SPDX-License-Identifier: GPL-3.0-or-later
# The scenario runner (code/client). The unit test needs no game. With RAGE_DECOMP_ROM set, every scenario of the
# default set runs on the runner variant of the game, one at a time (frame times are only honest on an idle host), then
# the summary reads their reports: ctest -L runner, or with the rest of the game image checks, ctest -L image.
# The three test layers: unit (every build, each test within 100 ms), slice (these default scenarios: ctest -L slice) and
# permutation (the combination matrix below: ctest -L permutation, narrowed by -R, such as -R match-2p-hopeless).
set(runner_dir "${PROJECT_SOURCE_DIR}/code/client")
set(runner_floors "${CMAKE_CURRENT_SOURCE_DIR}/fps-floors.txt")
# The catalog's default set in its own order; test_runner fails when the two differ.
set(runner_default_scenarios
    4bot-demo-hopeless 1p-hopeless 2p-splitscreen-hopeless 3p-splitscreen-hopeless 4p-splitscreen-hopeless
    4p-splitscreen-stronghold
    menus charselect-4p-sweep create-match-1p create-match-2p match-results-1p trials-1p-win trials-1p-cathedral-preview
    trials-1p-boss-bastille trials-1p-boss-mantid trials-1p-boss-fight trials-1p-boss-talset
    pause-4p pause-player-options cheats-4p-random console-quickmatch-2p-hopeless console-quickmatch-3p-cathedral
    console-demo-3bot-stronghold)

# Layer 3, permutation: every player count with every level and both Quickmatch kinds, ids match-<n>p-<level>-<kind>.
# test_runner fails when this list and the catalog differ.
set(runner_level_slugs
    proving-grounds basic-training crossroads grim-retreat cathedral fallout boxed-set dire-straight prey warehouse
    water-temple bomb-shelter tempered earth-temple fire-temple mystic bottleneck tightrope the-pit leap-of-faith
    wicked-dance bunker amphitheater fire-walker crypts breakdown retaliation hopeless matrix fathom the-pedestal
    defcon-5 spirit-temple stronghold courtyard starlight)
set(runner_permutation_scenarios)
foreach(level IN LISTS runner_level_slugs)
    foreach(kind fragtag bloodlust)
        foreach(humans 1 2 3 4)
            list(APPEND runner_permutation_scenarios match-${humans}p-${level}-${kind})
        endforeach()
    endforeach()
endforeach()

# The weapon check: four weapon ids a run, all 22 of them. test_runner fails when this list and the catalog differ.
set(runner_weapon_fire_scenarios
    weapon-fire-0-3 weapon-fire-4-7 weapon-fire-8-11 weapon-fire-12-15 weapon-fire-16-19 weapon-fire-20-21)

# The e2e suite for the runner build: cmake/test_discovery.cmake adds it once every game target exists, and it has nothing
# to run in a build with no monkeywars_runner. Fast loop with no full gate:
#   ninja -C <build> monkeywars_runner      incremental build of the runner variant only
#   ninja -C <build> e2e-menus             that build, then the menu slice (also e2e-gameplay, e2e-aspect, e2e-resolution)
#   ctest --test-dir <build> -L e2e_menus  the slice alone, narrowed further by -R
if(NOT TARGET monkeywars_runner)
    return()
endif()
# Slices of the default scenarios by what they exercise, as CTest labels e2e_menus and e2e_gameplay.
set(runner_menu_scenarios menus charselect-4p-sweep create-match-1p create-match-2p pause-4p pause-player-options cheats-4p-random
    console-quickmatch-2p-hopeless console-quickmatch-3p-cathedral)
# Layer 2b, view: a menu run and a split screen match at unusual aspect ratios and at high resolution, as
# <slug>:<width>x<height>. The picture size comes from the window, so these catch layout and scaling faults.
set(runner_aspect_views ultrawide:2560x1080 superwide:5120x1440 four-three:1024x768 square:1000x1000 portrait:800x1280
    tiny:320x240)
set(runner_resolution_views fullhd:1920x1080 qhd:2560x1440 uhd4k:3840x2160 uhd8k:7680x4320)
set(runner_view_scenarios menus 2p-splitscreen-hopeless)
add_executable(test_runner test_runner.c "${runner_dir}/cl_runner_catalog.c" "${runner_dir}/cl_runner_script.c"
    "${runner_dir}/cl_runner_stats.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_matchspec.c"
    "${runner_dir}/cl_runner_match.c")
target_include_directories(test_runner PRIVATE "${runner_dir}" "${PROJECT_SOURCE_DIR}/code/sys")
find_package(Threads REQUIRED)
target_link_libraries(test_runner PRIVATE motech_core Threads::Threads)
rw_warnings(test_runner)
add_test(NAME runner_catalog COMMAND test_runner "${runner_floors}" ${runner_default_scenarios}
    --weapon-fire ${runner_weapon_fire_scenarios} --permutations ${runner_permutation_scenarios})
set_tests_properties(runner_catalog PROPERTIES LABELS unit TIMEOUT 10)
add_test(NAME ci_runner_parallel COMMAND sh "${PROJECT_SOURCE_DIR}/ci/runner/test_run_parallel_scenarios.sh")
set_tests_properties(ci_runner_parallel PROPERTIES LABELS unit TIMEOUT 30)

if(RAGE_DECOMP_ROM AND TARGET monkeywars_runner)
    set(runner_work "${CMAKE_CURRENT_BINARY_DIR}/runs")
    add_test(NAME runner_clean COMMAND "${CMAKE_COMMAND}" -E rm -rf "${runner_work}")
    add_test(NAME runner_prepare COMMAND "${CMAKE_COMMAND}" -E make_directory "${runner_work}/user")
    set_tests_properties(runner_clean PROPERTIES LABELS "runner;image" FIXTURES_SETUP runner_clean)
    set_tests_properties(runner_prepare PROPERTIES LABELS "runner;image" FIXTURES_SETUP runner_work
        FIXTURES_REQUIRED runner_clean)
    set(runner_runs)
    foreach(scenario IN LISTS runner_default_scenarios)
        # The cheats run is long and neither reads a pixel nor holds a frame floor, so it draws a small picture. The
        # 4p-splitscreen scenarios hold four views at the full size.
        set(runner_picture)
        if(scenario STREQUAL "cheats-4p-random")
            set(runner_picture +set r_windowWidth 320 +set r_windowHeight 240)
        endif()
        add_test(NAME runner_${scenario} COMMAND monkeywars_runner --runner ${scenario}
            --runner-report "${runner_work}/${scenario}.json" --runner-floors "${runner_floors}"
            --rom "${RAGE_DECOMP_ROM}" --user-dir "${runner_work}/user" ${runner_picture})
        if(scenario IN_LIST runner_menu_scenarios)
            set(runner_slice e2e_menus)
        else()
            set(runner_slice e2e_gameplay)
        endif()
        set_tests_properties(runner_${scenario} PROPERTIES LABELS "runner;image;slice;${runner_slice}" RUN_SERIAL ON TIMEOUT 120
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED runner_work)
        list(APPEND runner_runs runner_${scenario})
    endforeach()
    # Layer 3: the whole matrix, never in the default gate. Pick a piece with a selector, for example
    # ctest -L permutation -R match-2p-hopeless, or run all of it after a shim is stripped: ctest -L permutation.
    foreach(scenario IN LISTS runner_permutation_scenarios)
        add_test(NAME permutation_${scenario} COMMAND monkeywars_runner --runner ${scenario}
            --runner-report "${runner_work}/${scenario}.json" --runner-floors "${runner_floors}"
            --rom "${RAGE_DECOMP_ROM}" --user-dir "${runner_work}/user")
        set_tests_properties(permutation_${scenario} PROPERTIES LABELS "runner;permutation" RUN_SERIAL ON TIMEOUT 120
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED runner_work)
    endforeach()
    # Every weapon in the hands of four players on a real arena: both modes supplied, empty, one round short and locked.
    foreach(scenario IN LISTS runner_weapon_fire_scenarios)
        add_test(NAME runner_${scenario} COMMAND monkeywars_runner --runner ${scenario}
            --runner-report "${runner_work}/${scenario}.json"
            --rom "${RAGE_DECOMP_ROM}" --user-dir "${runner_work}/user" # a small picture: the check reads no pixels
            +set r_windowWidth 320 +set r_windowHeight 240)
        set_tests_properties(runner_${scenario} PROPERTIES LABELS "runner;image;e2e_weapon_fire" RUN_SERIAL ON TIMEOUT 900
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED runner_work)
        list(APPEND runner_runs runner_${scenario})
    endforeach()
    # The shared random record of the idle demo after 600 fixed ticks, twice, against the recorded golden (frame-oracle.txt).
    add_test(NAME runner_frame_oracle COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_frame_oracle.sh"
        --runner "$<TARGET_FILE:monkeywars_runner>" --rom "${RAGE_DECOMP_ROM}" --scenario 4bot-demo-hopeless
        --golden "${CMAKE_CURRENT_SOURCE_DIR}/frame-oracle.txt" --work "${runner_work}/frame-oracle")
    set_tests_properties(runner_frame_oracle PROPERTIES LABELS "runner;image" RUN_SERIAL ON TIMEOUT 500
        FIXTURES_REQUIRED runner_work)
    # The same oracle over matches with scripted players.
    foreach(scenario 1p-hopeless 4p-splitscreen-hopeless)
        add_test(NAME runner_frame_oracle_${scenario} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_frame_oracle.sh"
            --runner "$<TARGET_FILE:monkeywars_runner>" --rom "${RAGE_DECOMP_ROM}" --scenario ${scenario}
            --golden "${CMAKE_CURRENT_SOURCE_DIR}/frame-oracle-${scenario}.txt" --work "${runner_work}/frame-oracle-${scenario}")
        set_tests_properties(runner_frame_oracle_${scenario} PROPERTIES LABELS "runner;image" RUN_SERIAL ON TIMEOUT 500
            FIXTURES_REQUIRED runner_work)
    endforeach()
    # Layer 2b: the views. No frame floor applies, because the floors are set for the default window.
    foreach(kind aspect resolution)
        foreach(view IN LISTS runner_${kind}_views)
            string(REPLACE ":" ";" parts "${view}")
            list(GET parts 0 slug)
            list(GET parts 1 size)
            string(REPLACE "x" ";" dims "${size}")
            list(GET dims 0 width)
            list(GET dims 1 height)
            foreach(scenario IN LISTS runner_view_scenarios)
                set(name view_${kind}_${scenario}_${slug})
                add_test(NAME ${name} COMMAND monkeywars_runner --runner ${scenario}
                    --runner-report "${runner_work}/${name}.json"
                    --rom "${RAGE_DECOMP_ROM}" --user-dir "${runner_work}/user"                    +set r_windowWidth ${width} +set r_windowHeight ${height})
                set_tests_properties(${name} PROPERTIES LABELS "runner;image;e2e_${kind}" RUN_SERIAL ON TIMEOUT 300
                    ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED runner_work)
            endforeach()
        endforeach()
    endforeach()
    # Layer 2c: low detail weapon model combinations alongside the high detail default.
    foreach(scenario 1p-hopeless 4p-splitscreen-hopeless 4bot-demo-hopeless)
        set(name runner_lowres_weapons_${scenario})
        add_test(NAME ${name} COMMAND monkeywars_runner --runner ${scenario}
            --runner-report "${runner_work}/${name}.json" --runner-floors "${runner_floors}"
            --rom "${RAGE_DECOMP_ROM}" --user-dir "${runner_work}/user"            +set g_weaponModels 2)
        set_tests_properties(${name} PROPERTIES LABELS "runner;image;slice;e2e_gameplay;e2e_weapon_detail" RUN_SERIAL ON TIMEOUT 120
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED runner_work)
        list(APPEND runner_runs ${name})
    endforeach()
    # A frame the menus refused to draw, a refused music track or a closed audio plugin fails the scenario that logged it.
    set_tests_properties(${runner_runs} PROPERTIES
        FAIL_REGULAR_EXPRESSION "the menus were refused|music refused|audio: open failed")
    # One target per slice: build only the runner variant, then run just that slice.
    foreach(slice menus gameplay aspect resolution weapon_fire)
        add_custom_target(e2e-${slice}
            COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${PROJECT_BINARY_DIR}" -L e2e_${slice} --output-on-failure
            DEPENDS monkeywars_runner USES_TERMINAL)
    endforeach()
    # After every run, passed or not: the table and summary.json of their reports.
    add_test(NAME runner_summary COMMAND monkeywars_runner --runner-summary "${runner_work}")
    set_tests_properties(runner_summary PROPERTIES LABELS "runner;image" TIMEOUT 10 RUN_SERIAL ON
        DEPENDS "${runner_runs}" FIXTURES_REQUIRED runner_work)
endif()
