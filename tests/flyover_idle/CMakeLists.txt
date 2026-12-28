# SPDX-License-Identifier: GPL-3.0-or-later
# What players and bots do under the camera that flies over an arena, with g_flyoverRun at 0 and at 1. The body update, the
# state tables, the track record, the pack tour and the cvar table are the game's own. The scene and the collision world
# are wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET motech_core)
    return()
endif()

set(target test_flyover_idle)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine motech_core)
foreach(seam Sys_Engine motech_engine_cvars Pack_ArenaByLevel Scene_LevelsVfs LevelTour_Load LevelTour_Free
        Nav_UpdateComputerPlayerStatus Portal_UpdateActorCurrentNode InstHdr_GetActorMotionState
        InstHdr_FindActorModelEntry Scene_UpdateMovementTriggers G_LevelThingsKill G_EffectMix G_SoundAt
        Player_UpdatePlayerEffectLights Playerai_UpdateModelBlend TeamSelect_UpdateDraftPanel
        Cteamselect_UpdateTeamWheel ItemMenu_UpdateToggleMenu ContPad_PlaceController Scene_ChangeInstanceModel
        Gobjinst_UpdateActorGroundRotation Gobjinst_UpdateActorRootDisplacement Gobjinst_RequestAnimationKind
        Gobjinst_ChooseAnimationVariant Actor_ApplySupportingPlatformMotion Unicol_MoveActorWithCollision
        use_hd_weapon_models use_hd_actor_weapon_models)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME flyover_idle COMMAND ${target})
set_tests_properties(flyover_idle PROPERTIES LABELS unit TIMEOUT 10)
