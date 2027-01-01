# SPDX-License-Identifier: GPL-3.0-or-later
# Bot seating, team dealing, difficulty tiers and their determinism. The real setup, draw, tier and weapon choice units
# run over the real tables and random layers. The engine calls are fakes in support.c.
if(NOT TARGET motech_core)
    return()
endif()

set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(original_units
    "${game}/AI/NAV/PLAYER/SCALED_UPDATETARGETPITCH.c"
    "${game}/AI/NAV/WEAPONSELECT/WEAPONSELECT.c"
    "${game}/DATA/FRONTEND/I/CONSTANTS/G_REWARDITEMTIERS.c"
    "${game}/DATA/NATIVE/canonical_globals.c"
    "${game}/DATA/NATIVE/game_tables.c"
    "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/steering.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/FRONTEND/EQUIP/EQUIP.c"
    "${game}/FRONTEND/JOIN/JOIN_CYCLEJOINREQUESTRANK.c"
    "${game}/FRONTEND/JOIN/JOIN_GETJOINREQUESTRANK.c"
    "${game}/FRONTEND/JOIN/JOIN_RANDOMIZEJOINREQUESTENTRIES.c"
    "${game}/FRONTEND/JOIN/JOIN_UPDATEJOINREQUESTDISPLAY.c"
    "${game}/FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${game}/FRONTEND/RANDOM/RANDOM_CHOOSERANDOMCHARACTER.c"
    "${game}/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c")
set_source_files_properties(${original_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

if(RAGE_SANITIZERS)
    # ASan registers every global of a unit, which keeps tables of the whole game alive past --gc-sections.
    set_property(SOURCE "${game}/DATA/NATIVE/game_tables.c" APPEND PROPERTY
        COMPILE_OPTIONS -mllvm -asan-globals=0)
endif()

set(units game_bot_setup_units)
add_library(${units} STATIC support.c ${original_units}
    "${game}/FIGHTER/FIGHTER_ROSTER.c"
    "${game}/FRONTEND/MATCH/MATCH_OPTIONS.c"
    "${game}/FRONTEND/TEAM_ASSIGN/TEAM_ASSIGN.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c" "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arsenal.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_packs.c" "${PROJECT_SOURCE_DIR}/code/assets/pack_cast.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_unlock.c"
    "${PROJECT_SOURCE_DIR}/code/client/cl_quick_match.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_note.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/mode_words.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c")
target_compile_features(${units} PUBLIC c_std_23)
target_include_directories(${units} PUBLIC "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${units} PUBLIC NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the tests' own units.
target_compile_options(${units} PUBLIC -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${units} PUBLIC rw_modes motech_core m)
if(RAGE_SANITIZERS)
    target_compile_options(${units} PUBLIC -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(${units} PUBLIC -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(${units} PUBLIC -Wl,-dead_strip)
else()
    target_link_options(${units} PUBLIC -Wl,--gc-sections)
endif()

foreach(name roster difficulty stability determinism)
    set(target test_game_bot_${name})
    add_executable(${target} test_${name}.c)
    target_link_libraries(${target} PRIVATE ${units})
    add_test(NAME game_bot_${name} COMMAND ${target})
    set_tests_properties(game_bot_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
