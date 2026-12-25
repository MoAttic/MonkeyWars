# SPDX-License-Identifier: GPL-3.0-or-later
# The scene and overlay game loaders give the same bytes on every fresh run, whatever memory held before. The real
# units run over packs built in the test. The cache, the unpacker and the engine calls around them are stubs.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units
    "${game}/DATA/NATIVE/constants.c"
    "${game}/DATA/NATIVE/effects.c"
    "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/runtime.c"
    "${game}/DATA/NATIVE/state.c"
    "${game}/OVLGAME/OVLGAME/OVLGAME.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/ENGINE/DEFS/DEFS.c"
    "${game}/ENGINE/GAMEFLOW/GAMEFLOW.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/ENGINE/GREGION/GREGION.c"
    "${game}/ENGINE/SCENE/SCENE_FINDACTORTRIGGERRANGE.c"
    "${game}/OVLGAME/CONFIRMING/CONFIRMING.c"
    "${game}/OVLGAME/CONTROLLER/CONTROLLER.c"
    "${game}/OVLGAME/DIRECTION/DIRECTION.c"
    "${game}/OVLGAME/EFFECT/EFFECT.c"
    "${game}/OVLGAME/MATCH/MATCH.c"
    "${game}/OVLGAME/OVLGAME_INITIALIZERENDERDIRECTION/OVLGAME_INITIALIZERENDERDIRECTION.c"
    "${game}/OVLGAME/OVLGAME_INITIALIZESCENEEFFECTPOOL/OVLGAME_INITIALIZESCENEEFFECTPOOL.c"
    "${game}/OVLGAME/DYNLIGHT/DYNLIGHT.c"
    "${game}/OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c"
    "${game}/OVLGAME/SCENE/SCENE_BUILDCOLLISIONGEOMETRY.c"
    "${game}/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c"
    "${game}/OVLGAME/SCENE/SCENE_RELOCATEPARTICLEEFFECTDATA.c"
    "${game}/OVLGAME/SCENE/SCENE_UNPACKVISIBILITYGEOMETRY.c"
    "${game}/OVLGAME/SCENE/SCENE_UPDATEPENDINGOBJECTS.c"
    "${game}/OVLGAME/SCENE/G_LIGHTDIRECTIONLENGTH.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set(target test_game_scene_and_ovlgame_determinism)
add_executable(${target} harness.c stubs.c test_geometry.c test_actors.c test_state.c ${units})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units. The unused parts of the real units are dropped with their
# sections.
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
add_test(NAME game_scene_and_ovlgame_determinism COMMAND ${target})
set_tests_properties(game_scene_and_ovlgame_determinism PROPERTIES LABELS unit TIMEOUT 10)
