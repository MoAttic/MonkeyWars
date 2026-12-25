# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the bot attack, close attack, behaviour, combat start and level device units.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageAiNavAttackAndDevicesTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game "${root}/code/game/src")
set(units
    "${game}/AI/DEVICES/ACTIONAI/ACTION_UPDATEBREAKABLEPROXIMITY.c"
    "${game}/AI/DEVICES/ACTIONHIT/ACTIONHIT.c"
    "${game}/AI/DEVICES/MOVINGAI/TRIGGERED_UPDATETRIGGEREDMOTION.c"
    "${game}/AI/NAV/ATTACK/ATTACK.c"
    "${game}/AI/NAV/BEHAVIOUR/BEHAVIOUR.c"
    "${game}/AI/NAV/CLOSEATTACK/CLOSEATTACK.c"
    "${game}/AI/NAV/COMBATINIT/COMBATINIT.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set(target test_ai_nav_attack_and_devices_fixes)
add_executable(${target} test_ai_nav_attack_and_devices_fixes.c ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the tested functions of the game units are linked: the rest of them is dropped with the sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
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
add_test(NAME ai_nav_attack_and_devices_fixes COMMAND ${target})
set_tests_properties(ai_nav_attack_and_devices_fixes PROPERTIES LABELS unit TIMEOUT 10)
