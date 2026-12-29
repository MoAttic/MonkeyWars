# SPDX-License-Identifier: GPL-3.0-or-later
# Repeated runs of the effect, particle, pool, instance, pickup and overlay game units give bit identical digests.
if(NOT TARGET rw_engine)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(respawn_unit "${game}/OVLGAME/PLAYER/PLAYER_RESETPLAYERFORROUND.c")
set_source_files_properties(${respawn_unit} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

foreach(name fx_world particles pools_instances pickups_overlay round_reset)
    set(target test_determinism_${name})
    add_executable(${target} test_${name}.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME determinism_${name} COMMAND ${target})
    set_tests_properties(determinism_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

# All but the round reset run the real game library.
foreach(name fx_world particles pools_instances pickups_overlay)
    target_link_libraries(test_determinism_${name} PRIVATE rw_engine)
endforeach()
# The pickup test chooses the random draw and hears the cues, so its own calls win over the game's.
target_link_options(test_determinism_pickups_overlay PRIVATE -Wl,--allow-multiple-definition)

# The round reset runs one real unit and records the calls it makes. The unit's other functions go with their sections.
target_sources(test_determinism_round_reset PRIVATE ${respawn_unit} "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c")
target_compile_options(test_determinism_round_reset PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
if(RAGE_SANITIZERS)
    target_compile_options(test_determinism_round_reset PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_determinism_round_reset PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_determinism_round_reset PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_determinism_round_reset PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_determinism_round_reset PRIVATE rw_modes)
if(UNIX)
    target_link_libraries(test_determinism_round_reset PRIVATE m)
endif()
