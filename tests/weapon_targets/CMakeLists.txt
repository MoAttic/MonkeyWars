# SPDX-License-Identifier: GPL-3.0-or-later
# What a weapon aims at, how far its projectile reaches, what size it and a scene effect have, how its effect ends and
# the edges of the player code behind it.
foreach(name aim_candidates particle_reach particle_extent effect_extent particle_finish player_bounds
        departure_flash)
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
# These run the real game library over the real world record.
target_link_libraries(test_player_bounds PRIVATE rw_engine)
target_link_libraries(test_aim_candidates PRIVATE rw_engine)
target_link_libraries(test_particle_reach PRIVATE rw_engine)
# The flash test runs the real particle step and hears what it sets off, so its own calls win over the game's.
target_link_libraries(test_departure_flash PRIVATE rw_engine)
target_link_options(test_departure_flash PRIVATE -Wl,--allow-multiple-definition)
# The extent test runs the real pool setup and the real readers with the data the game ships.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(extent_units "${game}/MENU/ITEMS/BATCH/BATCH.c" "${game}/ENGINE/PARTICLE/PARTICLE_RELEASEOWNERLISTONEEFFECTS.c"
    "${game}/ENGINE/INSTANCE/INSTHDR/INSTHDR_GETACTORSHADOWRADIUS.c"
    "${game}/ENGINE/INSTANCE/GOBJINST/GAMEOBJECT_GETACTORHEIGHT.c" "${game}/AI/PLAYERAI/PLAYERAI.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c" "${game}/ENGINE/GRAPHU64/BUILDDIRECTIONMATRIX.c"
    "${game}/DATA/NATIVE/canonical_globals.c" "${game}/DATA/NATIVE/resident.c" "${game}/DATA/NATIVE/runtime.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c" "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/body_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c")
# The scene effect test runs the real pool setup and the real readers, and defines the two shared definitions itself.
set(effect_extent_units "${game}/OVLGAME/EFFECT/EFFECT.c" "${game}/ENGINE/INSTANCE/GOBJINST/GAMEOBJECT_GETACTORHEIGHT.c")
set_source_files_properties(${extent_units} ${effect_extent_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
target_sources(test_particle_extent PRIVATE ${extent_units})
target_link_libraries(test_particle_extent PRIVATE motech_core rw_modes)
target_sources(test_effect_extent PRIVATE ${effect_extent_units})
# The finish test runs one real unit and records the calls it makes.
target_sources(test_particle_finish PRIVATE "${game}/ENGINE/PARTICLE/PARTICLE_SPAWNCHILDEFFECT.c")
# The other functions of these units are dropped with their sections.
foreach(target test_particle_extent test_effect_extent test_particle_finish)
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
