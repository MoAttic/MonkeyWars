# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the computer player: weapon choice, target priority, node costs, roaming, patrol and the team wheel.
cmake_minimum_required(VERSION 3.28)

set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(nav "${game}/AI/NAV")
set(teams "${game}/AI/CTEAMSELECT")

set(nav_edges_units "${nav}/ROUTECOST/ROUTECOST.c" "${nav}/ROAM/ROAM.c" "${nav}/ROAMGOAL/ROAMGOAL.c"
    "${nav}/PATROL/PATROL.c")
set(weapon_edges_units "${nav}/WEAPONSELECT/WEAPONSELECT.c" "${nav}/RANDOMWEAPON/RANDOMWEAPON.c"
    "${game}/AI/WEAPONAI/WEAPONAI_DRAWREDMARKERQUAD.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c")
set(target_edges_units "${nav}/TARGET/TARGET.c")
set(wheel_edges_units "${teams}/CTEAMSELECT_UPDATETEAMWHEEL.c" "${teams}/CTEAMSELECT_INITTEAMCHOICES.c"
    "${teams}/CTEAMSELECT_UPDATETEAMCHOICEINPUT.c")

set_source_files_properties(${nav_edges_units} ${weapon_edges_units} ${target_edges_units} ${wheel_edges_units}
    PROPERTIES INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

foreach(name nav_edges weapon_edges target_edges wheel_edges)
    set(target test_ai_${name})
    add_executable(${target} test_${name}.c ${${name}_units})
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # Only the functions under test are linked: the rest of each game unit is dropped with its sections.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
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
    add_test(NAME ai_${name} COMMAND ${target})
    set_tests_properties(ai_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The next usable weapon search sits in a unit that draws the red marker, so it needs the pack headers.
target_link_libraries(test_ai_weapon_edges PRIVATE motech_pack)
