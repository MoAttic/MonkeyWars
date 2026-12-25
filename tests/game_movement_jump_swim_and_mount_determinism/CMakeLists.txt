# SPDX-License-Identifier: GPL-3.0-or-later
# Player locomotion over the real game library and its real tuning tables: ground, air, water, climbing, riding,
# recovery and a determinism matrix. The collision world, the audio and the spawn placement are wrapped at link time, and
# only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(seams InstHdr_GetActorMotionState InstHdr_FindActorModelEntry InstHdr_GetShadowGroundHeight
    InstHdr_GetEnabledItemValue InstHdr_GetActorTargetOffset InstHdr_GetActorTargetHeight G_SoundAt
    Unicol_MoveActorWithCollision Player_PlacePlayerAtSpawnPoint Player_ReleaseObjectHandles Gsky_ResetHeadBob
    Actor_RequestActorState Cinema_IsSequenceActive Graphu64_RandomFloat)

add_library(locomotion_rig STATIC locomotion_rig.c)
set(units locomotion_rig)
foreach(name ground_air water_climb mounted_recovery determinism)
    add_executable(test_locomotion_${name} test_${name}.c)
    target_link_libraries(test_locomotion_${name} PRIVATE locomotion_rig rw_engine)
    foreach(seam IN LISTS seams)
        target_link_options(test_locomotion_${name} PRIVATE "LINKER:--wrap=${seam}")
    endforeach()
    list(APPEND units test_locomotion_${name})
    add_test(NAME locomotion_${name} COMMAND test_locomotion_${name})
    set_tests_properties(locomotion_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

foreach(unit IN LISTS units)
    rw_warnings(${unit})
    target_include_directories(${unit} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${unit} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own units.
    target_compile_options(${unit} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
endforeach()
target_link_libraries(locomotion_rig PRIVATE rw_engine)

# The rig and its four programs are one target to build.
add_custom_target(locomotion_tests DEPENDS test_locomotion_ground_air test_locomotion_water_climb
    test_locomotion_mounted_recovery test_locomotion_determinism)
