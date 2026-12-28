# SPDX-License-Identifier: GPL-3.0-or-later
# One test for each test_*.c of rw_fighter, over the real animation and physics plugins. cmake/test_discovery.cmake adds
# this directory and labels the tests unit.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.c")
foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME_WE)
    string(REGEX REPLACE "^test_" "" name "${name}")
    # A doll binds its joints through the same unit that reads a pack character.
    add_executable(fighter_unit_${name} "${source}" "${PROJECT_SOURCE_DIR}/code/assets/pack_doll.c")
    target_link_libraries(fighter_unit_${name} PRIVATE rw_fighter motech_ozz motech_jolt)
    target_include_directories(fighter_unit_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(fighter_unit_${name})
    if(name STREQUAL "ragdoll_ground")
        # Hundreds of falls to rest, so each ground, start and way to fall is a test that runs beside the others.
        foreach(ground flat slope)
            foreach(start over under)
                foreach(way limp driven)
                    set(case fighter_unit_${name}_${ground}_${start}_${way})
                    add_test(NAME ${case} COMMAND fighter_unit_${name} ${ground} ${start} ${way})
                    set_tests_properties(${case} PROPERTIES TIMEOUT 120)
                endforeach()
            endforeach()
        endforeach()
        continue()
    endif()
    add_test(NAME fighter_unit_${name} COMMAND fighter_unit_${name})
    set_tests_properties(fighter_unit_${name} PROPERTIES TIMEOUT 60)
endforeach()
# It reads real characters too when it is told where they are.
target_sources(fighter_unit_doll_reach PRIVATE "${PROJECT_SOURCE_DIR}/code/assets/pack_fighter.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_model.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_compile_definitions(fighter_unit_doll_reach PRIVATE _GNU_SOURCE)
target_link_libraries(fighter_unit_doll_reach PRIVATE motech_pack)
set_tests_properties(fighter_unit_doll_reach PROPERTIES TIMEOUT 120)
# Falls through the real physics take half a minute of processor time with sanitizers.
set_tests_properties(fighter_unit_ragdoll_ceiling PROPERTIES TIMEOUT 120)
