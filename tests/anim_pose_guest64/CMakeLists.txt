# SPDX-License-Identifier: GPL-3.0-or-later
# The event entries of an animation are a host pointer on the 64 bit build, and a frame the animation handle is not resident,
# or the clip decoder refuses it, holds the last pose instead of posing the identity. The test links the game's own pose data
# object and frame preparation object and fakes the resolver, the cache and the decoder.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageAnimPoseGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(anim "${root}/code/game/src/ENGINE/ANIM/GASTATE")
set(game_sources "${anim}/GOBJINST_BUILDACTORPOSE_DATA.c" "${anim}/GASTATE_PREPAREANIMATIONFRAMES.c")
set(game_flags "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "${game_flags}")
set_source_files_properties(test_anim_pose_guest64.c PROPERTIES COMPILE_OPTIONS "${game_flags}")
set(target test_anim_pose_guest64)
add_executable(${target} test_anim_pose_guest64.c ${game_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME anim_pose_guest64 COMMAND ${target})
set_tests_properties(anim_pose_guest64 PROPERTIES LABELS unit)
