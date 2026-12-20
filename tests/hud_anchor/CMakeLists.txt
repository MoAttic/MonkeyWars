# SPDX-License-Identifier: GPL-3.0-or-later
# The HUD and view border anchors the game declares. The border test runs the real
# Camera_DrawViewportBorder against a model of the border spans. The HUD test reads the game's HUD sources.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageHudAnchorTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(camera_unit "${root}/code/game/src/CAMERA/CAMERA/CAMERA.c")
set_source_files_properties("${camera_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-w;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_camera_border.c PROPERTIES
    COMPILE_OPTIONS "-Wno-incompatible-pointer-types;-include;${root}/shim/boot/native.h")
add_executable(test_camera_border test_camera_border.c "${camera_unit}" "${root}/code/renderer/r_interp.c")
target_include_directories(test_camera_border PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
target_compile_definitions(test_camera_border PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_camera_border PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_camera_border PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_camera_border PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_camera_border PRIVATE -Wl,--gc-sections -Wl,--allow-multiple-definition)
target_link_libraries(test_camera_border PRIVATE m)
add_test(NAME camera_border COMMAND test_camera_border)
set_tests_properties(camera_border PROPERTIES LABELS unit)

add_executable(test_hud_spans test_hud_spans.c)
target_compile_definitions(test_hud_spans PRIVATE SRC_ROOT="${root}")
set_target_properties(test_hud_spans PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(RAGE_N64COMPAT_M32)
    target_compile_options(test_hud_spans PRIVATE -m32)
    target_link_options(test_hud_spans PRIVATE -m32)
endif()
target_compile_options(test_hud_spans PRIVATE -Wall -Wextra -Wpedantic -Werror)
add_test(NAME hud_spans COMMAND test_hud_spans)
set_tests_properties(hud_spans PROPERTIES LABELS unit)
