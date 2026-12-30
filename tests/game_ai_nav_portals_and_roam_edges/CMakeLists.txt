# SPDX-License-Identifier: GPL-3.0-or-later
# Bot navigation edge cases over the real units: portal search and costs, ballistic aim, patrol and roam, pickups,
# state and weapon choice, targeting and strafing.
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(nav "${root}/code/game/src/AI/NAV")
set(search_units
    "${nav}/ROUTE/ROUTE.c"
    "${nav}/SEARCHNODE/SEARCHNODE.c"
    "${nav}/PORTAL/PORTAL_SEARCHPATH.c"
    "${nav}/PORTAL/PORTAL_ISNODEMOVEMENTBLOCKED.c"
    "${nav}/PICKUPTARGET/PICKUPTARGET.c"
    "${root}/tests/no_crowd/no_crowd.c")
set(portal_units
    "${nav}/ROUTECOST/ROUTECOST.c"
    "${nav}/BALLISTIC/BALLISTIC.c"
    "${nav}/PATROL/PATROL.c"
    "${nav}/ROAM/ROAM.c"
    "${nav}/ROAMGOAL/ROAMGOAL.c")
set(pickup_units
    "${nav}/MANEUVER/MANEUVER.c"
    "${nav}/PICKUPGOAL/PICKUPGOAL.c"
    "${nav}/PICKUPSELECT/PICKUPSELECT.c"
    "${nav}/PLAYERSTATE/PLAYERSTATE.c"
    "${nav}/RANDOMWEAPON/RANDOMWEAPON.c"
    "${nav}/STALL/STALL.c"
    "${nav}/STRAFE/STRAFE.c"
    "${nav}/TARGET/TARGET.c"
    "${nav}/TEAMMARKER/TEAMMARKER.c"
    "${nav}/WEAPONSELECT/WEAPONSELECT.c"
    "${root}/tests/pack_arms/no_arms.c"
    "${root}/tests/rapid_swaps/rapid_swaps.c")
set_source_files_properties(${search_units} ${portal_units} ${pickup_units} PROPERTIES COMPILE_OPTIONS "-w")

function(add_nav_edge_test name)
    set(target test_${name})
    add_executable(${target} ${target}.c ${search_units} ${ARGN})
    set_source_files_properties(${target}.c PROPERTIES COMPILE_OPTIONS "-Werror")
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
    if(TARGET motech_core)
        target_include_directories(${target} PRIVATE
            "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
    endif()
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # Only the tested functions of the game units are linked: the rest of them is dropped with the sections.
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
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
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

add_nav_edge_test(nav_portal_and_ballistic_edges ${portal_units})
add_nav_edge_test(nav_pickup_strafe_and_target_edges ${pickup_units})
