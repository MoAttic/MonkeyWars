# SPDX-License-Identifier: GPL-3.0-or-later
# Short and corrupt pack data against the scene loaders of OVLGAME. The real units and list run, one case to a process.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(ovlscene_fixes_units
    "${game}/OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c"
    "${game}/OVLGAME/SCENE/OVLSCENE_LOADSCENERESOURCES.c"
    "${game}/OVLGAME/SCENE/SCENE_BUILDCOLLISIONGEOMETRY.c"
    "${game}/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c"
    "${game}/OVLGAME/SCENE/SCENE_RELOCATEPARTICLEEFFECTDATA.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/FIGHTER/SPAWN_CHOICE.c"
    "${game}/FIGHTER/SPAWN_CROWD.c")
set_source_files_properties(${ovlscene_fixes_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
# Android stops a copy past the declared size of its buffer. call_site_fortify.h gives these two units that check.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_property(SOURCE "${game}/OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.c"
        "${game}/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c"
        APPEND PROPERTY COMPILE_OPTIONS "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/call_site_fortify.h")
endif()
add_executable(test_ovlscene_preview_and_actors_fixes test_ovlscene_preview_and_actors_fixes.c
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c" ${ovlscene_fixes_units})
target_include_directories(test_ovlscene_preview_and_actors_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_ovlscene_preview_and_actors_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_ovlscene_preview_and_actors_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_ovlscene_preview_and_actors_fixes PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_ovlscene_preview_and_actors_fixes PRIVATE -fsanitize=address,undefined
        -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    target_link_options(test_ovlscene_preview_and_actors_fixes PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_ovlscene_preview_and_actors_fixes PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_ovlscene_preview_and_actors_fixes PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_ovlscene_preview_and_actors_fixes PRIVATE m)
endif()
foreach(case preview_a_short preview_fortified preview_b_short preview_long keys_count keys_short nearest_count
        definitions_valid definitions_count definitions_record collision_valid collision_span collision_faces
        collision_vertex collision_neighbour actors_valid actors_count load_valid load_warp load_bits load_levels)
    add_test(NAME ovlscene_fixes_${case} COMMAND test_ovlscene_preview_and_actors_fixes ${case})
    set_tests_properties(ovlscene_fixes_${case} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
