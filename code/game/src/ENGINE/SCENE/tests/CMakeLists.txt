# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test of the textures a level load registers. The real walk, effect textures, frame keys, font hand over and HUD decode
# run over a faked resource cache, pack and renderer. The functions the test does not reach go with their sections.
get_filename_component(root "../../../../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game "${root}/code/game/src")
set(match_units "${game}/ENGINE/SCENE/SCENE_REGISTERMATCHTEXTURES.c" "${game}/ENGINE/GEOMETRY/GEOMETRY_EFFECTMATERIAL.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_LOADTEXTUREFRAMETILES.c" "${game}/ONSCRN/TEXT_DRAWTILEGRID.c"
    "${game}/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c" "${game}/ONSCRN/HUD_DRAW.c")
set_source_files_properties(${match_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_match_textures test_match_textures.c ${match_units} "${root}/tests/plain_match/plain_pickups.c"
    "${root}/code/assets/pack_pickup.c" "${root}/code/assets/pack_pickup_base.c")
target_include_directories(test_match_textures PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_match_textures PRIVATE ${RAGE_GAME_DEFINITIONS})
target_compile_features(test_match_textures PRIVATE c_std_23)
# The game headers are older C than the test's own unit.
target_compile_options(test_match_textures PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${root}/code/game/include")
target_link_libraries(test_match_textures PRIVATE motech_core motech_render motech_pack shimmy Threads::Threads)
if(RAGE_SANITIZERS)
    target_compile_options(test_match_textures PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_match_textures PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_match_textures PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_match_textures PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_match_textures PRIVATE m)
endif()
add_test(NAME match_textures COMMAND test_match_textures)
set_tests_properties(match_textures PROPERTIES LABELS unit TIMEOUT 10)

# The light a worker reads ahead of a level load, over a faked pack, renderer and pool.
set(light_unit "${game}/ENGINE/SCENE/SCENE_LEVELLIGHT.c")
set_source_files_properties("${light_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_level_light_ahead test_level_light_ahead.c "${light_unit}" "${root}/code/qcommon/com_note.c")
target_include_directories(test_level_light_ahead PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_level_light_ahead PRIVATE ${RAGE_GAME_DEFINITIONS})
target_compile_features(test_level_light_ahead PRIVATE c_std_23)
target_compile_options(test_level_light_ahead PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${root}/code/game/include")
target_link_libraries(test_level_light_ahead PRIVATE motech_core motech_render motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_level_light_ahead PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_level_light_ahead PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME level_light_ahead COMMAND test_level_light_ahead)
set_tests_properties(level_light_ahead PROPERTIES LABELS unit TIMEOUT 10)
