# SPDX-License-Identifier: GPL-3.0-or-later
# The eye of a walking player from picture to picture at 60, 59.94, 120 and 144 Hz and on a variable display, over the real
# frame loop, engine, walking state, look and arena collision. The display, the clock and the mouse are wrapped at link
# time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET rw_engine)
    return()
endif()

# The player is the one of the locomotion tests. Its move and its contact with the ground stay real here.
set(rig "${PROJECT_SOURCE_DIR}/tests/game_movement_jump_swim_and_mount_determinism")
add_executable(test_motion_smoothness test_motion_smoothness.c "${rig}/locomotion_rig.c")
rw_warnings(test_motion_smoothness)
target_include_directories(test_motion_smoothness PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests" "${rig}")
target_compile_definitions(test_motion_smoothness PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_motion_smoothness PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_motion_smoothness PRIVATE rw_engine)
foreach(seam InstHdr_FindActorModelEntry InstHdr_GetShadowGroundHeight InstHdr_GetEnabledItemValue
        InstHdr_GetActorTargetOffset InstHdr_GetActorTargetHeight G_SoundAt Player_PlacePlayerAtSpawnPoint
        Player_ReleaseObjectHandles Gsky_ResetHeadBob Actor_RequestActorState Cinema_IsSequenceActive Graphu64_RandomFloat
        Sys_Nanoseconds Sys_SleepUntil Sys_Init Sys_Shutdown Sys_GetDisplayInfo Sys_VideoSize Sys_ApplyDisplay
        Sys_SetPresentMode Sys_VideoPaused Sys_GetTopology Sys_WakeRequested Sys_CrashSetActivity Sys_CrashSetGraphics
        Sys_CrashFrame Sys_CrashRecordStep SysLive_ReadDisplay SysLive_ReadPresentation Sys_CvarInt Sys_PollInput
        Level_InPlay Level_Mesh Scene_ResolveFloorPolygon
        Geometry_LiftSet Geometry_DrawActorModelParts Gobjinst_RequestAnimatedModelVariant Fighter_BodyOf)
    target_link_options(test_motion_smoothness PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME motion_smoothness COMMAND test_motion_smoothness)
set_tests_properties(motion_smoothness PROPERTIES LABELS unit TIMEOUT 10)
