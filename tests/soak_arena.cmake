# SPDX-License-Identifier: GPL-3.0-or-later
# rage_soak_arena(<target>): links a test of whole matches against the real game library with the arena of soak_arena.c around the
# players. The seams are GNU linker wraps, so the caller asks for a GNU compatible ELF linker first. The symbols after REAL stay the
# game's own.
function(rage_soak_arena target)
    cmake_parse_arguments(PARSE_ARGV 1 arena "" "" "REAL")
    rw_warnings(${target})
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests/soak_arena.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own units.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine motech_core)
    set(seams Portal_UpdateActorCurrentNode Nav_UpdateComputerPlayerStatus
            Scene_FindFloorPolygon Scene_FindPlacedObjectsByKey Scene_UpdateMovementTriggers Scene_SampleWorldLighting
            G_LevelThingsKill G_SpawnCrowded G_EffectMix G_SoundAt G_SoundFlat G_SoundStop G_MusicRetaliation
            G_MusicRetaliationEnd G_MusicRoundEnd
            Player_UpdatePlayerCamera Player_UpdatePlayerEffectLights Playerai_UpdateModelBlend
            TeamSelect_UpdateDraftPanel ItemMenu_UpdateToggleMenu ContPad_BuildControllerState ContPad_PlaceController
            Actor_RequestActorState Actor_ApplySupportingPlatformMotion Unicol_MoveActorWithCollision
            InstHdr_FindActorModelEntry InstHdr_GetActorMotionState Gobjinst_InitializeActor Gobjinst_LoadModel
            Gobjinst_DispatchActorTypeUpdate Gobjinst_RotatePoseMatrixBuffers Gobjinst_UpdateActorGroundRotation
            Gobjinst_UpdateActorRootDisplacement Gobjinst_ChooseAnimationVariant Gobjinst_RequestAnimationKind
            Gobjinst_DrawVisibleCachedActor Gobjinst_GetActorHeight Geometry_BeginModelBatch Geometry_FlushModelBatch
            Fighter_DrawFallen PackArms_DrawWorld use_hd_weapon_models use_hd_actor_weapon_models)
    if(arena_REAL)
        list(REMOVE_ITEM seams ${arena_REAL})
    endif()
    foreach(seam IN LISTS seams)
        target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
    endforeach()
endfunction()
