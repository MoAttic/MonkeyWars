# SPDX-License-Identifier: GPL-3.0-or-later
# Weapons, ammunition, damage and pickups of the real game library give the same digest from poisoned fresh runs.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(area weapon_selection weapon_fire_damage pickup_items hud_weapon_view)
    set(target test_det_${area})
    add_executable(${target} test_${area}.c fixture.c stubs.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_libraries(${target} PRIVATE rw_engine)
    # The test records sounds, state requests and draws itself, so its own calls win over the game's.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME game_weapons_items_and_pickups_determinism_${area} COMMAND ${target})
    set_tests_properties(game_weapons_items_and_pickups_determinism_${area} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
