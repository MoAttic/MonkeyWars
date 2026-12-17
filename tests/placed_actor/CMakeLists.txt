# SPDX-License-Identifier: GPL-3.0-or-later
# Placing an actor leaves its storage alone until the initialiser owns it. The placing function is the real source of
# GOBJINST_FINDNEARESTBONEBOUNDS.c. Only the callees it reaches are faked.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePlacedActorTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_sources "${root}/code/game/src/ENGINE/INSTANCE/GOBJINST/GOBJINST_FINDNEARESTBONEBOUNDS.c")
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_placed_actor.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_placed_actor)
add_executable(${target} test_placed_actor.c ${game_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1
    "SOURCE_ROOT=\"${root}\"")
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME placed_actor COMMAND ${target})
set_tests_properties(placed_actor PROPERTIES LABELS unit)
