# SPDX-License-Identifier: GPL-3.0-or-later
# The screens of code/ui/screens open through the real registry, and only the game side of the seam is faked. One suite
# walks the match, options, pause and players screens through input and rebuilds, the other the title, trials, results,
# cartridge text and Controller Pak screens through their states. A third reads the Quickmatch page and starts each row.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name IN ITEMS match_options_pause_screens title_trials_results_and_pak quickmatch_rows)
    set(target test_ui_${name})
    add_executable(${target} ${target}.c)
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The test's own snapshots and G_MenuAction win over those of rw_game that the rest of the cartridge reaches.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    rw_warnings(${target})
    add_test(NAME ui_${name} COMMAND ${target})
    set_tests_properties(ui_${name} PROPERTIES TIMEOUT 10 LABELS unit)
endforeach()
