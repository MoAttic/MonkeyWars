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

foreach(edition original enhanced)
    set(target test_frontend_text_${edition})
    add_executable(${target} test_frontend_text.c "${widget}" "${archive}")
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot" "${frontend}/RESULTS")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
    if(edition STREQUAL "enhanced")
        target_compile_definitions(${target} PRIVATE RAGE_NATIVE_SETTINGS=1)
    endif()
    target_compile_options(${target} PRIVATE -m32 -fno-strict-aliasing -ffunction-sections -fdata-sections
        -Werror -UNDEBUG -idirafter "${root}/code/game/include")
    target_link_options(${target} PRIVATE -m32 -Wl,--gc-sections)
    add_test(NAME frontend_text_${edition} COMMAND ${target})
    set_tests_properties(frontend_text_${edition} PROPERTIES LABELS unit)
endforeach()
