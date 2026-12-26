# SPDX-License-Identifier: GPL-3.0-or-later
# One test for each test_*.c of rw_fighter, over the real animation and physics plugins. cmake/test_discovery.cmake adds
# this directory and labels the tests unit.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.c")
foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME_WE)
    string(REGEX REPLACE "^test_" "" name "${name}")
    add_executable(fighter_unit_${name} "${source}")
    target_link_libraries(fighter_unit_${name} PRIVATE rw_fighter motech_ozz motech_jolt)
    target_include_directories(fighter_unit_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(fighter_unit_${name})
    add_test(NAME fighter_unit_${name} COMMAND fighter_unit_${name})
    set_tests_properties(fighter_unit_${name} PROPERTIES TIMEOUT 60)
endforeach()
