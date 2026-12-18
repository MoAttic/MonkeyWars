# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageFrontendTextTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(frontend "${root}/code/game/src/FRONTEND")
set(widget "${frontend}/WIDGET/WIDGET_DRAWTEXTWIDGET.c")
set(archive "${frontend}/NODE/FRONTEND_OPENRESOURCEARCHIVE.c")
set_source_files_properties("${widget}" "${archive}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")

add_executable(test_frontend_text test_frontend_text.c "${widget}" "${archive}")
target_include_directories(test_frontend_text PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot" "${frontend}/RESULTS")
target_compile_definitions(test_frontend_text PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_frontend_text PRIVATE -m32 -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(test_frontend_text PRIVATE -m32 -Wl,--gc-sections)
add_test(NAME frontend_text COMMAND test_frontend_text)
set_tests_properties(frontend_text PROPERTIES LABELS unit)
