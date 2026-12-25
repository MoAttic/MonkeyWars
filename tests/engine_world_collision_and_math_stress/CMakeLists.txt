# SPDX-License-Identifier: GPL-3.0-or-later
# Stress tests of the real collision, instance and scene units with hostile and degenerate inputs.
# The functions and globals a test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(unicol "${game}/ENGINE/UNICOL")
set(graph "${game}/ENGINE/GRAPHU64")
set(math_units "${graph}/GRAPHU64_GETANGLEDISTANCE.c" "${graph}/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${graph}/G_VECTORNORMALIZEUNITSCALE.c" "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/gameplay_constants.c" "${game}/DATA/NATIVE/game_values.c" "${game}/DATA/NATIVE/runtime.c"
    "${game}/DATA/NATIVE/constants.c" "${game}/DATA/COMMON/COMMON/G_ARCCOSENDPOINT.c"
    "${unicol}/POLYCOL/POLYCOL/XPLUS_NEXTRANDOMINTEGER_DATA.c")
set(collision_units "${unicol}/COLLIDE/CCOLLISION_INTERSECTSEGMENTBOX.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTRAYCYLINDER.c" "${unicol}/COLLIDE/CCOLLISION_TESTOFFSETPOLYGON.c"
    "${unicol}/COLLIDE/CCOLLISION_TESTSEGMENTPOLYGON.c" "${unicol}/COLLIDE/CCOLLISION_TESTSEGMENTDISK.c"
    "${unicol}/PLANE/PLANE.c" "${unicol}/PLANE/CCOLLISION_INTERSECTFRONTPLANEPOINT.c"
    "${unicol}/PLANE/CCOLLISION_DISTANCETOSEGMENT.c" "${unicol}/INSTCOL/CCOLLISION_EXPANDBOXCOORDINATES.c")
set(instance_units "${game}/ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORTRANSFORM.c"
    "${game}/ENGINE/INSTANCE/GOBJINST/GOBJINST_PACKAFFINEMATRIXWORDS.c"
    "${game}/ENGINE/INSTANCE/GOBJINST/GOBJINST_FINDNEARESTBONEBOUNDS.c"
    "${game}/ENGINE/INSTANCE/STATINST/STATINST_INITPLACEDPROP.c"
    "${game}/ENGINE/SCENE/SCENE/SCENE_SETLEVELACTORSTATEBIT.c" "${game}/ENGINE/GAMEFLOW/GAMEFLOW.c"
    "${graph}/BUILDDIRECTIONMATRIX.c" "${graph}/GRAPHU64_PACKFIXEDMATRIX.c" "${graph}/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/CAMERA/CAMERA/CAMERA_LENS.c" "${game}/DATA/NATIVE/state.c" "${PROJECT_SOURCE_DIR}/code/assets/anim_clip.c")
set_source_files_properties(${math_units} ${collision_units} ${instance_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

function(add_world_stress_test name)
    set(target test_${name})
    add_executable(${target} test_${name}.c ${ARGN} ${math_units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE motech_core motech_render motech_pack)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
            -fno-omit-frame-pointer)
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
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 20)
endfunction()

add_world_stress_test(world_collision_stress ${collision_units})
add_world_stress_test(world_instance_scene_stress ${instance_units})
