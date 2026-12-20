# SPDX-License-Identifier: GPL-3.0-or-later
# The monkey assignment icon draws in the HUD pass, never in the world update. The test runs the real
# Player_UpdateFragTagSelection against a model of the sprite draw calls.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageFragTagIconTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(fragtag_unit "${root}/code/game/src/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c")
set_source_files_properties("${fragtag_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-w;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_fragtag_icon.c PROPERTIES
    COMPILE_OPTIONS "-Wno-incompatible-pointer-types;-include;${root}/shim/boot/native.h")
add_executable(test_fragtag_icon test_fragtag_icon.c "${fragtag_unit}")
target_include_directories(test_fragtag_icon PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
target_compile_definitions(test_fragtag_icon PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_fragtag_icon PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_fragtag_icon PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_fragtag_icon PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_fragtag_icon PRIVATE -Wl,--gc-sections)
target_link_libraries(test_fragtag_icon PRIVATE m)
add_test(NAME fragtag_icon COMMAND test_fragtag_icon)
set_tests_properties(fragtag_icon PROPERTIES LABELS unit)
