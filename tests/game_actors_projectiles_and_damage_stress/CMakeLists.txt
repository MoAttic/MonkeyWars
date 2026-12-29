# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile damage, ammunition, health, turning and effect inputs for the actor, weapon and effect units.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
# The damage and impact units run alone, with the engine calls recorded. The rest runs the real game library.
set(damage_units "${game}/AI/PLAYER/PLAYER_DEATH.c" "${game}/FRONTEND/STAGE/BOSS_STATE.c"
    "${game}/AI/BARREL/BARREL_GETIMPACTSLOT.c")
set_source_files_properties(${damage_units} "${game}/DATA/NATIVE/game_values.c" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_stress_player_damage test_stress_player_damage.c ${damage_units} "${game}/DATA/NATIVE/game_values.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c" "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c")
target_include_directories(test_stress_player_damage PRIVATE
    "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
add_executable(test_stress_actor_effects test_stress_actor_effects.c)
foreach(name player_damage actor_effects)
    set(target "test_stress_${name}")
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer
            -fno-sanitize-recover=undefined)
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
    add_test(NAME stress_${name} COMMAND ${target})
    set_tests_properties(stress_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_link_libraries(test_stress_actor_effects PRIVATE rw_engine)
target_link_libraries(test_stress_player_damage PRIVATE rw_modes)
# PLAYER_DEATH.c also holds the death report. The test's object is linked first, so its recorder is the one kept.
if(NOT APPLE)
    target_link_options(test_stress_player_damage PRIVATE -Wl,--allow-multiple-definition)
endif()
