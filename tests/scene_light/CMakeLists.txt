# SPDX-License-Identifier: GPL-3.0-or-later
# The light of a scene goes from its level info record into the light globals. The real loader runs over the real globals of
# resident.c. The functions and globals the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(scene_light_units "${game}/OVLGAME/SCENE/SCENE_UNPACKVISIBILITYGEOMETRY.c"
    "${game}/OVLGAME/SCENE/G_LIGHTDIRECTIONLENGTH.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${game}/DATA/NATIVE/resident.c")
set_source_files_properties(${scene_light_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_scene_light test_scene_light.c ${scene_light_units})
target_include_directories(test_scene_light PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_scene_light PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_scene_light PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_scene_light PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_scene_light PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_scene_light PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_scene_light PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_scene_light PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_scene_light PRIVATE m)
endif()
add_test(NAME scene_light COMMAND test_scene_light)
set_tests_properties(scene_light PROPERTIES LABELS unit TIMEOUT 10)
