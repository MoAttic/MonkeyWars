# SPDX-License-Identifier: GPL-3.0-or-later
# The first person weapon model of every one of the 22 weapons. A seat pinned to a weapon is supplied the ammunition slots
# the weapon's own classes name, and the held weapon draw puts the model in the display list for each of them. The test
# lays the player and the weapon table out as guest memory with 32 bit pointers, links the game's own pinned weapon,
# held weapon draw and ammunition objects, and fakes the resolver, the runner hooks and the model draw.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageWeaponViewmodelGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
# WEAPON_SELECT_SOURCE names another copy of the pinned weapon source, to run the test against an older object.
if(NOT WEAPON_SELECT_SOURCE)
    set(WEAPON_SELECT_SOURCE "${root}/code/game/src/AI/NAV/WEAPONSELECT/WEAPONSELECT.c")
endif()
set(game_sources
    "${WEAPON_SELECT_SOURCE}"
    "${root}/code/game/src/AI/WEAPON/WEAPON.c"
    "${root}/code/game/src/AI/PLAYER/PLAYER_GETAMMOCAPACITY.c")
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;$<$<C_COMPILER_ID:GNU>:-Wno-discarded-array-qualifiers;-Wno-stringop-overflow>;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_weapon_viewmodel_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_weapon_viewmodel_guest64)
add_executable(${target} test_weapon_viewmodel_guest64.c ${game_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${target} PRIVATE m)
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME weapon_viewmodel_guest64 COMMAND ${target})
set_tests_properties(weapon_viewmodel_guest64 PROPERTIES LABELS unit)
