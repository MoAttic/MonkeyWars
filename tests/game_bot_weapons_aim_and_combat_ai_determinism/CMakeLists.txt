# SPDX-License-Identifier: GPL-3.0-or-later
# Bot combat: weapon choice, aim, fire gating, combat movement, difficulty tiers and determinism. The real AI units run over
# the real random streams and the real game constants. Their edges (collision, effects, packs, routes) are stubs in
# fixture.c, and the functions a test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(nav "${game}/AI/NAV")
set(units
    "${nav}/ATTACK/ATTACK.c"
    "${nav}/ATTACKTARGET/ATTACKTARGET.c"
    "${nav}/BALLISTIC/BALLISTIC.c"
    "${nav}/BEHAVIOUR/BEHAVIOUR.c"
    "${nav}/COMBAT/COMBAT.c"
    "${nav}/MANEUVER/MANEUVER.c"
    "${nav}/PLAYER/PLAYER.c"
    "${nav}/PLAYER/SCALED_UPDATETARGETPITCH.c"
    "${nav}/PLAYERSTATE/PLAYERSTATE.c"
    "${nav}/PORTAL/PORTAL.c"
    "${nav}/PORTAL/PORTAL_UPDATEALTERNATINGACTIONBURSTS.c"
    "${nav}/RANDOMWEAPON/RANDOMWEAPON.c"
    "${nav}/RESELECT/RESELECT.c"
    "${nav}/SIGHT/SIGHT.c"
    "${nav}/STALL/STALL.c"
    "${nav}/STRAFE/STRAFE.c"
    "${nav}/TARGET/TARGET.c"
    "${nav}/WEAPONSELECT/WEAPONSELECT.c"
    "${nav}/WHEEL/WHEEL.c"
    "${game}/AI/BARREL/BARREL_GETSIGNEDANGLETOPOINT.c"
    "${game}/AI/PLAYER/PLAYERAI_RESPAWNFRAGTAGPLAYER.c"
    "${game}/AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.c"
    "${game}/NET/PLAYER_COMMAND.c"
    "${game}/AI/WEAPON/WEAPON.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/ENGINE/UNICOL/POLYCOL/POLYCOL/XPLUS_NEXTRANDOMINTEGER_DATA.c"
    "${game}/DATA/COMMON/COMMON/G_ARCCOSENDPOINT.c"
    "${game}/DATA/NATIVE/constants.c"
    "${game}/DATA/NATIVE/game_values.c"
    "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/steering.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
# The test stands in for these, so the real ones take a name nothing calls and their sections are dropped.
set_source_files_properties("${nav}/BEHAVIOUR/BEHAVIOUR.c" PROPERTIES
    COMPILE_DEFINITIONS "Nav_RunBehaviorHandler=Real_Nav_RunBehaviorHandler")
set_source_files_properties("${nav}/PLAYER/PLAYER.c" PROPERTIES COMPILE_DEFINITIONS
    "Nav_SteerAlongRoute=Real_Nav_SteerAlongRoute;Nav_UpdatePlayerSteering=Real_Nav_UpdatePlayerSteering")
set_source_files_properties("${nav}/WHEEL/WHEEL.c" PROPERTIES
    COMPILE_DEFINITIONS "Wheel_MeasureWheelClearance=Real_Wheel_MeasureWheelClearance")

add_library(bot_combat_ai_units OBJECT fixture.c "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c"
    "${PROJECT_SOURCE_DIR}/tests/no_crowd/no_crowd.c" "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c" ${units})
target_include_directories(bot_combat_ai_units PUBLIC "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/qcommon"
    "${PROJECT_SOURCE_DIR}/code/game" "${game}" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(bot_combat_ai_units PUBLIC NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(bot_combat_ai_units PUBLIC -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections "SHELL:-idirafter ${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(bot_combat_ai_units PUBLIC motech_core motech_pack rw_modes)
if(RAGE_SANITIZERS)
    target_compile_options(bot_combat_ai_units PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(bot_combat_ai_units PUBLIC -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(bot_combat_ai_units PUBLIC -Wl,-dead_strip)
else()
    # lld drops an unreached section together with what it refers to, so only the edges a test reaches need a stub.
    target_link_options(bot_combat_ai_units PUBLIC -fuse-ld=lld -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(bot_combat_ai_units PUBLIC m)
endif()

foreach(name weapons aim_fire maneuvers determinism)
    add_executable(test_bot_ai_${name} test_${name}.c)
    target_link_libraries(test_bot_ai_${name} PRIVATE bot_combat_ai_units)
    add_test(NAME bot_ai_${name} COMMAND test_bot_ai_${name})
    set_tests_properties(bot_ai_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
