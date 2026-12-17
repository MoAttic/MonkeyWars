# SPDX-License-Identifier: GPL-3.0-or-later
# The special pickup commands read the game root as guest memory with 32 bit pointers. The test lays the root out that way,
# links the game's own pickup object and fakes the resolver, the messages, the sounds and the tracks.
# PICKUP_SPECIAL_SOURCE names another copy of the pickup source, to run the test against an older object.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePickupSpecialGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT PICKUP_SPECIAL_SOURCE)
    set(PICKUP_SPECIAL_SOURCE "${root}/code/game/src/PICKUP/PICKUP_APPLYSPECIALPICKUP.c")
endif()
set(pickup "${PICKUP_SPECIAL_SOURCE}")
set_source_files_properties("${pickup}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pickup_special_guest64.c PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set(target test_pickup_special_guest64)
add_executable(${target} test_pickup_special_guest64.c "${pickup}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME pickup_special_guest64 COMMAND ${target})
set_tests_properties(pickup_special_guest64 PROPERTIES LABELS unit)
