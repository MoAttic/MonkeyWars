# SPDX-License-Identifier: GPL-3.0-or-later
# The arena props as the game hands them to the renderer: the lights of the platforms, teleporters and the flag, the glow of
# those and the lava, and the shadow of the flag. The real game units run. The functions a test does not reach are dropped with their sections.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(prop_lights_units "${game}/ENGINE/SCENE/SCENE_DRAWTRANSPARENTOBJECTS.c")
set(flag_shadow_units "${game}/ENGINE/GAMEFLOW/GAMEFLOW.c"
    "${game}/ENGINE/GEOMETRY/GEOMETRY_DRAWBLENDPARTS.c"
    "${game}/ENGINE/GEOMETRY/GEOMETRY_DRAWCHARACTEREFFECTPARTS.c"
    "${game}/ENGINE/INSTANCE/SIMPINST/SIMPLE_DRAWCACHEDMODEL.c"
    "${game}/OVLGAME/EFFECT/EFFECT.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c")
set_source_files_properties(${prop_lights_units} ${flag_shadow_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
find_package(Threads REQUIRED)

foreach(name prop_lights flag_shadow)
    set(target test_arena_${name})
    add_executable(${target} test_${name}.c "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
        "${PROJECT_SOURCE_DIR}/tests/plain_match/no_viewports.c" ${${name}_units})
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE motech_core motech_render rw_modes Threads::Threads)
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
    add_test(NAME arena_${name} COMMAND ${target})
    set_tests_properties(arena_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_sources(test_arena_flag_shadow PRIVATE "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c")
target_link_libraries(test_arena_flag_shadow PRIVATE motech_pack)
target_sources(test_arena_prop_lights PRIVATE "${PROJECT_SOURCE_DIR}/code/renderer/r_lights.c"
    "${PROJECT_SOURCE_DIR}/code/renderer/r_prop_lights.c" "${PROJECT_SOURCE_DIR}/code/renderer/r_prop_glow.c"
    "${PROJECT_SOURCE_DIR}/code/renderer/r_lava_lights.c")
