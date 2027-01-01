# SPDX-License-Identifier: GPL-3.0-or-later
# Thousands of Quickmatch matches in a row over the real draw, seating, arena lists, loadout tables and pack lists.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(tables
    "${game}/DATA/ARENA_CATALOGUE/ARENA_CATALOGUE.c"
    "${game}/DATA/FRONTEND/I/CONSTANTS/G_REWARDITEMTIERS.c"
    "${game}/DATA/NATIVE/canonical_globals.c"
    "${game}/DATA/NATIVE/dispatch.c"
    "${game}/DATA/NATIVE/frontend.c"
    "${game}/DATA/NATIVE/game_tables.c"
    "${game}/DATA/NATIVE/resident.c")
set(units
    ${tables}
    "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/FRONTEND/EQUIP/EQUIP.c"
    "${game}/FRONTEND/JOIN/JOIN_CYCLEJOINREQUESTRANK.c"
    "${game}/FRONTEND/JOIN/JOIN_RANDOMIZEJOINREQUESTENTRIES.c"
    "${game}/FRONTEND/JOIN/JOIN_UPDATEJOINREQUESTDISPLAY.c"
    "${game}/FIGHTER/FIGHTER_ROSTER.c"
    "${game}/FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${game}/FRONTEND/RANDOM/RANDOM_CHOOSERANDOMCHARACTER.c"
    "${game}/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c"
    "${game}/FRONTEND/SETUP/CUP.c"
    "${game}/FRONTEND/SETUP/ROTATION.c"
    "${game}/FRONTEND/SETUP/SETUP.c"
    "${game}/FRONTEND/TEAM_ASSIGN/TEAM_ASSIGN.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_cast.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_unlock.c"
    "${PROJECT_SOURCE_DIR}/code/client/cl_quick_match.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_note.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/mode_words.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arsenal.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
if(RAGE_SANITIZERS)
    # ASan registers every global of a unit, which keeps tables of the whole game alive past --gc-sections.
    set_property(SOURCE ${tables} APPEND PROPERTY COMPILE_OPTIONS -mllvm -asan-globals=0)
endif()
add_executable(test_quickmatch_rotation test_quickmatch_rotation.c ${units})
target_compile_features(test_quickmatch_rotation PRIVATE c_std_23)
target_include_directories(test_quickmatch_rotation PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_quickmatch_rotation PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_quickmatch_rotation PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_quickmatch_rotation PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_quickmatch_rotation PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_quickmatch_rotation PRIVATE -Wl,-dead_strip)
else()
    # The idle demo reads the seed of the run, which the test tells in place of an engine.
    target_link_options(test_quickmatch_rotation PRIVATE -Wl,--gc-sections "LINKER:--wrap=motech_engine_rng_seed")
endif()
target_link_libraries(test_quickmatch_rotation PRIVATE rw_modes motech_core motech_pack motech_ui motech_render motech_input m)
add_test(NAME quickmatch_rotation COMMAND test_quickmatch_rotation)
set_tests_properties(quickmatch_rotation PROPERTIES LABELS slice TIMEOUT 30)
