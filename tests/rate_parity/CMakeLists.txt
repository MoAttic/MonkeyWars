# SPDX-License-Identifier: GPL-3.0-or-later
# The game plays at the same speed at 30, 60, 120 and 240 steps a second. Two programs: rate_parity runs the player, the
# pads and the menu motion of the real game library, and rate_parity_flow runs the real Game_Tick with its mode switch,
# fades and still captures over stand ins.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET rw_engine)
    return()
endif()

# The player stands on the rig of the locomotion tests, whose seams are wrapped at link time.
set(rig "${PROJECT_SOURCE_DIR}/tests/game_movement_jump_swim_and_mount_determinism")
add_executable(test_rate_parity test_rate_parity.c "${rig}/locomotion_rig.c")
rw_warnings(test_rate_parity)
target_include_directories(test_rate_parity PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests" "${rig}")
target_compile_definitions(test_rate_parity PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_rate_parity PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_rate_parity PRIVATE rw_engine)
foreach(seam InstHdr_GetActorMotionState InstHdr_FindActorModelEntry InstHdr_GetShadowGroundHeight
        InstHdr_GetEnabledItemValue InstHdr_GetActorTargetOffset InstHdr_GetActorTargetHeight G_SoundAt
        Unicol_MoveActorWithCollision Player_PlacePlayerAtSpawnPoint Player_ReleaseObjectHandles Gsky_ResetHeadBob
        Actor_RequestActorState Cinema_IsSequenceActive Graphu64_RandomFloat)
    target_link_options(test_rate_parity PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME rate_parity COMMAND test_rate_parity)
set_tests_properties(rate_parity PROPERTIES LABELS unit TIMEOUT 10)

# The quiet stand ins are those of the game flow tests. The linker drops what no check reaches, and the calls the test
# watches are wrapped away from the stand ins.
set(flow "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW")
set(units "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW.c" "${flow}/AUTHORED_FRAME.c" "${flow}/BOOT_SEQUENCE.c"
    "${flow}/BUILDANDSUBMITSESSIONFRAME.c" "${flow}/CONFIGUREVIDEOANDENTERMODEUS.c"
    "${flow}/DRAWSESSIONWITHATTRACTTIMEOUT.c" "${flow}/UPDATEFADETRANSITION.c" "${flow}/UPDATEFRAMETIMING.c"
    "${flow}/UPDATEGAMEMODE.c" "${flow}/ADVANCEDISPLAYFRAME.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/CONTROL/CONTROL_CYCLEACTORSNAPSHOTMODE.c"
    "${PROJECT_SOURCE_DIR}/tests/game_pause_title_and_demo_flow_determinism/flow_stubs.c")
add_executable(test_rate_parity_flow test_rate_parity_flow.c ${units})
target_include_directories(test_rate_parity_flow PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_rate_parity_flow PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_rate_parity_flow PRIVATE -w -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_rate_parity_flow PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_rate_parity_flow PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_rate_parity_flow PRIVATE -Wl,--gc-sections "LINKER:--wrap=Capture_FrameBuilt"
    "LINKER:--wrap=Cinema_IsSequenceActive")
target_link_libraries(test_rate_parity_flow PRIVATE motech_core motech_render m)
add_test(NAME rate_parity_flow COMMAND test_rate_parity_flow)
set_tests_properties(rate_parity_flow PROPERTIES LABELS unit TIMEOUT 10)
# A build of the first target gives both programs.
add_dependencies(test_rate_parity test_rate_parity_flow)
