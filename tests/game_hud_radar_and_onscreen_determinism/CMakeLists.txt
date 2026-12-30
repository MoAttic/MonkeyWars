# SPDX-License-Identifier: GPL-3.0-or-later
# The match HUD, the onscreen tile grids, the kill ticker, the aim target markers and the split screen placement, run
# from the game units themselves. Only the renderer, the resource cache and the option reads are replaced, by --wrap, so
# every HUD draw is recorded in target pixels and hashed.
set(wrapped
    malloc
    Sys_SetRenderSize Sys_RenderTargetSize Sys_Engine Sys_CvarInt motech_engine_cvars
    R_FrameBegin R_FrameEnd R_FramePacketFree R_RegisterTexture
    R_HudBegin R_HudEnd R_HudDepthClear R_HudFill R_HudImage R_HudPicture R_HudPicturePlay R_HudTextXY
    R_FontLanguageSet R_FontLookup R_FontRemember R_FontRememberCell
    Scene_StartWorldEffect Cache_UnlockResource Camera_PlayerOf
    Cinema_IsSequenceActive Cinema_IsSequenceInWindow IsModeThirteen Frontend_GetScreenMode G_FrontendActive
    Playerai_GetSelectedAmmoIcon Particle_CountOwnerListOneEffects
    TeamSelect_DrawWeaponWheelSprites TeamSelect_DrawTeamWheelSprites ItemMenu_DrawEntries)
list(TRANSFORM wrapped PREPEND "-Wl,--wrap=")

add_executable(test_game_hud_determinism test_hud_determinism.c hud_record.c)
rw_warnings(test_game_hud_determinism)
target_include_directories(test_game_hud_determinism PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_hud_determinism PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units, so they are read as system headers.
target_compile_options(test_game_hud_determinism PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_hud_determinism PRIVATE rw_engine m)
target_link_options(test_game_hud_determinism PRIVATE ${wrapped})

foreach(section grids markers killfeed counters split portrait dividers matrix)
    add_test(NAME game_hud_determinism_${section} COMMAND test_game_hud_determinism ${section})
    set_tests_properties(game_hud_determinism_${section} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
