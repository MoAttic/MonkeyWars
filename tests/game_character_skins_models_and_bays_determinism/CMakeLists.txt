# SPDX-License-Identifier: GPL-3.0-or-later
# The character select bays, the special and menu models, the skins and team colors, and the stats and loadouts of the
# real game units give the same digest from two processes whose memory was filled with different bytes. The engine,
# the renderer, the screen registry and the world are faked.
if(WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units
    "${game}/MENU/CHARACTER_UNLOCKS/CHARACTER_UNLOCKS.c"
    "${game}/MENU/MODELS/MENU_MODELS.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/bay_view.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_drawer.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c"
    "${game}/FIGHTER/FIGHTER_ROSTER.c"
    "${game}/FRONTEND/MODEL/MODEL.c"
    "${game}/FRONTEND/PREVIEW/PREVIEW.c"
    "${PROJECT_SOURCE_DIR}/code/ui/model_sweep.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_bay.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_shape.c"
    "${game}/FRONTEND/PREVIEW/PREVIEW_STAGE.c"
    "${game}/FRONTEND/PREVIEW/FRONTEND_DRAWMODELPREVIEW.c"
    "${game}/FRONTEND/EQUIP/EQUIP.c"
    "${game}/FRONTEND/EQUIP/EQUIP_ACTIVATEEQUIPMENTPANEL.c"
    "${game}/FRONTEND/EQUIP/EQUIP_SELECTION.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${game}/FRONTEND/RANDOM/RANDOM_CHOOSERANDOMCHARACTER.c"
    "${game}/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c"
    "${game}/AI/PLAYER/PLAYERAI_FINDTRANSIENTPLAYER.c"
    "${game}/AI/PLAYER/PLAYER_GETAMMOCAPACITY.c"
    "${game}/ENGINE/GRAPHU64/BUILDDIRECTIONMATRIX.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/DATA/NATIVE/canonical_globals.c"
    "${game}/DATA/NATIVE/frontend.c"
    "${game}/DATA/NATIVE/frontend_values.c"
    "${game}/DATA/NATIVE/game_tables.c"
    "${game}/DATA/NATIVE/game_values.c"
    "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/runtime.c"
    "${game}/DATA/NATIVE/state.c"
    "${game}/DATA/OVERLAYS/EIGHT/LINKTABLES/G_MENUPLAYERSCISSORRECTS.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set(own test_character_determinism.c engine_seam.c)
set_source_files_properties(${own} PROPERTIES COMPILE_OPTIONS "-Werror")
set(target test_game_character_determinism)
add_executable(${target} ${own} "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c" "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arsenal.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_packs.c" "${PROJECT_SOURCE_DIR}/code/assets/pack_cast.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_unlock.c" ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _DEFAULT_SOURCE)
# Only the functions the test reaches are linked: the rest of the game units is dropped with the sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport motech_interp rw_modes m)
if(TARGET rage_options) # the sanitizer build flags
    target_link_libraries(${target} PRIVATE rage_options)
endif()
if(RAGE_SANITIZERS) # the guards around globals would keep the unused tables of the data units, and their references
    set(data_units ${units})
    list(FILTER data_units INCLUDE REGEX "/DATA/")
    set_source_files_properties(${data_units} PROPERTIES COMPILE_OPTIONS "-w;-fno-sanitize=address")
endif()
# Every run is one entry: each cell of each suite under each fill. character_determinism_<suite> compares what they
# wrote, and a cell that is not listed here fails it. A suite is <name>:<cells>.
foreach(suite IN ITEMS roster:4 bays-wide:8 bays-small:8 teams:4)
    string(REPLACE ":" ";" suite "${suite}")
    list(GET suite 0 name)
    list(GET suite 1 cells)
    math(EXPR last "${cells} - 1")
    set(test character_determinism_${name})
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(cell RANGE ${last})
        foreach(fill RANGE 1)
            set(run ${test}_${cell}_${fill})
            add_test(NAME ${run} COMMAND ${target} run ${name} ${cell} ${fill} "${folder}")
            set_tests_properties(${run} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${test})
        endforeach()
    endforeach()
    add_test(NAME ${test} COMMAND ${target} check ${name} "${folder}")
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${test})
endforeach()
