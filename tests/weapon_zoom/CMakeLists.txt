# SPDX-License-Identifier: GPL-3.0-or-later
# The sights of the weapons over the real game library, from the mode button to the lens: the lens of every shape of
# picture and every field of view, the pace at every tick rate, the turn of a mouse and a stick, and the ways a sight comes
# down. What surrounds a player is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

set(target test_weapon_zoom)
add_executable(${target} ${target}.c)
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
    "${PROJECT_SOURCE_DIR}/tests/game_camera_split_aim_and_fov_determinism")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
# The stand ins of camera_view.h for the aim sweep and the window win over the copies in the game.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
foreach(seam Portal_UpdateActorCurrentNode InstHdr_GetActorMotionState InstHdr_FindActorModelEntry
        Scene_UpdateMovementTriggers G_LevelThingsKill G_EffectMix G_SoundAt Player_UpdatePlayerEffectLights
        Playerai_UpdateModelBlend Playerai_UpdateHeldWeaponModel TeamSelect_UpdateDraftPanel
        ItemMenu_UpdateToggleMenu ContPad_PlaceController Scene_ChangeInstanceModel
        Gobjinst_UpdateActorGroundRotation Gobjinst_UpdateActorRootDisplacement Gobjinst_RequestAnimationKind
        Gobjinst_ChooseAnimationVariant Actor_ApplySupportingPlatformMotion Unicol_MoveActorWithCollision
        use_hd_weapon_models use_hd_actor_weapon_models OnScreen_DrawSpriteResource)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
foreach(part lens wide_choice stage pace death switch look late crosshair)
    add_test(NAME weapon_zoom_${part} COMMAND ${target} ${part})
    set_tests_properties(weapon_zoom_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
