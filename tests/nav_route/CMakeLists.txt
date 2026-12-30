# SPDX-License-Identifier: GPL-3.0-or-later
# The bot route search over the real game units: the level table counts, the search, the route and the bot's request.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageNavRouteTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(nav "${root}/code/game/src/AI/NAV")
set(units
    "${nav}/ROUTE/ROUTE.c"
    "${nav}/SEARCHNODE/SEARCHNODE.c"
    "${nav}/PORTAL/PORTAL_SEARCHPATH.c"
    "${nav}/PORTAL/PORTAL_ISNODEMOVEMENTBLOCKED.c"
    "${nav}/PICKUPGOAL/PICKUPGOAL.c"
    "${nav}/STALL/STALL.c"
    "${root}/tests/no_crowd/no_crowd.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(test_nav_route.c PROPERTIES COMPILE_OPTIONS "-Werror")
set(target test_nav_route)
add_executable(${target} test_nav_route.c ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the search functions of the game units are linked: the rest of them is dropped with the sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE m)
add_test(NAME nav_route COMMAND ${target})
set_tests_properties(nav_route PROPERTIES LABELS unit TIMEOUT 10)
