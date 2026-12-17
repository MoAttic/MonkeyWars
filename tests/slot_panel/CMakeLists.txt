# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageSlotPanelTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

foreach(edition original enhanced)
    set(target test_slot_panel_${edition})
    add_executable(${target} test_slot_panel.c)
    set_source_files_properties(test_slot_panel.c PROPERTIES
        COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
    target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot" "${root}/code/game/include")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
    if(edition STREQUAL "enhanced")
        target_compile_definitions(${target} PRIVATE RAGE_NATIVE_SETTINGS=1)
    endif()
    target_compile_options(${target} PRIVATE -m32 -fno-strict-aliasing -Werror -UNDEBUG)
    target_link_options(${target} PRIVATE -m32)
    add_test(NAME slot_panel_${edition} COMMAND ${target})
    set_tests_properties(slot_panel_${edition} PROPERTIES LABELS unit)
endforeach()
