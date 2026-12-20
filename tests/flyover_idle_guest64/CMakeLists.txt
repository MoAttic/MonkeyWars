# SPDX-License-Identifier: GPL-3.0-or-later
# The arena intro flyover holds the players idle unless g_flyoverRun is on. The test links the game's own standing and walking
# state objects and fakes the cinema, the option, the state switch and the movement helpers.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageFlyoverIdleGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(standing "${root}/code/game/src/AI/PLAYER/PLAYER_FLY_AND_STANDING_STATES.c")
set(walking "${root}/code/game/src/AI/PLAYER/PLAYERAI_UPDATEWALKINGMOVEMENT.c")
set_source_files_properties("${standing}" "${walking}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_flyover_idle_guest64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set(target test_flyover_idle_guest64)
add_executable(${target} test_flyover_idle_guest64.c "${standing}" "${walking}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME flyover_idle_guest64 COMMAND ${target})
set_tests_properties(flyover_idle_guest64 PROPERTIES LABELS unit)
