# SPDX-License-Identifier: GPL-3.0-or-later
# Slow motion, haste and stun over the real game library: each reaches one player and never the step of the world. What
# surrounds a player is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(target test_player_time_scale)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
foreach(seam Cinema_IsSequenceInWindow Portal_UpdateActorCurrentNode InstHdr_GetActorMotionState
        InstHdr_FindActorModelEntry Scene_UpdateMovementTriggers G_LevelThingsKill G_EffectMix
        Player_UpdatePlayerEffectLights Playerai_UpdateModelBlend TeamSelect_UpdateDraftPanel
        ItemMenu_UpdateToggleMenu ContPad_PlaceController Scene_ChangeInstanceModel
        Gobjinst_UpdateActorGroundRotation Playerai_UpdateHeldWeaponModel Actor_RequestActorState
        use_hd_weapon_models use_hd_actor_weapon_models Gobjinst_UpdateActorRootDisplacement
        Playerai_MoveAttachedSounds Weaponai_TryRequestFiringState)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME player_time_scale COMMAND ${target})
set_tests_properties(player_time_scale PROPERTIES LABELS unit TIMEOUT 10)
