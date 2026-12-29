# SPDX-License-Identifier: GPL-3.0-or-later
# Spawn selection, warps, placed props and round reset of the real game library. The linker wraps the calls that leave
# these units (collision, cache, level loading, actor state), so the tests record them and need no level pack.
set(target test_level_objects_and_spawn)
add_executable(${target} main.c support.c test_spawn.c test_warp.c test_objects.c test_determinism.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
set(wraps
    Actor_RequestActorState CCollision_SweepPoint Cache_RequestResource Cache_UnlockResource ContPad_InitControllerInput
    Control_SetProfileMode Events_DeliverContactEffect G_SoundFlat Gobjinst_GetActorHeight
    InstHdr_GetActorBaseOffset Nav_ResetPlayerState
    Player_InitActorHudState Player_ReleaseObjectHandles Player_ResetPlayerWeapons Player_SetPlayerState
    Playerai_GetObjectOwnerHeight Playerai_InitializePlayerHealth Portal_FindNearestPointIndex
    Scene_FindFloorPolygon Scene_GetActorDefinition Scene_GetModelSectionTwoRecord Scene_LoadLevelResources
    Track_RequestCameraRefresh Track_RequestTrackByKey)
foreach(symbol IN LISTS wraps)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${symbol}")
endforeach()
target_link_libraries(${target} PRIVATE rw_engine)
add_test(NAME game_engine_level_objects_and_spawn_determinism COMMAND ${target})
set_tests_properties(game_engine_level_objects_and_spawn_determinism PROPERTIES LABELS unit TIMEOUT 10)
