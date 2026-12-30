# SPDX-License-Identifier: GPL-3.0-or-later
# What a bot needs to fight: it reaches its target, keeps its fire mode, hurts what it hits and owns its explosions.
foreach(name bot_direct_hit bot_kill_credit bot_weapon_state bot_routes bot_actor_step bot_clip_end bot_climb_wall bot_shot_trail bot_child_effect bot_close_combat bot_fire_aim bot_aim_bounds
    bot_barrel_actors bot_stall bot_monkey_route bot_crowd)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# These run the real game library.
foreach(name bot_direct_hit bot_kill_credit bot_weapon_state bot_routes bot_actor_step bot_clip_end bot_climb_wall bot_shot_trail bot_aim_bounds)
    target_link_libraries(test_${name} PRIVATE rw_engine)
endforeach()
# These run one real unit and record the calls it makes. Its other functions are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set_source_files_properties("${game}/ENGINE/PARTICLE/PARTICLE_SPAWNCHILDEFFECT.c" "${game}/AI/NAV/COMBAT/COMBAT.c"
    "${game}/AI/NAV/MANEUVER/MANEUVER.c"
    "${game}/AI/PLAYERAI/PLAYERAI.c" "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${game}/AI/BARREL/BARREL_SPAWNACTOREFFECT.c"
    "${game}/AI/BARREL/BARREL_SPAWNFLAGGEDEFFECTS.c" PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
target_sources(test_bot_barrel_actors PRIVATE "${game}/AI/BARREL/BARREL_SPAWNACTOREFFECT.c"
    "${game}/AI/BARREL/BARREL_SPAWNFLAGGEDEFFECTS.c")
target_sources(test_bot_child_effect PRIVATE "${game}/ENGINE/PARTICLE/PARTICLE_SPAWNCHILDEFFECT.c")
target_sources(test_bot_close_combat PRIVATE "${game}/AI/NAV/COMBAT/COMBAT.c" "${game}/AI/NAV/MANEUVER/MANEUVER.c")
target_sources(test_bot_fire_aim PRIVATE "${game}/AI/PLAYERAI/PLAYERAI.c" "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c" "${PROJECT_SOURCE_DIR}/tests/fighter_body/body_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c")
target_link_libraries(test_bot_fire_aim PRIVATE motech_core rw_modes)
target_link_libraries(test_bot_stall PRIVATE rw_modes)
set_source_files_properties("${game}/AI/NAV/JUMPROUTE/JUMPROUTE.c" "${game}/AI/NAV/ROAM/ROAM.c" PROPERTIES
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
target_sources(test_bot_monkey_route PRIVATE "${game}/AI/NAV/JUMPROUTE/JUMPROUTE.c" "${game}/AI/NAV/ROAM/ROAM.c"
    "${PROJECT_SOURCE_DIR}/tests/no_crowd/no_crowd.c")
set(stall_units "${game}/AI/NAV/STALL/STALL.c" "${game}/AI/NAV/PLAYER/PLAYER.c"
    "${game}/AI/NAV/PLAYER/SCALED_UPDATETARGETPITCH.c" "${game}/AI/NAV/PICKUPGOAL/PICKUPGOAL.c"
    "${game}/AI/NAV/ROUTE/ROUTE.c" "${game}/AI/NAV/SEARCHNODE/SEARCHNODE.c" "${game}/AI/NAV/WHEEL/WHEEL.c"
    "${game}/AI/NAV/PORTAL/PORTAL_SEARCHPATH.c" "${game}/AI/NAV/PORTAL/PORTAL_ISNODEMOVEMENTBLOCKED.c"
    "${game}/AI/BARREL/BARREL_GETSIGNEDANGLETOPOINT.c" "${game}/DATA/NATIVE/steering.c")
set_source_files_properties(${stall_units} PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
# The test says which sides are clear, so the real probes take a name nothing calls.
set_source_files_properties("${game}/AI/NAV/WHEEL/WHEEL.c" PROPERTIES COMPILE_DEFINITIONS
    "Wheel_MeasureWheelReach=Real_Wheel_MeasureWheelReach;Wheel_MeasureWheelClearance=Real_Wheel_MeasureWheelClearance")
target_sources(test_bot_stall PRIVATE ${stall_units} "${PROJECT_SOURCE_DIR}/tests/no_crowd/no_crowd.c")
# Sixteen bots over the same units and the crowd rules. The match takes longer than a unit test may.
set(crowd_units "${game}/AI/NAV/CROWD/CROWD.c" "${game}/AI/NAV/TARGET/TARGET.c")
set_source_files_properties(${crowd_units} PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
target_sources(test_bot_crowd PRIVATE ${stall_units} ${crowd_units} "${game}/AI/NAV/ROAM/ROAM.c"
    "${game}/AI/NAV/MANEUVER/MANEUVER.c" "${PROJECT_SOURCE_DIR}/code/server/sv_bot_spread.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c")
target_link_libraries(test_bot_crowd PRIVATE rw_modes)
add_test(NAME bot_crowd_match COMMAND test_bot_crowd match)
set_tests_properties(bot_crowd_match PROPERTIES LABELS slice TIMEOUT 60)
foreach(target test_bot_stall test_bot_close_combat test_bot_crowd)
    target_include_directories(${target} PRIVATE "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
endforeach()
foreach(target test_bot_child_effect test_bot_close_combat test_bot_fire_aim test_bot_barrel_actors test_bot_stall
    test_bot_monkey_route test_bot_crowd)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
endforeach()
