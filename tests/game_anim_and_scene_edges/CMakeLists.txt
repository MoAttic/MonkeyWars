# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the animation, bit stream, sort, unpack and light helpers. The real units run over the real constants. The
# functions and globals a test does not reach are dropped with their sections.
if(APPLE)
    set(drop_unused -Wl,-dead_strip)
else()
    set(drop_unused -Wl,--gc-sections)
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(data "${game}/DATA/NATIVE")
set(engine "${game}/ENGINE")
set(constants "${data}/effects.c" "${data}/game_values.c" "${data}/gameplay_constants.c" "${data}/menu_values.c"
    "${data}/resident.c" "${data}/state.c")
set(anim_units
    "${engine}/ANIM/BITARRAY/BITARRAY.c"
    "${engine}/ANIM/POLYTRAK2/POLYTRAK2_DECODESCALARSAMPLES_DATA.c"
    "${engine}/ANIM/POLYTRAK2/POLYTRAK2_EVALUATEANIMATIONCURVE.c"
    "${engine}/ANIM/POLYTRAK2/POLYTRAK2_INTERPOLATEJOINTQUATERNION.c"
    "${engine}/ANIM/POLYTRAK2/POLYTRAK2_READQUANTIZEDSTREAMVALUE.c"
    "${engine}/ANIM/POLYTRAK2/POLYTRAK2_REBUILDEXPANDEDANIMATIONRESOURCE.c"
    "${engine}/CURVE/CURVE.c"
    "${engine}/DEFS/DEFS.c")
set(lighting_units
    "${engine}/CACHE/LIST/LIST.c"
    "${engine}/GDYNLIGHT/GDYNLIGHT.c"
    "${engine}/GRAPHU64/G_VECTORNORMALIZEUNITSCALE.c"
    "${engine}/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${engine}/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${engine}/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.c"
    "${engine}/LIGHTING/LIGHTING.c"
    "${engine}/LIGHTING/LIT_MODEL.c"
    "${engine}/PPDECOM/CRESOURCE_UNPACKREQUEST.c"
    "${engine}/PPDECOM/PPDECOM_QUICKSORTRECORDS.c"
    "${engine}/PPDECOM/PPDECOM_UNPACKRESOURCE.c")
set_source_files_properties(${constants} ${anim_units} ${lighting_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

function(add_edge_test name)
    set(target test_${name})
    add_executable(${target} ${target}.c ${constants} ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    # The scene headers name the pack types of the engine.
    target_link_libraries(${target} PRIVATE motech_pack)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(${target} PRIVATE ${drop_unused})
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

add_edge_test(anim_and_bitarray_edges ${anim_units})
add_edge_test(ppdecom_and_lighting_edges ${lighting_units})
