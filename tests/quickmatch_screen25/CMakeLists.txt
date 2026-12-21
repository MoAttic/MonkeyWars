# SPDX-License-Identifier: GPL-3.0-or-later
# Quickmatch through screen 25. Both programs link the game's own objects and stub what is around them.
function(rage_screen25_test name source)
    set(units ${ARGN})
    list(TRANSFORM units PREPEND "${PROJECT_BINARY_DIR}/decomp/src/")
    list(TRANSFORM units APPEND ".o")
    set_source_files_properties(${units} PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
    add_executable(${name} ${source} ${units})
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/shim" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/shim/boot")
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_options(${name} PRIVATE "LINKER:--gc-sections")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES LABELS unit)
endfunction()

rage_screen25_test(test_quickmatch_screen25 test_quickmatch_screen25.c
    FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.c
    MENU/OPTIONTRANSITION/OPTIONTRANSITION.c)
if(CMAKE_SIZEOF_VOID_P GREATER 4)
    rage_screen25_test(test_preview_motion test_preview_motion.c AI/DEVICES/MOVINGAI/MOVINGAI.c)
    rage_screen25_test(test_preview_triggered_motion test_preview_triggered_motion.c
        AI/DEVICES/MOVINGAI/TRIGGERED_UPDATETRIGGEREDMOTION.c)
    rage_screen25_test(test_actor_callbacks_guest64 test_actor_callbacks_guest64.c
        AI/DEVICES/DAMAGEAI/DAMAGEAI.c
        AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c
        ENGINE/INSTANCE/GOBJINST/GOBJINST.c)
    if(TARGET rw_renderer)
        target_link_libraries(test_actor_callbacks_guest64 PRIVATE rw_renderer)
    endif()
    rage_screen25_test(test_stack_pin_balance_guest64 test_stack_pin_balance_guest64.c
        ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORPOSE.c
        ENGINE/PARTICLE/GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c
        ENGINE/PARTICLE/PARTICLE_SPAWNCHILDEFFECT.c
        ENGINE/UNICOL/PLTFMCOL/PLTFMCOL.c)
    if(TARGET rw_renderer)
        target_link_libraries(test_stack_pin_balance_guest64 PRIVATE rw_renderer)
    endif()
endif()
rage_screen25_test(test_setup_indicators test_setup_indicators.c
    UI/TSMOS/SCREENS/SCENARIOSETUPSCREEN/SCENARIOSETUPSCREEN.c)
rage_screen25_test(test_sprite_number test_sprite_number.c ONSCRN/ONSCRN.c)
rage_screen25_test(test_options_cue test_options_cue.c
    UI/TSMOS/SCREENS/SCENARIOSETUPSCREEN/SCENARIOSETUPSCREEN.c
    FRONTEND/RESULTS/CTRIALCATALOGUE_SHOWTRIALOPTIONCHILDREN.c)
rage_screen25_test(test_start_round_players test_start_round_players.c
    ENGINE/SETN64/SETN64_STARTROUND.c)
rage_screen25_test(test_nav_graph_null_reset test_nav_graph_null_reset.c
    AI/NAV/ROAM/ROAM.c
    AI/NAV/ROAMGOAL/ROAMGOAL.c)
rage_screen25_test(test_pak_probe_rumble_coexist test_pak_probe_rumble_coexist.c
    MENU/PAK/NOTE/PAK_PROBESTATUS.c)
rage_screen25_test(test_frontend_query_after_pak_access test_frontend_query_after_pak_access.c
    ENGINE/CONTROL/render_controller_input.c
    MENU/PAK/NOTE/PAK_PROBESTATUS.c
    UI/TSMOS/TSMOS/TSMOS_UPDATEFRONTEND.c)
rage_screen25_test(test_pause_quit_query_after_rumble_reset test_pause_quit_query_after_rumble_reset.c
    FRONTEND/PAUSE/FRONTEND_DESTROYPAUSEMENU.c
    ENGINE/CONTROL/CONTROL_CYCLEACTORSNAPSHOTMODE.c
    ENGINE/CONTROL/CONTROL.c
    ENGINE/CONTROL/render_controller_input.c
    UI/TSMOS/TSMOS/TSMOS_UPDATEFRONTEND.c)
