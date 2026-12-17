# SPDX-License-Identifier: GPL-3.0-or-later
# Verifies that Playerai_FindNearestPlayer and Gdynlight_AccumulateLightDirections accept CVector3
# by value in XMM registers on 64 bit to match their callers.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageVectorParamAbiGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(player_src "${root}/code/game/src/AI/PLAYER/PLAYER_GETAMMOCAPACITY.c")
set(gdyn_src "${root}/code/game/src/ENGINE/GDYNLIGHT/GDYNLIGHT.c")
set(barrel_src "${root}/code/game/src/AI/BARREL/BARREL_SPAWNACTOREFFECT.c")
set(reaction_src "${root}/code/game/src/AI/PLAYER/PLAYER_DRAWTINTEDPLAYER_DATA.c")

foreach(f IN LISTS player_src gdyn_src barrel_src reaction_src)
    set_source_files_properties("${f}" PROPERTIES
        INCLUDE_DIRECTORIES "${root}/code/game/include"
        COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
endforeach()
set_source_files_properties(test_vector_param_abi_guest64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Werror;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")

set(target test_vector_param_abi_guest64)
add_executable(${target} test_vector_param_abi_guest64.c "${player_src}" "${gdyn_src}" "${barrel_src}" "${reaction_src}")
target_link_libraries(${target} PRIVATE m)
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME vector_param_abi_guest64 COMMAND ${target})
set_tests_properties(vector_param_abi_guest64 PROPERTIES LABELS unit)
