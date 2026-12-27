# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the animation, effect pool, lighting, visibility and simulation pool units. Each test compiles the real
# units it drives and fakes their neighbours. Functions no test reaches are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(engine "${game}/ENGINE")
set(data "${game}/DATA/NATIVE")

set(math_units
    "${engine}/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${engine}/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${engine}/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.c"
    "${engine}/GRAPHU64/BUILDDIRECTIONMATRIX.c"
    "${engine}/GRAPHU64/G_VECTORNORMALIZEUNITSCALE.c"
    "${data}/canonical_globals.c"
    "${data}/resident.c"
    "${data}/game_values.c"
    "${data}/constants.c"
    "${data}/gameplay_constants.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/deep_data_stubs.c")

function(deep_suite name)
    set(units ${ARGN})
    set_source_files_properties(${units} PROPERTIES
        INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
        COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
    set(target test_deep_${name})
    add_executable(${target} test_${name}.c ${units})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE motech_pack)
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
    add_test(NAME engine_deep_${name} COMMAND ${target})
    set_tests_properties(engine_deep_${name} PROPERTIES LABELS unit TIMEOUT 30)
endfunction()

set(clip_units "${engine}/ANIM/ANIM_CLIP_CACHE.c" "${PROJECT_SOURCE_DIR}/code/assets/anim_clip.c")

deep_suite(anim
    ${clip_units}
    "${engine}/ANIM/GASTATE/GASTATE.c"
    "${engine}/ANIM/GASTATE/GASTATE_PREPAREANIMATIONFRAMES.c"
    "${engine}/GAMEFLOW/GAMEFLOW.c"
    ${math_units})
target_link_options(test_deep_anim PRIVATE "LINKER:--wrap=abort")

deep_suite(animpool
    "${engine}/ANIMPOOL/ANIMPOOL.c"
    "${engine}/ANIMPOOL/ANIMPOOL_READSIGNEDBITS.c"
    "${engine}/ANIMPOOL/ANIMPOOL_RELEASEPOOLEDEFFECT.c"
    "${engine}/ANIMPOOL/ANIMPOOL_SPAWNSCENEEFFECT.c"
    "${engine}/ANIMPOOL/ANIMPOOL_SPAWNDESCRIBEDSCENEEFFECT.c"
    "${engine}/ANIMPOOL/G_ANIMOBJECTINDEXTEXT.c"
    "${engine}/ANIMPOOL/G_ANIMOBJECTINFOTEXT.c"
    ${clip_units}
    "${engine}/CACHE/LIST/LIST.c"
    "${engine}/GAMEFLOW/GAMEFLOW.c"
    ${math_units})

deep_suite(lighting
    "${engine}/LIGHTING/LIGHTING.c"
    "${engine}/LIGHTING/LIT_MODEL.c"
    "${engine}/GREGION/GREGION.c"
    "${engine}/GAMEFLOW/GAMEFLOW.c"
    "${game}/CAMERA/CAMERA/CAMERA_LENS.c"
    ${math_units})

deep_suite(visdata
    "${engine}/VISDATA/VISDATA.c"
    "${engine}/ANIMPOOL/ANIMPOOL_READSIGNEDBITS.c"
    "${engine}/GAMEFLOW/GAMEFLOW.c"
    ${math_units})

deep_suite(simppool "${engine}/SIMPPOOL/SIMPPOOL.c")
