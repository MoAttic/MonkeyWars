# SPDX-License-Identifier: GPL-3.0-or-later
# A click clamps a slider at its last item and comes a numeric widget round to its first value. The slider and numeric
# widget code are the real sources. Only the sound, the event mark and the numeric value setter are faked.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageWidgetClickTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(game_sources
    "${root}/code/game/src/UI/TSMOS/SMP/SMP_SLIDER/SMP_SLIDER.c"
    "${root}/code/game/src/UI/QUAG/N64_ENG/N64ENG_DRAWNUMERICWIDGETCHILDREN.c")
set_source_files_properties(${game_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_widget_click.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_widget_click)
add_executable(${target} test_widget_click.c ${game_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME widget_click COMMAND ${target})
set_tests_properties(widget_click PROPERTIES LABELS unit)
