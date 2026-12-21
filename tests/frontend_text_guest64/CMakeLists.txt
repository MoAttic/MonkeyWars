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
add_executable(${target} test_frontend_text_guest64.c span_stub.c "${widget}")
target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot" "${frontend}/RESULTS")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME frontend_text_guest64 COMMAND ${target})
set_tests_properties(frontend_text_guest64 PROPERTIES LABELS unit)
