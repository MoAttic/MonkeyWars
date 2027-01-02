# SPDX-License-Identifier: GPL-3.0-or-later
# The pools of the one world record and what reads them: the scene actors, the particle draw list and the last effect.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(spawn_choice_unit "${game}/AI/DEVICES/SPAWNAI/SPAWNAI.c")
set(object_flares_unit "${game}/CAMERA/GSKY/SKY_DRAWLENSFLARE.c")
set(attached_effect_unit "${game}/ENGINE/EVENTS/EVENTS_SPAWNATTACHEDEFFECT.c")
set(thrown_turret_unit "${game}/ENGINE/EVENTS/EVENTS_SPAWNATTACHEDEFFECT.c" "${game}/ENGINE/ANIMPOOL/ANIMPOOL.c"
    "${game}/ENGINE/EVENTS/EVENTS_INCREMENTNEARBYPLAYERCOUNTER.c"
    "${game}/ENGINE/ANIMPOOL/ANIMPOOL_SPAWNDESCRIBEDSCENEEFFECT.c" "${game}/OVLGAME/OVLGAME/OVLGAME.c"
    "${game}/ENGINE/ANIMPOOL/ANIMPOOL_SPAWNSCENEEFFECT.c"
    "${game}/ENGINE/ANIM/ANIM_CLIP_CACHE.c" "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c" "${game}/AI/ENEMIES/TURRETAI/TURRET_SETUP_DEATH.c"
    "${game}/AI/ENEMIES/TURRETAI/AI_DYNTURRETCANSEEPLAYER.c" "${PROJECT_SOURCE_DIR}/code/assets/anim_clip.c")
set(moving_spawn_unit "${game}/AI/DEVICES/MOVINGAI/MOVINGAI.c")
set(nearest_actor_unit "${game}/ENGINE/SCENE/SCENE_REGISTERACTORINSCENELISTS.c")
set(item_menu_unit "${game}/ITEMMENU/ITEMMENU.c")
set(placed_objects_unit "${game}/OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c" "${game}/ENGINE/CACHE/LIST/LIST.c")
set(scene_geometry_unit "${game}/OVLGAME/SCENE/SCENE_UNPACKVISIBILITYGEOMETRY.c")
set(player_respawn_unit "${game}/OVLGAME/PLAYER/PLAYER_RESETPLAYERFORROUND.c")
set_source_files_properties(${spawn_choice_unit} ${object_flares_unit} ${attached_effect_unit} ${moving_spawn_unit}
    ${thrown_turret_unit}
    ${nearest_actor_unit} ${item_menu_unit} ${placed_objects_unit} ${scene_geometry_unit}
    ${player_respawn_unit} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
foreach(name scene_actor_pool linked_effect spawn_choice object_flares attached_effect thrown_turret moving_spawn nearest_actor
        item_menu placed_objects scene_geometry player_respawn)
    add_executable(test_${name} test_${name}.c ${${name}_unit})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME world_pools_${name} COMMAND test_${name})
    set_tests_properties(world_pools_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The first two run the real game library over the real world record.
target_link_libraries(test_scene_actor_pool PRIVATE rw_engine)
target_link_libraries(test_linked_effect PRIVATE rw_engine)
# The lists of a large scene, over the real game library. The pack around them and the heap are wrapped at link time, and only
# GNU compatible ELF linkers can wrap a symbol.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(test_world_lists test_world_lists.c)
    rw_warnings(test_world_lists)
    target_include_directories(test_world_lists PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_world_lists PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(test_world_lists PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_world_lists PRIVATE rw_engine m)
    foreach(seam malloc calloc realloc free GetPackSection LocatePackSection Cache_RequestResource Cache_UnlockResource
            Gobjinst_RotatePoseMatrixBuffers InstHdr_CanActorReceiveInteraction InstHdr_HasEnabledMotionHooks)
        target_link_options(test_world_lists PRIVATE "LINKER:--wrap=${seam}")
    endforeach()
    add_test(NAME world_pools_world_lists COMMAND test_world_lists)
    set_tests_properties(world_pools_world_lists PROPERTIES LABELS unit TIMEOUT 10)
endif()
# The authored frame unit reads the frame loop header, which names engine and renderer types.
target_link_libraries(test_item_menu PRIVATE motech_core motech_render)
# These two units read the level sections, whose headers come with the pack library.
target_link_libraries(test_placed_objects PRIVATE motech_pack)
target_link_libraries(test_scene_geometry PRIVATE motech_pack)
# The units that spawn a pickup ask for its look.
foreach(name spawn_choice moving_spawn)
    target_sources(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c")
    target_link_libraries(test_${name} PRIVATE motech_pack rw_modes)
endforeach()
target_link_libraries(test_player_respawn PRIVATE rw_modes)
# The others run one real unit and record the calls it makes. The unit's other functions are dropped with their sections.
foreach(name spawn_choice object_flares attached_effect thrown_turret moving_spawn nearest_actor item_menu placed_objects
        scene_geometry player_respawn)
    target_compile_options(test_${name} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
    if(RAGE_SANITIZERS)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(test_${name} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(test_${name} PRIVATE -Wl,--gc-sections)
    endif()
    if(UNIX)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
endforeach()
