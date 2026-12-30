# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of bot target selection, weapon choice and ammunition, turrets, aim clamping and the flag marker. Each
# program compiles the real units it checks and records the calls they make. What it does not reach is dropped with its
# sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(edge_targets_units "${game}/AI/NAV/TARGET/TARGET.c" "${game}/AI/NAV/ATTACKTARGET/ATTACKTARGET.c"
    "${game}/AI/NAV/TEAMMARKER/TEAMMARKER.c")
set(edge_weapons_units "${game}/AI/WEAPON/WEAPON.c" "${game}/AI/NAV/WEAPONSELECT/WEAPONSELECT.c"
    "${game}/AI/NAV/RANDOMWEAPON/RANDOMWEAPON.c" "${game}/AI/PLAYER/PLAYERAI_RESPAWNFRAGTAGPLAYER.c"
    "${game}/AI/WEAPONSHAKE/WEAPONSHAKE.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c" "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c")
set(edge_turrets_units "${game}/AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c" "${game}/AI/ENEMIES/TURRETAI/TURRET_MOVE.c"
    "${game}/AI/ENEMIES/TURRETAI/AI_DYNTURRETCANSEEPLAYER.c" "${game}/AI/BARREL/BARREL_APPLYCLAMPEDTURN.c"
    "${game}/AI/BARREL/BARREL_GETSIGNEDANGLETOPOINT.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c")
set_source_files_properties(${edge_targets_units} ${edge_weapons_units} ${edge_turrets_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
# Only the value easing comes from the math unit. The tests script its random rolls, and give an arc cosine that needs no
# cartridge tables, so the unit's own two step aside.
set_source_files_properties("${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c" PROPERTIES
    COMPILE_DEFINITIONS "Graphu64_NextRandom=Graphu64_UnscriptedRandom;Graphu64_ArcCos=Graphu64_TableArcCos")
foreach(name targets weapons turrets)
    set(target "test_edge_${name}")
    add_executable(${target} "test_edge_${name}.c" "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c" ${edge_${name}_units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(${target} PRIVATE motech_core motech_render rw_modes)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME bot_edges_${name} COMMAND ${target})
    set_tests_properties(bot_edges_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
