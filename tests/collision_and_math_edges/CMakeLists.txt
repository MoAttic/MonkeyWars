# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the vector, angle, quaternion and matrix helpers and of the segment, cylinder, disk and plane tests. The
# real units run over the real tables. The functions and globals a test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(math_units "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/ENGINE/GRAPHU64/G_VECTORNORMALIZEUNITSCALE.c" "${game}/DATA/COMMON/COMMON/G_ARCCOSENDPOINT.c"
    "${game}/ENGINE/UNICOL/POLYCOL/POLYCOL/XPLUS_NEXTRANDOMINTEGER_DATA.c" "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/constants.c")
set(graphu64_units "${game}/ENGINE/GRAPHU64/BUILDDIRECTIONMATRIX.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_PROJECTONTOCROSSNORMAL.c"
    "${game}/DATA/NATIVE/canonical_globals.c" "${game}/DATA/NATIVE/game_values.c"
    "${game}/DATA/NATIVE/gameplay_constants.c" "${game}/DATA/NATIVE/runtime.c")
set(collision_units "${game}/ENGINE/UNICOL/COLLIDE/CCOLLISION_INTERSECTSEGMENTBOX.c"
    "${game}/ENGINE/UNICOL/COLLIDE/CCOLLISION_TESTRAYCYLINDER.c"
    "${game}/ENGINE/UNICOL/COLLIDE/CCOLLISION_TESTSEGMENTDISK.c" "${game}/ENGINE/UNICOL/PLANE/PLANE.c"
    "${game}/ENGINE/UNICOL/PLANE/CCOLLISION_INTERSECTFRONTPLANEPOINT.c"
    "${game}/ENGINE/UNICOL/PLANE/CCOLLISION_DISTANCETOSEGMENT.c")
set_source_files_properties(${math_units} ${graphu64_units} ${collision_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
# The units see the same definitions as in the game.
get_target_property(game_definitions rw_game COMPILE_DEFINITIONS)

function(add_edge_test name)
    set(target test_${name})
    add_executable(${target} test_${name}.c ${math_units} ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE ${game_definitions})
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    # The scene headers name the pack types of the engine, and the random draws live in the core.
    target_link_libraries(${target} PRIVATE motech_pack motech_core)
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
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

add_edge_test(graphu64_edges ${graphu64_units})
add_edge_test(collision_primitives ${collision_units})
