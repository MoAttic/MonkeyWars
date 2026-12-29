# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test of the state bits of the placed actors, over a faked level table. The functions the test does not reach go with
# their sections.
get_filename_component(root "../../../../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(bit_units "${root}/code/game/src/ENGINE/RUMBLE/RUMBLE_SETACTORSTATEBIT.c"
    "${root}/code/game/src/ENGINE/SCENE/SCENE_DRAWTRANSITIONCOLOROVERLAY.c")
set_source_files_properties(${bit_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_actor_state_bits test_actor_state_bits.c ${bit_units})
target_include_directories(test_actor_state_bits PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_actor_state_bits PRIVATE ${RAGE_GAME_DEFINITIONS})
target_compile_features(test_actor_state_bits PRIVATE c_std_23)
# The game headers are older C than the test's own unit.
target_compile_options(test_actor_state_bits PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${root}/code/game/include")
target_link_libraries(test_actor_state_bits PRIVATE motech_core motech_render motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_actor_state_bits PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_actor_state_bits PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_actor_state_bits PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_actor_state_bits PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME actor_state_bits COMMAND test_actor_state_bits)
set_tests_properties(actor_state_bits PROPERTIES LABELS unit TIMEOUT 10)
