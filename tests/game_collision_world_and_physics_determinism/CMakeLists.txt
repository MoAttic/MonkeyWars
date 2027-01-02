# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of collision and physics. The real primitive, sector sweep, floor region, platform and movement units run
# over a small world of the test. Only the pack loader, the actor sizes and the actor lists are stubs. The functions and
# tables the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(unicol "${game}/ENGINE/UNICOL")
set(graph "${game}/ENGINE/GRAPHU64")
set(units
    "${unicol}/COLLIDE/CCOLLISION_INTERSECTSEGMENTBOX.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTOFFSETPOLYGON.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTRAYCYLINDER.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTSEGMENTDISK.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTSEGMENTPOLYGON.c"
    "${unicol}/COLLIDE/CCOLLISION_TRACEACTORMOTION.c"
    "${unicol}/COLLIDE/COLLIDE.c"
    "${unicol}/COLLIDE/COLLISION_PROFILES.c"
    "${unicol}/PLANE/PLANE.c"
    "${unicol}/PLANE/CCOLLISION_INTERSECTFRONTPLANEPOINT.c"
    "${unicol}/PLTFMCOL/PLTFMCOL.c"
    "${unicol}/POLYCOL/CPOLYCOLLISION_TRACECEILINGTRIANGLE.c"
    "${unicol}/POLYCOL/POLYCOL_TRACEGEOMETRY.c"
    "${unicol}/POLYCOL/POLYCOL_TRACEMESHTRIANGLE.c"
    "${unicol}/POLYCOL/POLYCOL/XPLUS_NEXTRANDOMINTEGER_DATA.c"
    "${unicol}/UNICOL/UNICOL.c"
    "${graph}/GRAPHU64_GETANGLEDISTANCE.c"
    "${graph}/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${graph}/GRAPHU64_PACKFIXEDMATRIX.c"
    "${graph}/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${graph}/BUILDDIRECTIONMATRIX.c"
    "${game}/ENGINE/GREGION/GREGION.c"
    "${game}/ENGINE/PPDECOM/PPDECOM_QUICKSORTRECORDS.c"
    "${game}/ENGINE/SCENE/SCENE_DRAWOPAQUEACTORS.c"
    "${game}/ENGINE/SCENE/SCENE_DRAWTRANSPARENTOBJECTS.c"
    "${game}/ENGINE/SCENE/SCENE_FINDACTORTRIGGERRANGE.c"
    "${game}/DATA/NATIVE/canonical_globals.c"
    "${game}/DATA/NATIVE/constants.c"
    "${game}/DATA/NATIVE/effects.c"
    "${game}/DATA/NATIVE/gameplay_constants.c"
    "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/runtime.c"
    "${game}/DATA/NATIVE/state.c"
    "${game}/DATA/COMMON/COMMON/G_ARCCOSENDPOINT.c"
    "${graph}/G_VECTORNORMALIZEUNITSCALE.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

set(target test_game_collision_world_and_physics_determinism)
add_executable(${target} ${target}.c world.c "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
        "${PROJECT_SOURCE_DIR}/tests/plain_match/no_viewports.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_tritree.c" ${units})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE motech_core motech_render motech_pack rw_modes)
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
foreach(scenario primitives world platforms movement)
    set(test game_collision_determinism_${scenario})
    add_test(NAME ${test} COMMAND ${target} ${scenario})
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
