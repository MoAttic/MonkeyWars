# SPDX-License-Identifier: GPL-3.0-or-later
# No weapon timer of one life holds back the fire of the next. Runs the real game library, with the calls that leave the
# units under test wrapped, so it needs no level pack and no weapon pack.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_respawn_fire test_respawn_fire.c)
rw_warnings(test_respawn_fire)
target_include_directories(test_respawn_fire PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/game/src"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_respawn_fire PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_respawn_fire PRIVATE -w -Werror=incompatible-pointer-types
    -Werror=implicit-function-declaration -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
foreach(call Player_ReleaseObjectHandles Control_SetProfileMode Playerai_InitializePlayerHealth Scene_FindPlacedObjectsByKey
        Scene_SetSelection Portal_FindNearestPointIndex Actor_RequestActorState Arms_Of Arms_HandCue Arms_Fire Fighter_Fired
        G_SoundStop Player_SetPlayerState)
    target_link_options(test_respawn_fire PRIVATE "LINKER:--wrap=${call}")
endforeach()
target_link_libraries(test_respawn_fire PRIVATE rw_engine)
foreach(case bore flare mod_reload mod_pause)
    add_test(NAME respawn_fire_${case} COMMAND test_respawn_fire ${case})
    set_tests_properties(respawn_fire_${case} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
