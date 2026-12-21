# SPDX-License-Identifier: GPL-3.0-or-later
# Every cheat code through the code check. CHEAT_CODE_BITS is 32 (built with -m32) or 64 (native, guest words).
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCheatCodeTests LANGUAGES C)
    enable_testing()
endif()
if(NOT CHEAT_CODE_BITS)
    set(CHEAT_CODE_BITS 64)
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(encoded "${root}/code/game/src/MENU/ENCODED")
set(apply "${encoded}/ENCODED_APPLYCHEATCODE.c")
set(blob "${encoded}/G_ENCODEDCHEATTEXTANDHEADER.c")
set(table "${root}/code/game/src/ENGINE/CHEATS/G_MENUCHEATCODEDATA.c")
set_source_files_properties("${apply}" "${blob}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties("${blob}" PROPERTIES COMPILE_DEFINITIONS "VERSION_US")
set_source_files_properties(test_cheat_code.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_cheat_code_${CHEAT_CODE_BITS})
add_executable(${target} test_cheat_code.c "${apply}" "${blob}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(${target} PRIVATE -Wl,--gc-sections)
if(CHEAT_CODE_BITS EQUAL 32)
    target_compile_options(${target} PRIVATE -m32)
    target_link_options(${target} PRIVATE -m32)
elseif(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME cheat_code_${CHEAT_CODE_BITS} COMMAND ${target} "${table}")
set_tests_properties(cheat_code_${CHEAT_CODE_BITS} PROPERTIES LABELS unit)
