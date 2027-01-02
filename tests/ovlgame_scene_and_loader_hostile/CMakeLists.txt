# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile level data and session state against the scene loaders and the session setup of OVLGAME. Each test runs the real
# units, the real pack reader and the real lists, with the rest of the game faked. Unused functions are dropped with their
# sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(pack_reader "${game}/ENGINE/GAMEFLOW/GAMEFLOW.c")
set(lists "${game}/ENGINE/CACHE/LIST/LIST.c")
set(scene "${game}/OVLGAME/SCENE")

set(visibility_units "${scene}/SCENE_UNPACKVISIBILITYGEOMETRY.c" "${scene}/SCENE_UPDATEPENDINGOBJECTS.c"
    "${PROJECT_SOURCE_DIR}/code/game/g_world.c"
    "${pack_reader}" "${lists}")
set(collision_units "${scene}/SCENE_BUILDCOLLISIONGEOMETRY.c" "${pack_reader}")
set(relocation_units "${scene}/SCENE_RELOCATEPARTICLEEFFECTDATA.c" "${pack_reader}" "${lists}")
set(crowd_units "${game}/FIGHTER/SPAWN_CHOICE.c" "${game}/FIGHTER/SPAWN_CROWD.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c")
set(placed_actors_units "${scene}/SCENE_BUILDPLACEDACTORS.c" "${scene}/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c"
    "${game}/ENGINE/DEFS/DEFS.c" "${pack_reader}" "${lists}"
    ${crowd_units})
set(preview_units "${scene}/SCENE_BUILDPLACEDACTORS.c" "${scene}/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c"
    ${crowd_units})
set(session_modes_units "${game}/OVLGAME/CONTROLLER/CONTROLLER.c"
    "${game}/OVLGAME/DIRECTION/DIRECTION.c" "${game}/OVLGAME/DYNLIGHT/DYNLIGHT.c" "${game}/OVLGAME/EFFECT/EFFECT.c"
    "${game}/OVLGAME/OVLGAME/OVLGAME.c" "${lists}")
set(round_reset_units "${game}/OVLGAME/PLAYER/PLAYER_RESETPLAYERFORROUND.c")

set(all_units ${visibility_units} ${collision_units} ${relocation_units} ${placed_actors_units} ${preview_units}
    ${session_modes_units} ${round_reset_units})
list(REMOVE_DUPLICATES all_units)
set_source_files_properties(${all_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

foreach(name visibility collision relocation placed_actors preview session_modes round_reset)
    set(target test_ovlgame_hostile_${name})
    add_executable(${target} test_${name}.c ${${name}_units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types
        -Werror=implicit-function-declaration -UNDEBUG -fno-strict-aliasing -ffunction-sections -fdata-sections
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    # The scene headers name the pack types of the engine.
    target_link_libraries(${target} PRIVATE motech_pack rw_modes)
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
    add_test(NAME ovlgame_hostile_${name} COMMAND ${target})
    set_tests_properties(ovlgame_hostile_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_sources(test_ovlgame_hostile_preview PRIVATE preview_buffers.c)
target_sources(test_ovlgame_hostile_round_reset PRIVATE "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c")
target_sources(test_ovlgame_hostile_placed_actors PRIVATE "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c")
