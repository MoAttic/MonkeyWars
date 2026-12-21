# SPDX-License-Identifier: GPL-3.0-or-later
# Node_LoadLanguageStrings on 64 bit must lay the string table as 4 byte guest words, as the 32 bit build does.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageFrontendStringTable64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_sources
    "${root}/code/game/src/FRONTEND/NODE/FRONTEND_OPENRESOURCEARCHIVE.c"
    "${root}/code/game/src/FRONTEND/NODE/NODE_CONFIGURESCROLLEDTABLECELL.c"
)
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;$<$<C_COMPILER_ID:GNU>:-Wno-discarded-array-qualifiers;-Wno-stringop-overflow>;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_frontend_string_table64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")

set(target test_frontend_string_table64)
add_executable(${target} test_frontend_string_table64.c ${game_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME frontend_string_table64 COMMAND ${target})
set_tests_properties(frontend_string_table64 PROPERTIES LABELS unit)
