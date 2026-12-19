# SPDX-License-Identifier: GPL-3.0-or-later
# The scenario harness (code/sys/n64/harness). The unit test needs no game. With RAGE_DECOMP_ROM set, every scenario of the
# default set runs on the harness variant of the game, one at a time (frame times are only honest on an idle host), then
# the summary reads their reports: ctest -L harness, or with the rest of the game image checks, ctest -L image.
# The three test layers: unit (every build, each test within 100 ms), slice (these default scenarios: ctest -L slice) and
# permutation (the combination matrix below: ctest -L permutation, narrowed by -R, such as -R match-2p-hopeless).
set(harness_dir "${PROJECT_SOURCE_DIR}/code/sys/n64/harness")
set(harness_floors "${CMAKE_CURRENT_SOURCE_DIR}/fps-floors.txt")
# The catalog's default set in its own order; test_harness fails when the two differ.
set(harness_default_scenarios
    demo-4bot-hopeless split-1p-hopeless split-2p-hopeless split-3p-hopeless split-4p-hopeless split-4p-stronghold
    menus charselect-4p-sweep match-results-1p trials-1p-win trials-1p-cathedral-preview
    trials-1p-boss-bastille trials-1p-boss-mantid trials-1p-boss-fight trials-1p-boss-talset
    pause-4p cheats-4p-random console-quickplay-2p-hopeless console-quickplay-3p-cathedral
    console-demo-3bot-stronghold)

# Layer 3, permutation: every player count with every level and both Quickplay kinds, ids match-<n>p-<level>-<kind>.
# test_harness fails when this list and the catalog differ.
set(harness_level_slugs
    proving-grounds basic-training crossroads grim-retreat cathedral fallout boxed-set dire-straight prey warehouse
    water-temple bomb-shelter tempered earth-temple fire-temple mystic bottleneck tightrope the-pit leap-of-faith
    wicked-dance bunker amphitheater fire-walker crypts breakdown retaliation hopeless matrix fathom the-pedestal
    defcon-5 spirit-temple stronghold courtyard starlight)
set(harness_permutation_scenarios)
foreach(level IN LISTS harness_level_slugs)
    foreach(kind fragtag bloodlust)
        foreach(humans 1 2 3 4)
            list(APPEND harness_permutation_scenarios match-${humans}p-${level}-${kind})
        endforeach()
    endforeach()
endforeach()

# The e2e suite for the harness build: cmake/test_discovery.cmake adds it once every game target exists, and it has nothing
# to run in a build with no ragewars_harness. Fast loop with no full gate:
#   ninja -C <build> ragewars_harness      incremental build of the harness variant only
#   ninja -C <build> e2e-menus             that build, then the menu slice (also e2e-gameplay, e2e-aspect, e2e-resolution)
#   ctest --test-dir <build> -L e2e_menus  the slice alone, narrowed further by -R
if(NOT TARGET ragewars_harness)
    return()
endif()
# Slices of the default scenarios by what they exercise, as CTest labels e2e_menus and e2e_gameplay.
set(harness_menu_scenarios menus charselect-4p-sweep pause-4p cheats-4p-random console-quickplay-2p-hopeless
    console-quickplay-3p-cathedral)
# Layer 2b, view: a menu run and a split screen match at unusual aspect ratios and at high resolution, as
# <slug>:<width>x<height>. The picture size comes from the window, so these catch layout and scaling faults.
set(harness_aspect_views ultrawide:2560x1080 superwide:5120x1440 four-three:1024x768 square:1000x1000 portrait:800x1280
    tiny:320x240)
set(harness_resolution_views fullhd:1920x1080 qhd:2560x1440 uhd4k:3840x2160 uhd8k:7680x4320)
set(harness_view_scenarios menus split-2p-hopeless)
add_executable(test_harness test_harness.c "${harness_dir}/harness_catalog.c" "${harness_dir}/harness_script.c"
    "${harness_dir}/harness_stats.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_matchspec.c"
    "${PROJECT_SOURCE_DIR}/code/sys/n64/match_bridge.c")
target_include_directories(test_harness PRIVATE "${harness_dir}" "${PROJECT_SOURCE_DIR}/code/sys/n64")
find_package(Threads REQUIRED)
target_link_libraries(test_harness PRIVATE Threads::Threads)
rw_warnings(test_harness)
add_test(NAME harness_catalog COMMAND test_harness "${harness_floors}" ${harness_default_scenarios}
    --permutations ${harness_permutation_scenarios})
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
        if(scenario IN_LIST harness_menu_scenarios)
            set(harness_slice e2e_menus)
        else()
            set(harness_slice e2e_gameplay)
        endif()
        set_tests_properties(harness_${scenario} PROPERTIES LABELS "harness;image;slice;${harness_slice}" RUN_SERIAL ON TIMEOUT 120
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED harness_work)
        list(APPEND harness_runs harness_${scenario})
    endforeach()
    # Layer 3: the whole matrix, never in the default gate. Pick a piece with a selector, for example
    # ctest -L permutation -R match-2p-hopeless, or run all of it after a shim is stripped: ctest -L permutation.
    foreach(scenario IN LISTS harness_permutation_scenarios)
        add_test(NAME permutation_${scenario} COMMAND ragewars_harness --harness ${scenario}
            --harness-report "${harness_work}/${scenario}.json" --harness-floors "${harness_floors}"
            --rom "${RAGE_DECOMP_ROM}" --user-dir "${harness_work}/user" --offscreen --no-dialog)
        set_tests_properties(permutation_${scenario} PROPERTIES LABELS "harness;permutation" RUN_SERIAL ON TIMEOUT 120
            ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED harness_work)
    endforeach()
    # The guest thread order to retrace 600, twice, against the recorded golden (sched-oracle.txt).
    add_test(NAME harness_sched_oracle COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_sched_oracle.sh"
        --harness "$<TARGET_FILE:ragewars_harness>" --rom "${RAGE_DECOMP_ROM}"
        --golden "${CMAKE_CURRENT_SOURCE_DIR}/sched-oracle.txt" --work "${harness_work}/sched-oracle")
    set_tests_properties(harness_sched_oracle PROPERTIES LABELS "harness;image" RUN_SERIAL ON TIMEOUT 180
        FIXTURES_REQUIRED harness_work)
    # The same oracle over a whole scenario run of the live loop, where the resource workers load during play.
    foreach(scenario split-1p-hopeless split-4p-hopeless)
        add_test(NAME harness_sched_oracle_${scenario} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_sched_oracle.sh"
            --harness "$<TARGET_FILE:ragewars_harness>" --rom "${RAGE_DECOMP_ROM}" --scenario ${scenario}
            --golden "${CMAKE_CURRENT_SOURCE_DIR}/sched-oracle-${scenario}.txt" --work "${harness_work}/sched-oracle-${scenario}")
        set_tests_properties(harness_sched_oracle_${scenario} PROPERTIES LABELS "harness;image" RUN_SERIAL ON TIMEOUT 300
            FIXTURES_REQUIRED harness_work)
    endforeach()
    # Layer 2b: the views. No frame floor applies, because the floors are set for the default window.
    set(harness_shot_dirs)
    foreach(kind aspect resolution)
        foreach(view IN LISTS harness_${kind}_views)
            string(REPLACE ":" ";" parts "${view}")
            list(GET parts 0 slug)
            list(GET parts 1 size)
            string(REPLACE "x" ";" dims "${size}")
            list(GET dims 0 width)
            list(GET dims 1 height)
            foreach(scenario IN LISTS harness_view_scenarios)
                set(name view_${kind}_${scenario}_${slug})
                list(APPEND harness_shot_dirs "${harness_work}/${name}")
                add_test(NAME ${name} COMMAND ragewars_harness --harness ${scenario}
                    --harness-report "${harness_work}/${name}.json" --harness-shots "${harness_work}/${name}"
                    --rom "${RAGE_DECOMP_ROM}" --user-dir "${harness_work}/user" --offscreen --no-dialog
                    +set r_windowWidth ${width} +set r_windowHeight ${height})
                set_tests_properties(${name} PROPERTIES LABELS "harness;image;e2e_${kind}" RUN_SERIAL ON TIMEOUT 300
                    ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy" FIXTURES_REQUIRED harness_work)
            endforeach()
        endforeach()
    endforeach()
    # The harness writes shots into folders it does not create.
    add_test(NAME harness_view_dirs COMMAND "${CMAKE_COMMAND}" -E make_directory ${harness_shot_dirs})
    set_tests_properties(harness_view_dirs PROPERTIES LABELS "harness;image" FIXTURES_SETUP harness_work
        FIXTURES_REQUIRED harness_clean)
    # One target per slice: build only the harness variant, then run just that slice.
    foreach(slice menus gameplay aspect resolution)
        add_custom_target(e2e-${slice}
            COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${PROJECT_BINARY_DIR}" -L e2e_${slice} --output-on-failure
            DEPENDS ragewars_harness USES_TERMINAL)
    endforeach()
    # After every run, passed or not: the table and summary.json of their reports.
    add_test(NAME harness_summary COMMAND ragewars_harness --harness-summary "${harness_work}")
    set_tests_properties(harness_summary PROPERTIES LABELS "harness;image" TIMEOUT 10 RUN_SERIAL ON
        DEPENDS "${harness_runs}" FIXTURES_REQUIRED harness_work)
endif()
