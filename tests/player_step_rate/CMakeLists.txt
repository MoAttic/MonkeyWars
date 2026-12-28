# SPDX-License-Identifier: GPL-3.0-or-later
# Player and weapon steps over the real game library: two seconds at the step of thirty frames a second and at half of it
# give the same play. What surrounds a player is wrapped at link time, and only GNU compatible ELF linkers can wrap a
# symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(target test_player_step_rate)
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
        Cteamselect_UpdateTeamWheel ItemMenu_UpdateToggleMenu ContPad_PlaceController Scene_ChangeInstanceModel
        Gobjinst_UpdateActorGroundRotation use_hd_weapon_models use_hd_actor_weapon_models
        Weaponai_TryRequestFiringState Actor_RequestActorState Player_UpdateViewAngles
        Player_UpdateGroundThrustAndBoost Player_ApplyPlayerDamage)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME player_step_rate COMMAND ${target})
set_tests_properties(player_step_rate PROPERTIES LABELS unit TIMEOUT 10)
