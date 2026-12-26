# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the collision math, the collision profiles, the platform push and the cinema sequence, over the real units.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(unicol "${game}/ENGINE/UNICOL")
set(math "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c" "${game}/ENGINE/GRAPHU64/G_VECTORNORMALIZEUNITSCALE.c"
    "${game}/DATA/NATIVE/resident.c")
set(faces "${unicol}/COLLIDE/CCOLLISION_TESTRAYCYLINDER.c" "${unicol}/COLLIDE/CCOLLISION_TESTSEGMENTDISK.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTSEGMENTPOLYGON.c" "${unicol}/PLANE/PLANE.c"
    "${unicol}/PLANE/CCOLLISION_INTERSECTFRONTPLANEPOINT.c")

set(geometry_units ${math} ${faces}
    "${unicol}/COLLIDE/COLLIDE.c" "${unicol}/COLLIDE/COLLISION_PROFILES.c"
    "${unicol}/COLLIDE/CCOLLISION_INTERSECTSEGMENTBOX.c" "${unicol}/COLLIDE/CCOLLISION_TESTOFFSETPOLYGON.c"
    "${unicol}/PLANE/CCOLLISION_DISTANCETOSEGMENT.c" "${unicol}/INSTCOL/CCOLLISION_EXPANDBOXCOORDINATES.c"
    "${unicol}/POLYCOL/CPOLYCOLLISION_TRACECEILINGTRIANGLE.c" "${unicol}/POLYCOL/POLYCOL_TRACEMESHTRIANGLE.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/DATA/NATIVE/canonical_globals.c" "${game}/DATA/NATIVE/effects.c" "${game}/DATA/NATIVE/runtime.c")

set(platform_units ${math} ${faces}
    "${unicol}/PLTFMCOL/PLTFMCOL.c" "${unicol}/PLTFMCOL/CPLATFORMCOLLISION_APPLYMOVEMENT.c"
    "${unicol}/UNICOL/CCINEMA_RESETSEQUENCECONTEXT.c" "${unicol}/UNICOL/CCINEMA_UPDATESEQUENCE.c"
    "${unicol}/UNICOL/CCINEMA_DRAWMESSAGES.c" "${game}/ENGINE/CINEMA/CINEMA/CINEMA.c")
set(platform_seams "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c")

set_source_files_properties(${geometry_units} ${platform_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

# One suite over the units it names. The functions and tables it does not reach are dropped with their sections.
function(add_edge_suite name units)
    set(target test_${name})
    add_executable(${target} ${target}.c ${units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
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
    target_link_libraries(${target} PRIVATE motech_core motech_render)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

add_edge_suite(collision_geometry_and_profiles_edges "${geometry_units}")
add_edge_suite(platform_and_cinema_edges "${platform_units};${platform_seams}")
