# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test of the shadows of a split fighter: the real split fighter, part draw and contact shadow units, with the physics,
# the level and the renderer faked.
get_filename_component(root "../../../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(gib_units "${root}/code/game/src/ENGINE/GEOMETRY/GEOMETRY_DRAWPARTS.c"
    "${root}/code/game/src/ENGINE/GEOMETRY/GEOMETRY_DRAWCHARACTEREFFECTPARTS.c"
    "${root}/code/game/src/ENGINE/INSTANCE/SIMPINST/CONTACT_SHADOW.c")
set_source_files_properties(${gib_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_gib_shadows test_gib_shadows.c ${gib_units} "${root}/code/renderer/r_interp.c")
target_include_directories(test_gib_shadows PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_gib_shadows PRIVATE ${RAGE_GAME_DEFINITIONS})
target_compile_features(test_gib_shadows PRIVATE c_std_23)
# The game headers are older C than the test's own unit. The functions the test does not call go with their sections.
target_compile_options(test_gib_shadows PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${root}/code/game/include")
target_link_libraries(test_gib_shadows PRIVATE motech_core motech_render motech_pack motech_animation motech_physics
    motech_character_blend shimmy rw_modes Threads::Threads m)
if(RAGE_SANITIZERS)
    target_compile_options(test_gib_shadows PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_gib_shadows PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_gib_shadows PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_gib_shadows PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME gib_shadows COMMAND test_gib_shadows)
set_tests_properties(gib_shadows PROPERTIES LABELS unit TIMEOUT 10)
