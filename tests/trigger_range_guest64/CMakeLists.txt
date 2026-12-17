# SPDX-License-Identifier: GPL-3.0-or-later
# Verify Scene_FindAlternateTriggerRange, Scene_FindActorTriggerRange, and Link_DispatchObjectLinks on 64-bit
# targets with stack poisoning, guest pointer translation, and unsequenced argument diagnostics enforced.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageTriggerRangeGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(scene_trigger "${root}/code/game/src/ENGINE/SCENE/SCENE_FINDACTORTRIGGERRANGE.c")
set(defs_src "${root}/code/game/src/ENGINE/DEFS/DEFS.c")
set(link_src "${root}/code/game/src/ENGINE/LINK/LINK_DISPATCHMATCHINGTRIGGERS.c")

set(unseq_error_flag)
if(CMAKE_C_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
    set(unseq_error_flag "-Werror=unsequenced")
elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    set(unseq_error_flag "-Werror=sequence-point")
endif()

set_source_files_properties("${scene_trigger}" "${defs_src}" "${link_src}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-Wno-implicit-function-declaration;${unseq_error_flag};-include;${root}/shim/boot/native.h")
set_source_files_properties(test_trigger_range_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")

set(target test_trigger_range_guest64)
add_executable(${target} test_trigger_range_guest64.c "${scene_trigger}" "${defs_src}" "${link_src}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME trigger_range_guest64 COMMAND ${target})
set_tests_properties(trigger_range_guest64 PROPERTIES LABELS unit)
