# SPDX-License-Identifier: GPL-3.0-or-later
# Player death, the damage event, the round limits and the player pool. Each test runs one real game unit (and the real
# intrusive list where the unit moves players between lists) and records the calls it makes into faked collaborators.
# The unit's other functions are dropped with their sections.
if(MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()

set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(list_unit "${game}/ENGINE/CACHE/LIST/LIST.c")
set(death_units "${game}/AI/PLAYER/PLAYER_DEATH.c" "${game}/FRONTEND/STAGE/BOSS_STATE.c" "${list_unit}")
set(no_boss "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c")
set(death_seams "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c" "${no_boss}")
set(damage_units "${game}/ENGINE/EVENTS/EVENTS_APPLYDAMAGEEVENT.c")
set(damage_seams "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c" "${no_boss}")
set(limit_units "${game}/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c")
set(limit_seams "${no_boss}")
set(pool_units "${game}/OVLGAME/PLAYER/OVLGAME_INITIALIZEPLAYERPOOL.c" "${list_unit}")
set_source_files_properties(${death_units} ${damage_units} ${limit_units} ${pool_units}
    PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

foreach(name death damage limit pool)
    set(target test_game_player_${name})
    add_executable(${target} test_${name}.c ${${name}_units} ${${name}_seams})
    set_target_properties(${target} PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
        "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -fno-strict-aliasing -ffunction-sections -fdata-sections
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(${target} PRIVATE rw_modes)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME game_player_${name} COMMAND ${target})
    set_tests_properties(game_player_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
