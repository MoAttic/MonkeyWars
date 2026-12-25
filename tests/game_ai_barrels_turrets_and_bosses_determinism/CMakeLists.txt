# SPDX-License-Identifier: GPL-3.0-or-later
# The state machines of the devices that blow up, the turrets and the other non bot actors. The real units, state tables and
# state requests run over poisoned fresh runs. What they call outside the AI is recorded, and the functions no case reaches
# are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(ai_units
    "${game}/AI/BARREL/BARREL_APPLYCLAMPEDTURN.c" "${game}/AI/BARREL/BARREL_GETIMPACTSLOT.c"
    "${game}/AI/BARREL/BARREL_GETSIGNEDANGLETOPOINT.c" "${game}/AI/BARREL/BARREL_SPAWNFLAGGEDEFFECTS.c"
    "${game}/AI/BARREL/BARREL_UPDATETRACKGOALS.c" "${game}/AI/BARREL/CBARREL_SELECTWEIGHTEDANIMATION.c"
    "${game}/AI/BARREL/CBARREL_TURNTOWARDCLEARAIM.c" "${game}/AI/DEVICES/ACTIONAI/ACTION_UPDATEBREAKABLEPROXIMITY.c"
    "${game}/AI/DEVICES/ACTIONHIT/ACTIONHIT.c" "${game}/AI/DEVICES/DAMAGEAI/DAMAGEAI.c"
    "${game}/AI/DEVICES/DEVICECALLBACK/DEVICECALLBACK.c" "${game}/AI/ENEMIES/TURRETAI/AI_DYNTURRETCANSEEPLAYER.c"
    "${game}/AI/ENEMIES/TURRETAI/TURRETAI.c" "${game}/AI/ENEMIES/TURRETAI/TURRET_MOVE.c"
    "${game}/AI/ENEMIES/TURRETAI/TURRET_SETUP_DEATH.c" "${game}/AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c")
set(engine_units
    "${game}/AI/NAV/ACTOR/ACTOR_UPDATEACTORSTATEANIMATION.c" "${game}/ENGINE/LISTS/LISTS.c"
    "${game}/ENGINE/GRAPHU64/BUILDDIRECTIONMATRIX.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.c" "${game}/ENGINE/GRAPHU64/G_VECTORNORMALIZEUNITSCALE.c"
    "${game}/ENGINE/UNICOL/COLLIDE/COLLISION_PROFILES.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c")
set(data_units
    "${game}/AI/BARREL/G_BARRELFLAGGEDEFFECTRANDOMRANGES.c" "${game}/DATA/COMMON/COMMON/G_ARCCOSENDPOINT.c"
    "${game}/DATA/NATIVE/canonical_globals.c" "${game}/DATA/NATIVE/constants.c" "${game}/DATA/NATIVE/effects.c"
    "${game}/DATA/NATIVE/frontend_values.c" "${game}/DATA/NATIVE/game_tables.c" "${game}/DATA/NATIVE/game_values.c"
    "${game}/DATA/NATIVE/menu_values.c" "${game}/DATA/NATIVE/resident.c" "${game}/DATA/NATIVE/runtime.c"
    "${game}/DATA/NATIVE/state.c"
    "${game}/ENGINE/UNICOL/POLYCOL/POLYCOL/XPLUS_NEXTRANDOMINTEGER_DATA.c")
set_source_files_properties(${ai_units} ${engine_units} ${data_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
# The sanitizer registers every global of an instrumented unit, which keeps the unused state tables and all they name. The
# data units are plain data, so they are built without it and their unused tables are dropped.
if(RAGE_SANITIZERS)
    set_property(SOURCE ${data_units} APPEND PROPERTY COMPILE_OPTIONS -fno-sanitize=address)
endif()
foreach(name hazard_devices turrets special_ai)
    set(target test_ai_determinism_${name})
    add_executable(${target} test_${name}.c harness.c ${ai_units} ${engine_units} ${data_units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own units.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE motech_pack motech_core)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined -no-pie)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ai_determinism_${name} COMMAND ${target})
    set_tests_properties(ai_determinism_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
