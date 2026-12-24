# SPDX-License-Identifier: GPL-3.0-or-later
# The state timer of a device and the track start of a turret. The real units run over recorded calls. The functions the
# test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src/AI")
set(units "${game}/DEVICES/ACTIONAI/ACTION_UPDATEBREAKABLEPROXIMITY.c" "${game}/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c"
    "${game}/ENEMIES/TURRETAI/TURRET_MOVE.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_behavior_timers test_behavior_timers.c ${units})
target_include_directories(test_behavior_timers PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_behavior_timers PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_behavior_timers PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_behavior_timers PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_behavior_timers PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_behavior_timers PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_behavior_timers PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_behavior_timers PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_behavior_timers PRIVATE m)
endif()
add_test(NAME behavior_timers COMMAND test_behavior_timers)
set_tests_properties(behavior_timers PROPERTIES LABELS unit TIMEOUT 10)
