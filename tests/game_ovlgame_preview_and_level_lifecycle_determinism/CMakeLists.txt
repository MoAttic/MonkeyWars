# SPDX-License-Identifier: GPL-3.0-or-later
# Menu previews, level load and teardown and the world's pools over the real game units, digested over poisoned runs at
# odd resolutions and tick rates. The engine under the units is faked in the seams.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(preview_lifecycle_units
    "${game}/FRONTEND/PREVIEW/FRONTEND_DRAWMODELPREVIEW.c"
    "${game}/FRONTEND/PREVIEW/PREVIEW.c"
    "${game}/FRONTEND/PREVIEW/PREVIEW_STAGE.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_bay.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_shape.c")
set(level_lifecycle_units
    "${game}/AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.c"
    "${game}/NET/PLAYER_COMMAND.c"
    "${game}/CAMERA/GSKY/GSKY_GETFLOORSURFACESHAKE.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/ENGINE/DEFS/DEFS.c"
    "${game}/MENU/ITEMS/POOLS/POOLS.c"
    "${game}/OVLGAME/CONTROLLER/CONTROLLER.c"
    "${game}/OVLGAME/MATCH/MATCH.c"
    "${game}/OVLGAME/PLAYER/OVLGAME_INITIALIZEPLAYERPOOL.c"
    "${game}/OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c")
set(world_pools_units
    "${game}/ENGINE/ANIMPOOL/ANIMPOOL_SPAWNDESCRIBEDSCENEEFFECT.c"
    "${game}/ENGINE/ANIMPOOL/ANIMPOOL_SPAWNSCENEEFFECT.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/ENGINE/DEFS/DEFS.c"
    "${game}/ENGINE/LISTS/LISTS.c"
    "${game}/OVLGAME/DIRECTION/DIRECTION.c"
    "${game}/OVLGAME/DYNLIGHT/DYNLIGHT.c"
    "${game}/OVLGAME/EFFECT/EFFECT.c"
    "${game}/OVLGAME/HUD/HUD.c"
    "${game}/OVLGAME/MATCH/MATCH.c"
    "${game}/OVLGAME/OVLGAME/OVLGAME.c"
    "${game}/OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c"
    "${game}/OVLGAME/SCENE/SCENE_UPDATEPENDINGOBJECTS.c")
set(preview_lifecycle_seam preview_seam.c)
set(level_lifecycle_seam level_seam.c)
set(world_pools_seam)
set_source_files_properties(${preview_lifecycle_units} ${level_lifecycle_units} ${world_pools_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
foreach(name preview_lifecycle level_lifecycle world_pools)
    set(target test_ovlgame_determinism_${name})
    add_executable(${target} test_${name}.c ${${name}_seam} ${${name}_units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # Only the functions a test reaches are linked: the rest of the game units is dropped with the sections.
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        -Werror=incompatible-pointer-types -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    # For their headers: the engine calls these units make are faked in the seams.
    target_link_libraries(${target} PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport motech_interp rw_modes)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ovlgame_determinism_${name} COMMAND ${target})
    set_tests_properties(ovlgame_determinism_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
