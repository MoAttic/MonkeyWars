# SPDX-License-Identifier: GPL-3.0-or-later
# The trigger of every weapon, and the shots of the Shotgun and the Mag 60, at host rates from 30 to 1000 Hz. Runs the real
# game library over a faked model pack.
add_executable(test_weapon_trigger test_weapon_trigger.c)
rw_warnings(test_weapon_trigger)
target_include_directories(test_weapon_trigger PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_weapon_trigger PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_weapon_trigger PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_weapon_trigger PRIVATE rw_engine)
# The test serves the clips of the weapon model and counts the shots their events fire and the bullets they spawn.
foreach(call Cache_RequestResource Cache_UnlockResource Cache_IsResourceRetained LocatePackSection GetPackSection
        Polytrak2_GetResidentResource Polytrak2_SampleVectorTrack Events_DeliverContactEffect
        Playerai_UpdateHeldWeaponModel Particle_SpawnEffectGroup)
    target_link_options(test_weapon_trigger PRIVATE "LINKER:--wrap=${call}")
endforeach()
foreach(behaviour commit every_weapon tap rapid mash held recovery refused alternate)
    add_test(NAME weapon_trigger_${behaviour} COMMAND test_weapon_trigger ${behaviour})
    set_tests_properties(weapon_trigger_${behaviour} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
