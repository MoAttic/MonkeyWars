# SPDX-License-Identifier: GPL-3.0-or-later
# The state timer of a device, the track start of a turret, and the edges of the device timers. The real units run over
# recorded calls. The functions a test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src/AI")
set(timer_units "${game}/DEVICES/ACTIONAI/ACTION_UPDATEBREAKABLEPROXIMITY.c"
    "${game}/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c" "${game}/ENEMIES/TURRETAI/TURRET_MOVE.c")
set(device_units "${game}/DEVICES/PLAYERMATRIX/PLAYERMATRIX.c" "${game}/DEVICES/MOVINGAI/MOVINGAI.c"
    "${game}/DEVICES/DAMAGEAI/DAMAGEAI.c" "${game}/ENEMIES/TURRETAI/TURRET_MOVE.c")
set_source_files_properties(${timer_units} ${device_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_behavior_timers test_behavior_timers.c ${timer_units})
add_executable(test_behavior_devices test_behavior_devices.c "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c"
    ${device_units})
foreach(target test_behavior_timers test_behavior_devices)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    # The scene headers name the pack types of the engine.
    target_link_libraries(${target} PRIVATE motech_pack rw_modes)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
endforeach()
add_test(NAME behavior_timers COMMAND test_behavior_timers)
add_test(NAME behavior_timers_devices COMMAND test_behavior_devices)
set_tests_properties(behavior_timers behavior_timers_devices PROPERTIES LABELS unit TIMEOUT 10)
