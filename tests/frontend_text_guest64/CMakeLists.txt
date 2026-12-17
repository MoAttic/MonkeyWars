# SPDX-License-Identifier: GPL-3.0-or-later
# The 64 bit guest pointer text path, drawn natively with a known string.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageFrontendTextGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(frontend "${root}/code/game/src/FRONTEND")
set(widget "${frontend}/WIDGET/WIDGET_DRAWTEXTWIDGET.c")
set_source_files_properties("${widget}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_frontend_text_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_frontend_text_guest64)
add_executable(${target} test_frontend_text_guest64.c "${widget}")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot" "${frontend}/RESULTS")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME frontend_text_guest64 COMMAND ${target})
set_tests_properties(frontend_text_guest64 PROPERTIES LABELS unit)

set(chunks "${root}/code/game/src/MENU/GFX/COMBINE/GFX_DRAWTEXTURERECTANGLECHUNKS.c")
set_source_files_properties("${chunks}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_chunk_texture_clamp.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
add_executable(test_chunk_texture_clamp test_chunk_texture_clamp.c "${chunks}")
target_include_directories(test_chunk_texture_clamp PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
target_compile_definitions(test_chunk_texture_clamp PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(test_chunk_texture_clamp PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_chunk_texture_clamp PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_chunk_texture_clamp PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_chunk_texture_clamp PRIVATE -Wl,--gc-sections)
add_test(NAME chunk_texture_clamp COMMAND test_chunk_texture_clamp)
set_tests_properties(chunk_texture_clamp PROPERTIES LABELS unit)
